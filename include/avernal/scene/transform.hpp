#pragma once

namespace avernal {

struct Transform {
    struct Vec3 {
        float x{};
        float y{};
        float z{};

        constexpr Vec3() = default;
        constexpr Vec3(float x, float y, float z) noexcept : x(x), y(y), z(z) {}

        [[nodiscard]] constexpr bool operator==(const Vec3&) const = default;
    };

    Vec3 position{};
    Vec3 rotation{};
    Vec3 scale{1.0f, 1.0f, 1.0f};

    [[nodiscard]] static constexpr Transform identity() noexcept { return {}; }

    [[nodiscard]] constexpr bool operator==(const Transform&) const = default;
};

}  // namespace avernal
