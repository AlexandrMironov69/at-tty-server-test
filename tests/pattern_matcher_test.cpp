#include "expectations.hpp"
#include "pattern_matcher.hpp"

#include <cstdlib>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void checkMatch(const std::string& pattern, const std::string& text, bool expected)
{
    atserver::LimitedPattern compiled;
    std::string error;

    if (!atserver::LimitedPattern::compile(pattern, compiled, error)) {
        std::cerr << "не удалось скомпилировать шаблон " << pattern << ": " << error << '\n';
        ++failures;
        return;
    }

    const bool actual = compiled.matches(text);
    if (actual != expected) {
        std::cerr << "шаблон " << pattern
                  << " для строки " << text
                  << ": ожидалось " << expected
                  << ", получено " << actual << '\n';
        ++failures;
    }
}

void checkCompileFails(const std::string& pattern)
{
    atserver::LimitedPattern compiled;
    std::string error;

    if (atserver::LimitedPattern::compile(pattern, compiled, error)) {
        std::cerr << "шаблон не должен компилироваться: " << pattern << '\n';
        ++failures;
    }
}

} // namespace

int main()
{
    checkMatch("AT", "AT", true);
    checkMatch("AT", "ATI", false);

    checkMatch("ATE[1,0]", "ATE1", true);
    checkMatch("ATE[1,0]", "ATE0", true);
    checkMatch("ATE[1,0]", "ATE2", false);
    checkMatch("ATE[1,0]", "ATE,", false);

    checkMatch("A.E", "ATE", true);
    checkMatch("A.E", "ATTE", false);

    checkMatch("A*E", "AE", true);
    checkMatch("A*E", "AbcdE", true);
    checkMatch("A*E", "AbcdxyzE", true);
    checkMatch("A*E", "Abcdxyz", false);

    checkMatch("AT+COPS*", "AT+COPS", true);
    checkMatch("AT+COPS*", "AT+COPS?", true);
    checkMatch("AT+CPIN*", "AT+CPIN?", true);

    checkCompileFails("AT[");
    checkCompileFails("AT[]");

    atserver::Expectations expectations;
    std::string error;
    if (!expectations.loadFromFile("config/expectations.txt", error)) {
        std::cerr << "не удалось загрузить пример ожиданий: " << error << '\n';
        ++failures;
    } else {
        if (expectations.findAnswer("ATI").value_or("").find("Manufacturer") == std::string::npos) {
            std::cerr << "ожидался ответ ATI из примера конфигурации\n";
            ++failures;
        }
        if (expectations.findAnswer("AT+CPIN?").value_or("").find("READY") == std::string::npos) {
            std::cerr << "ожидался ответ AT+CPIN? из примера конфигурации\n";
            ++failures;
        }
    }

    if (failures != 0) {
        std::cerr << "провалено тестов: " << failures << '\n';
        return EXIT_FAILURE;
    }

    std::cout << "все тесты пройдены\n";
    return EXIT_SUCCESS;
}
