#pragma once

#include <avernal/scene/transform.hpp>

namespace avernal {

struct Bob {
    Transform::Vec3 axis{0.0f, 1.0f, 0.0f};
    float amplitude{0.18f};
    float frequency{1.25f};  // cycles per second
    Transform::Vec3 rest{};

    [[nodiscard]] constexpr bool operator==(const Bob&) const = default;
};

}  // namespace avernal
