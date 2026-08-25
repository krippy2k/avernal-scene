#pragma once

namespace avernal::render {
class Mesh;
class Material;
}  // namespace avernal::render

namespace avernal {

struct MeshRenderer {
    render::Mesh* mesh{};
    render::Material* material{};
    bool visible{true};

    [[nodiscard]] constexpr bool operator==(const MeshRenderer&) const = default;
};

}  // namespace avernal
