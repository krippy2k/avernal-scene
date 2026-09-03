#pragma once

#include <avernal/scene/transform.hpp>

namespace avernal {

struct Spin {
    Transform::Vec3 axis{0.0f, 1.0f, 0.0f};
    float speed{1.0f};

    [[nodiscard]] constexpr bool operator==(const Spin&) const = default;
};

}  // namespace avernal
