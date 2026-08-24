#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace atserver {

class LimitedPattern {
public:
    static bool compile(const std::string& source, LimitedPattern& out, std::string& error);

    bool matches(const std::string& text) const;

private:
    enum class TokenKind {
        Literal,
        AnyChar,
        AnySequence,
        CharClass
    };

    struct Token {
        TokenKind kind;
        char literal = '\0';
        std::string chars;
    };

    static bool tokenMatches(const Token& token, char ch);
    bool matchesFrom(std::size_t tokenIndex,
                     std::size_t textIndex,
                     const std::string& text,
                     std::vector<int8_t>& memo) const;

    std::vector<Token> tokens_;
};

} // namespace atserver
