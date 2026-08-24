#ifndef __linux__
#error "at-tty-server должен собираться и запускаться под Linux."
#endif

#include "expectations.hpp"

#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <optional>
#include <string>
#include <termios.h>
#include <unistd.h>

namespace {

volatile sig_atomic_t g_running = 1;

struct Options {
    std::string ttyPath;
    std::string expectationsPath = "config/expectations.txt";
    int baud = 115200;
    bool once = false;
};

void handleSignal(int)
{
    g_running = 0;
}

void printUsage(const char* program)
{
    std::cout
        << "Использование: " << program << " --tty PATH [--expect PATH] [--baud RATE] [--once]\n"
        << "\n"
        << "Параметры:\n"
        << "  --tty PATH       tty-устройство для прослушивания\n"
        << "  --expect PATH    файл ожиданий, по умолчанию: config/expectations.txt\n"
        << "  --baud RATE      скорость порта, по умолчанию: 115200\n"
        << "  --once           обработать одну команду и завершиться\n"
        << "  --help           показать эту справку\n";
}

bool parseInt(const std::string& value, int& out)
{
    try {
        std::size_t consumed = 0;
        const int parsed = std::stoi(value, &consumed, 10);
        if (consumed != value.size()) {
            return false;
        }
        out = parsed;
        return true;
    } catch (...) {
        return false;
    }
}

bool parseOptions(int argc, char* argv[], Options& options)
{
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];

        if (arg == "--help" || arg == "-h") {
            printUsage(argv[0]);
            std::exit(0);
        }

        if (arg == "--tty" || arg == "-d") {
            if (++i >= argc) {
                std::cerr << "--tty требует путь\n";
                return false;
            }
            options.ttyPath = argv[i];
            continue;
        }

        if (arg == "--expect" || arg == "-c") {
            if (++i >= argc) {
                std::cerr << "--expect требует путь\n";
                return false;
            }
            options.expectationsPath = argv[i];
            continue;
        }

        if (arg == "--baud" || arg == "-b") {
            if (++i >= argc) {
                std::cerr << "--baud требует значение\n";
                return false;
            }
            if (!parseInt(argv[i], options.baud)) {
                std::cerr << "некорректная скорость порта: " << argv[i] << '\n';
                return false;
            }
            continue;
        }

        if (arg == "--once") {
            options.once = true;
            continue;
        }

        std::cerr << "неизвестный параметр: " << arg << '\n';
        return false;
    }

    if (options.ttyPath.empty()) {
        std::cerr << "--tty обязателен\n";
        return false;
    }

    return true;
}

std::optional<speed_t> baudToSpeed(int baud)
{
    switch (baud) {
    case 9600:
        return B9600;
    case 19200:
        return B19200;
    case 38400:
        return B38400;
    case 57600:
        return B57600;
    case 115200:
        return B115200;
    case 230400:
        return B230400;
#ifdef B460800
    case 460800:
        return B460800;
#endif
#ifdef B921600
    case 921600:
        return B921600;
#endif
    default:
        return std::nullopt;
    }
}

bool configureTty(int fd, int baud)
{
    const std::optional<speed_t> speed = baudToSpeed(baud);
    if (!speed) {
        std::cerr << "неподдерживаемая скорость порта: " << baud << '\n';
        return false;
    }

    termios tty {};
    if (tcgetattr(fd, &tty) != 0) {
        std::cerr << "tcgetattr завершился с ошибкой: " << std::strerror(errno) << '\n';
        return false;
    }

    cfmakeraw(&tty);
    cfsetispeed(&tty, *speed);
    cfsetospeed(&tty, *speed);

    tty.c_cflag |= CLOCAL | CREAD;
    tty.c_cflag &= ~CSIZE;
    tty.c_cflag |= CS8;
    tty.c_cflag &= ~PARENB;
    tty.c_cflag &= ~CSTOPB;
#ifdef CRTSCTS
    tty.c_cflag &= ~CRTSCTS;
#endif
    tty.c_cc[VMIN] = 1;
    tty.c_cc[VTIME] = 0;

    if (tcsetattr(fd, TCSANOW, &tty) != 0) {
        std::cerr << "tcsetattr завершился с ошибкой: " << std::strerror(errno) << '\n';
        return false;
    }

    tcflush(fd, TCIOFLUSH);
    return true;
}

int openTty(const std::string& path)
{
    const int fd = open(path.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0) {
        std::cerr << "не удалось открыть " << path << ": " << std::strerror(errno) << '\n';
        return -1;
    }

    const int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0 || fcntl(fd, F_SETFL, flags & ~O_NONBLOCK) < 0) {
        std::cerr << "не удалось перевести tty в блокирующий режим: " << std::strerror(errno) << '\n';
        close(fd);
        return -1;
    }

    return fd;
}

bool writeAll(int fd, const std::string& data)
{
    std::size_t written = 0;

    while (written < data.size()) {
        const ssize_t rc = write(fd, data.data() + written, data.size() - written);
        if (rc < 0) {
            if (errno == EINTR) {
                continue;
            }
            std::cerr << "ошибка записи: " << std::strerror(errno) << '\n';
            return false;
        }
        written += static_cast<std::size_t>(rc);
    }

    return true;
}

std::string responseWithLineEnding(std::string response)
{
    if (response.empty() || (response.back() != '\n' && response.back() != '\r')) {
        response += "\r\n";
    }
    return response;
}

bool serve(int fd, const atserver::Expectations& expectations, bool once)
{
    constexpr std::size_t maxCommandLength = 1024;
    std::string command;

    while (g_running != 0) {
        char ch = '\0';
        const ssize_t rc = read(fd, &ch, 1);

        if (rc < 0) {
            if (errno == EINTR) {
                continue;
            }
            std::cerr << "ошибка чтения: " << std::strerror(errno) << '\n';
            return false;
        }

        if (rc == 0) {
            continue;
        }

        if (ch == '\r' || ch == '\n') {
            if (command.empty()) {
                continue;
            }

            const std::optional<std::string> answer = expectations.findAnswer(command);
            const std::string response = responseWithLineEnding(answer.value_or("ERROR"));

            std::clog << "< " << command << '\n';
            std::clog << "> " << (answer ? "найден ответ" : "ERROR") << '\n';

            if (!writeAll(fd, response)) {
                return false;
            }

            command.clear();
            if (once) {
                break;
            }
            continue;
        }

        if (command.size() >= maxCommandLength) {
            std::cerr << "команда слишком длинная, буфер сброшен\n";
            command.clear();
            if (!writeAll(fd, responseWithLineEnding("ERROR"))) {
                return false;
            }
            continue;
        }

        command.push_back(ch);
    }

    return true;
}

} // namespace

int main(int argc, char* argv[])
{
    Options options;
    if (!parseOptions(argc, argv, options)) {
        printUsage(argv[0]);
        return 2;
    }

    atserver::Expectations expectations;
    std::string error;
    if (!expectations.loadFromFile(options.expectationsPath, error)) {
        std::cerr << error << '\n';
        return 1;
    }

    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);

    const int fd = openTty(options.ttyPath);
    if (fd < 0) {
        return 1;
    }

    if (!configureTty(fd, options.baud)) {
        close(fd);
        return 1;
    }

    std::clog << "слушаю " << options.ttyPath
              << ", ожиданий: " << expectations.size()
              << ", скорость: " << options.baud << '\n';

    const bool ok = serve(fd, expectations, options.once);
    close(fd);
    return ok ? 0 : 1;
}
