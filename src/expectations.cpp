#include "expectations.hpp"

#include <cctype>
#include <fstream>
#include <sstream>

namespace atserver {
namespace {

std::string trim(const std::string& input)
{
    std::size_t begin = 0;
    while (begin < input.size()
           && std::isspace(static_cast<unsigned char>(input[begin])) != 0) {
        ++begin;
    }

    std::size_t end = input.size();
    while (end > begin
           && std::isspace(static_cast<unsigned char>(input[end - 1])) != 0) {
        --end;
    }

    return input.substr(begin, end - begin);
}

std::size_t findUnescapedEquals(const std::string& line)
{
    bool escaped = false;

    for (std::size_t i = 0; i < line.size(); ++i) {
        const char ch = line[i];

        if (escaped) {
            escaped = false;
            continue;
        }

        if (ch == '\\') {
            escaped = true;
            continue;
        }

        if (ch == '=') {
            return i;
        }
    }

    return std::string::npos;
}

std::string decodeEscapes(const std::string& input)
{
    std::string output;
    output.reserve(input.size());

    for (std::size_t i = 0; i < input.size(); ++i) {
        if (input[i] != '\\' || i + 1 >= input.size()) {
            output.push_back(input[i]);
            continue;
        }

        const char next = input[++i];
        switch (next) {
        case 'r':
            output.push_back('\r');
            break;
        case 'n':
            output.push_back('\n');
            break;
        case 't':
            output.push_back('\t');
            break;
        case '\\':
            output.push_back('\\');
            break;
        case '=':
            output.push_back('=');
            break;
        default:
            output.push_back(next);
            break;
        }
    }

    return output;
}

} // namespace

bool Expectations::loadFromFile(const std::string& path, std::string& error)
{
    std::ifstream input(path);
    if (!input) {
        error = "не удалось открыть файл ожиданий: " + path;
        return false;
    }

    std::vector<Expectation> loaded;
    std::string line;
    std::size_t lineNumber = 0;

    while (std::getline(input, line)) {
        ++lineNumber;

        const std::string stripped = trim(line);
        if (stripped.empty() || stripped[0] == '#') {
            continue;
        }

        const std::size_t equals = findUnescapedEquals(stripped);
        if (equals == std::string::npos) {
            std::ostringstream message;
            message << path << ':' << lineNumber << ": ожидается формат шаблон=ответ";
            error = message.str();
            return false;
        }

        const std::string patternSource = decodeEscapes(trim(stripped.substr(0, equals)));
        const std::string answer = decodeEscapes(trim(stripped.substr(equals + 1)));

        LimitedPattern pattern;
        std::string patternError;
        if (!LimitedPattern::compile(patternSource, pattern, patternError)) {
            std::ostringstream message;
            message << path << ':' << lineNumber << ": " << patternError;
            error = message.str();
            return false;
        }

        loaded.push_back(Expectation{pattern, answer});
    }

    items_ = std::move(loaded);
    error.clear();
    return true;
}

std::optional<std::string> Expectations::findAnswer(const std::string& command) const
{
    for (const Expectation& expectation : items_) {
        if (expectation.pattern.matches(command)) {
            return expectation.answer;
        }
    }

    return std::nullopt;
}

std::size_t Expectations::size() const
{
    return items_.size();
}

} // namespace atserver
