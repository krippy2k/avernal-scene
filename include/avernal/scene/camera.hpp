#pragma once

namespace avernal {

struct Camera {
    float fov_y_degrees{60.0f};
    float aspect{16.0f / 9.0f};
    float near_plane{0.1f};
    float far_plane{100.0f};
    bool primary{true};

    [[nodiscard]] constexpr bool operator==(const Camera&) const = default;
};

}  // namespace avernal
