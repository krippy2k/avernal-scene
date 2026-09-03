#pragma once

#include <avernal/scene/bob.hpp>
#include <avernal/scene/camera.hpp>
#include <avernal/scene/prefab_instance.hpp>
#include <avernal/scene/scene.hpp>
#include <avernal/scene/spin.hpp>
#include <avernal/scene/transform.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace avernal {

inline constexpr std::uint32_t avscene_version = 1;
inline constexpr std::array<char, 4> avscene_magic{'A', 'V', 'S', 'C'};
inline constexpr std::uint32_t avscene_chunk_alignment = 8;
inline constexpr std::uint32_t avscene_no_string = 0xFFFFFFFFu;
inline constexpr std::uint32_t avscene_no_entity = 0;

enum class AvsceneChunkType : std::uint32_t {
    entities = 1,
    component_types = 2,
    component_data = 3,
    strings = 4,
    dependencies = 5,
};

enum class AvsceneComponentType : std::uint32_t {
    transform = 1,
    camera = 2,
    mesh_renderer = 3,
    rigid_body = 4,
    sphere_collider = 5,
    box_collider = 6,
    spin = 7,
    bob = 8,
    prefab_instance = 9,
};

enum class AvsceneAssetType : std::uint32_t {
    unknown = 0,
    texture = 1,
    mesh = 2,
    material = 3,
    shader = 4,
    audio = 5,
    scene = 6,
    prefab = 7,
};

enum class AvsceneBodyMotion : std::uint32_t {
    static_body = 0,
    kinematic = 1,
    dynamic = 2,
};

enum class AvsceneEntityFlags : std::uint32_t {
    none = 0,
    inactive = 1u << 0,
};

#if defined(_MSC_VER)
#pragma pack(push, 1)
#endif

struct AvsceneFileHeader {
    char magic[4];
    std::uint64_t asset_id;
    std::uint32_t format_version;
    std::uint32_t reserved;
}
#if defined(__GNUC__) || defined(__clang__)
__attribute__((packed))
#endif
;

struct AvsceneHeader {
    std::uint32_t flags;
    std::uint32_t entity_count;
    std::uint32_t component_type_count;
    std::uint32_t chunk_count;
}
#if defined(__GNUC__) || defined(__clang__)
__attribute__((packed))
#endif
;

struct AvsceneChunkEntry {
    AvsceneChunkType type;
    std::uint32_t version;
    std::uint64_t offset;
    std::uint64_t size;
}
#if defined(__GNUC__) || defined(__clang__)
__attribute__((packed))
#endif
;

struct AvsceneEntity {
    std::uint32_t id;
    std::uint32_t name_index;
    std::uint32_t flags;
    std::uint32_t reserved;

    [[nodiscard]] constexpr bool operator==(const AvsceneEntity&) const noexcept = default;
}
#if defined(__GNUC__) || defined(__clang__)
__attribute__((packed))
#endif
;

struct AvsceneComponentTypeEntry {
    AvsceneComponentType type;
    std::uint32_t version;
    std::uint32_t count;
    std::uint32_t reserved;
    std::uint64_t data_offset;
    std::uint64_t data_size;
}
#if defined(__GNUC__) || defined(__clang__)
__attribute__((packed))
#endif
;

struct AvsceneTransform {
    std::uint32_t entity_id;
    float position[3];
    float rotation[3];
    float scale[3];

    [[nodiscard]] constexpr bool operator==(const AvsceneTransform&) const noexcept = default;
}
#if defined(__GNUC__) || defined(__clang__)
__attribute__((packed))
#endif
;

struct AvsceneCamera {
    std::uint32_t entity_id;
    float fov_y_degrees;
    float aspect;
    float near_plane;
    float far_plane;
    std::uint8_t primary;
    std::uint8_t reserved[3];

    [[nodiscard]] constexpr bool operator==(const AvsceneCamera&) const noexcept = default;
}
#if defined(__GNUC__) || defined(__clang__)
__attribute__((packed))
#endif
;

struct AvsceneMeshRenderer {
    std::uint32_t entity_id;
    std::uint64_t mesh_asset_id;
    std::uint64_t material_asset_id;
    std::uint8_t visible;
    std::uint8_t reserved[3];

    [[nodiscard]] constexpr bool operator==(const AvsceneMeshRenderer&) const noexcept = default;
}
#if defined(__GNUC__) || defined(__clang__)
__attribute__((packed))
#endif
;

struct AvsceneRigidBody {
    std::uint32_t entity_id;
    AvsceneBodyMotion motion;
    float mass;
    float friction;
    float restitution;
    std::uint8_t activate;
    std::uint8_t reserved[3];

    [[nodiscard]] constexpr bool operator==(const AvsceneRigidBody&) const noexcept = default;
}
#if defined(__GNUC__) || defined(__clang__)
__attribute__((packed))
#endif
;

struct AvsceneSphereCollider {
    std::uint32_t entity_id;
    float radius;

    [[nodiscard]] constexpr bool operator==(const AvsceneSphereCollider&) const noexcept = default;
}
#if defined(__GNUC__) || defined(__clang__)
__attribute__((packed))
#endif
;

struct AvsceneBoxCollider {
    std::uint32_t entity_id;
    float half_extents[3];

    [[nodiscard]] constexpr bool operator==(const AvsceneBoxCollider&) const noexcept = default;
}
#if defined(__GNUC__) || defined(__clang__)
__attribute__((packed))
#endif
;

