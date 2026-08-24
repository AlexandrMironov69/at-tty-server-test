#include "pattern_matcher.hpp"

namespace atserver {
namespace {

std::string deduplicatedChars(const std::string& input)
{
    std::string result;
    for (char ch : input) {
        if (result.find(ch) == std::string::npos) {
            result.push_back(ch);
        }
    }
    return result;
}

std::string parseCharClassBody(const std::string& body)
{
    const bool hasComma = body.find(',') != std::string::npos;
    std::string chars;

    for (char ch : body) {
        if (hasComma && ch == ',' && body.size() > 1) {
            continue;
        }
        chars.push_back(ch);
    }

    if (chars.empty()) {
        chars = body;
    }

    return deduplicatedChars(chars);
}

} // namespace

bool LimitedPattern::compile(const std::string& source, LimitedPattern& out, std::string& error)
{
    LimitedPattern compiled;

    for (std::size_t i = 0; i < source.size(); ++i) {
        const char ch = source[i];

        if (ch == '.') {
            compiled.tokens_.push_back(Token{TokenKind::AnyChar, '\0', ""});
            continue;
        }

        if (ch == '*') {
            if (!compiled.tokens_.empty()
                && compiled.tokens_.back().kind == TokenKind::AnySequence) {
                continue;
            }
            compiled.tokens_.push_back(Token{TokenKind::AnySequence, '\0', ""});
            continue;
        }

        if (ch == '[') {
            const std::size_t close = source.find(']', i + 1);
            if (close == std::string::npos) {
                error = "незакрытый символьный класс в шаблоне: " + source;
                return false;
            }

            const std::string body = source.substr(i + 1, close - i - 1);
            if (body.empty()) {
                error = "пустой символьный класс в шаблоне: " + source;
                return false;
            }

            compiled.tokens_.push_back(Token{
                TokenKind::CharClass,
                '\0',
                parseCharClassBody(body)
            });
            i = close;
            continue;
        }

        compiled.tokens_.push_back(Token{TokenKind::Literal, ch, ""});
    }

    out = compiled;
    error.clear();
    return true;
}

bool LimitedPattern::matches(const std::string& text) const
{
    const std::size_t columns = text.size() + 1;
    std::vector<int8_t> memo((tokens_.size() + 1) * columns, -1);
    return matchesFrom(0, 0, text, memo);
}

bool LimitedPattern::matchesFrom(std::size_t tokenIndex,
                                 std::size_t textIndex,
                                 const std::string& text,
                                 std::vector<int8_t>& memo) const
{
    const std::size_t columns = text.size() + 1;
    const std::size_t memoIndex = tokenIndex * columns + textIndex;
    if (memo[memoIndex] != -1) {
        return memo[memoIndex] == 1;
    }

    bool result = false;

    if (tokenIndex == tokens_.size()) {
        result = textIndex == text.size();
    } else {
        const Token& token = tokens_[tokenIndex];

        if (token.kind == TokenKind::AnySequence) {
            result = matchesFrom(tokenIndex + 1, textIndex, text, memo);
            if (!result && textIndex < text.size()) {
                result = matchesFrom(tokenIndex, textIndex + 1, text, memo);
            }
        } else if (textIndex < text.size() && tokenMatches(token, text[textIndex])) {
            result = matchesFrom(tokenIndex + 1, textIndex + 1, text, memo);
        }
    }

    memo[memoIndex] = result ? 1 : 0;
    return result;
}

bool LimitedPattern::tokenMatches(const Token& token, char ch)
{
    switch (token.kind) {
    case TokenKind::Literal:
        return token.literal == ch;
    case TokenKind::AnyChar:
        return true;
    case TokenKind::CharClass:
        return token.chars.find(ch) != std::string::npos;
    case TokenKind::AnySequence:
        return true;
    }

    return false;
}

} // namespace atserver
