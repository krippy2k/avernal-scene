#pragma once

#include <string>
#include <string_view>
#include <utility>

namespace avernal {

struct Name {
    std::string value{};

    Name() = default;
    explicit Name(std::string value) : value(std::move(value)) {}
    explicit Name(std::string_view value) : value(value) {}
};

}  // namespace avernal