struct AvsceneSpin {
    std::uint32_t entity_id;
    float axis[3];
    float speed;
    std::uint32_t reserved;

    [[nodiscard]] constexpr bool operator==(const AvsceneSpin&) const noexcept = default;
}
#if defined(__GNUC__) || defined(__clang__)
__attribute__((packed))
#endif
;

struct AvsceneBob {
    std::uint32_t entity_id;
    float axis[3];
    float amplitude;
    float frequency;

    [[nodiscard]] constexpr bool operator==(const AvsceneBob&) const noexcept = default;
}
#if defined(__GNUC__) || defined(__clang__)
__attribute__((packed))
#endif
;

struct AvscenePrefabInstance {
    std::uint32_t entity_id;
    std::uint32_t reserved;
    std::uint64_t prefab_asset_id;

    [[nodiscard]] constexpr bool operator==(const AvscenePrefabInstance&) const noexcept = default;
}
#if defined(__GNUC__) || defined(__clang__)
__attribute__((packed))
#endif
;

struct AvsceneDependency {
    std::uint64_t asset_id;
    AvsceneAssetType asset_type;
    std::uint32_t reserved;

    [[nodiscard]] constexpr bool operator==(const AvsceneDependency&) const noexcept = default;
}
#if defined(__GNUC__) || defined(__clang__)
__attribute__((packed))
#endif
;

#if defined(_MSC_VER)
#pragma pack(pop)
#endif

static_assert(sizeof(AvsceneFileHeader) == 20);
static_assert(sizeof(AvsceneHeader) == 16);
static_assert(sizeof(AvsceneChunkEntry) == 24);
static_assert(sizeof(AvsceneEntity) == 16);
static_assert(sizeof(AvsceneComponentTypeEntry) == 32);
static_assert(sizeof(AvsceneTransform) == 40);
static_assert(sizeof(AvsceneCamera) == 24);
static_assert(sizeof(AvsceneMeshRenderer) == 24);
static_assert(sizeof(AvsceneRigidBody) == 24);
static_assert(sizeof(AvsceneSphereCollider) == 8);
static_assert(sizeof(AvsceneBoxCollider) == 16);
static_assert(sizeof(AvsceneSpin) == 24);
static_assert(sizeof(AvsceneBob) == 24);
static_assert(sizeof(AvscenePrefabInstance) == 16);
static_assert(sizeof(AvsceneDependency) == 16);

struct AvsceneOpaqueComponents {
    AvsceneComponentType type{};
    std::uint32_t version{1};
    std::uint32_t count{};
    std::vector<std::byte> bytes{};

    [[nodiscard]] bool operator==(const AvsceneOpaqueComponents&) const noexcept = default;
};

struct SceneDocument {
    std::uint64_t asset_id{};
    std::uint32_t flags{};
    std::vector<AvsceneEntity> entities{};
    std::vector<std::string> strings{};
    std::vector<AvsceneDependency> dependencies{};
    std::vector<AvsceneTransform> transforms{};
    std::vector<AvsceneCamera> cameras{};
    std::vector<AvsceneMeshRenderer> mesh_renderers{};
    std::vector<AvsceneRigidBody> rigid_bodies{};
    std::vector<AvsceneSphereCollider> sphere_colliders{};
    std::vector<AvsceneBoxCollider> box_colliders{};
    std::vector<AvsceneSpin> spins{};
    std::vector<AvsceneBob> bobs{};
    std::vector<AvscenePrefabInstance> prefab_instances{};
    std::vector<AvsceneOpaqueComponents> extras{};

    [[nodiscard]] std::uint32_t intern(std::string_view text);
    [[nodiscard]] std::uint32_t add_entity(std::string_view name, std::uint32_t flags = 0);
    void add_transform(std::uint32_t entity_id, const Transform& transform);
    void add_camera(std::uint32_t entity_id, const Camera& camera);
    void add_mesh_renderer(std::uint32_t entity_id, const MeshRenderer& renderer);
    void add_rigid_body(std::uint32_t entity_id, AvsceneBodyMotion motion, float mass = 1.0f,
        float friction = 0.2f, float restitution = 0.0f, bool activate = true);
    void add_sphere_collider(std::uint32_t entity_id, float radius);
    void add_box_collider(std::uint32_t entity_id, Transform::Vec3 half_extents);
    void add_spin(std::uint32_t entity_id, const Spin& spin);
    void add_bob(std::uint32_t entity_id, const Bob& bob);
    void add_prefab_instance(std::uint32_t entity_id, std::uint64_t prefab_asset_id);
    void add_dependency(std::uint64_t asset_id, AvsceneAssetType type);
    void rebuild_dependencies();

    [[nodiscard]] bool operator==(const SceneDocument&) const noexcept = default;
};

[[nodiscard]] constexpr std::uint64_t avscene_align_up(
    std::uint64_t value, std::uint64_t alignment) noexcept {
    return (value + alignment - 1u) & ~(alignment - 1u);
}

[[nodiscard]] std::vector<std::byte> write_avscene(const SceneDocument& document);
[[nodiscard]] std::optional<SceneDocument> read_avscene(std::span<const std::byte> bytes);

[[nodiscard]] bool save_avscene(const std::filesystem::path& path, const SceneDocument& document);
[[nodiscard]] std::optional<SceneDocument> load_avscene(const std::filesystem::path& path);

[[nodiscard]] SceneDocument capture_avscene(Scene& scene, std::uint64_t asset_id = 0);
void instantiate_avscene(Scene& scene, const SceneDocument& document);

}  // namespace avernal
