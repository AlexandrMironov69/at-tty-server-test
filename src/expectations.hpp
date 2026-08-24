#pragma once

#include "pattern_matcher.hpp"

#include <optional>
#include <string>
#include <vector>

namespace atserver {

struct Expectation {
    LimitedPattern pattern;
    std::string answer;
};

class Expectations {
public:
    bool loadFromFile(const std::string& path, std::string& error);
    std::optional<std::string> findAnswer(const std::string& command) const;
    std::size_t size() const;

private:
    std::vector<Expectation> items_;
};

} // namespace atserver

