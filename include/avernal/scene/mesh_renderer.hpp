#pragma once

#include <cstdint>

namespace avernal::render {
class Mesh;
class Material;
}  // namespace avernal::render

namespace avernal {

struct MeshRenderer {
    render::Mesh* mesh{};
    render::Material* material{};
    std::uint64_t mesh_asset_id{};
    std::uint64_t material_asset_id{};
    bool visible{true};
    bool cast_shadows{false};

    [[nodiscard]] constexpr bool operator==(const MeshRenderer&) const = default;
};

}  // namespace avernal
