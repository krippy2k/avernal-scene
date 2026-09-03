#include <avernal/scene/avscene.hpp>
#include <avernal/scene/avprefab.hpp>

#include <avernal/core/assert.hpp>
#include <avernal/scene/mesh_renderer.hpp>
#include <avernal/scene/name.hpp>
#include <avernal/scene/prefab_instance.hpp>
#include <avernal/scene/spin.hpp>
#include <avernal/scene/bob.hpp>

#include <array>
#include <cstring>
#include <fstream>
#include <unordered_map>
#include <unordered_set>

namespace avernal {
namespace {

constexpr std::size_t file_header_size = sizeof(AvsceneFileHeader);
constexpr std::size_t scene_header_size = sizeof(AvsceneHeader);
constexpr std::size_t chunk_entry_size = sizeof(AvsceneChunkEntry);
constexpr std::uint32_t chunk_count = 5;
constexpr std::uint32_t chunk_version = 1;
constexpr std::uint32_t component_version = 1;

[[nodiscard]] bool has_magic(const AvsceneFileHeader& header, std::array<char, 4> magic) noexcept {
    return header.magic[0] == magic[0] && header.magic[1] == magic[1] &&
           header.magic[2] == magic[2] && header.magic[3] == magic[3];
}

class Writer {
public:
    void write_bytes(const void* data, std::size_t size) {
        const auto* bytes = static_cast<const std::byte*>(data);
        buffer_.insert(buffer_.end(), bytes, bytes + size);
    }

    template<typename T>
    void write(const T& value) {
        write_bytes(&value, sizeof(T));
    }

    void pad_to(std::uint64_t alignment) {
        const auto aligned = avscene_align_up(buffer_.size(), alignment);
        buffer_.resize(static_cast<std::size_t>(aligned), std::byte{0});
    }

    [[nodiscard]] std::size_t size() const noexcept { return buffer_.size(); }
    [[nodiscard]] std::vector<std::byte>& buffer() noexcept { return buffer_; }

    void write_at(std::size_t offset, const void* data, std::size_t size) {
        std::memcpy(buffer_.data() + offset, data, size);
    }

private:
    std::vector<std::byte> buffer_{};
};

template<typename T>
void append_records(std::vector<std::byte>& out, const std::vector<T>& records) {
    if (records.empty()) {
        return;
    }
    const auto offset = out.size();
    const auto bytes = records.size() * sizeof(T);
    out.resize(offset + bytes);
    std::memcpy(out.data() + offset, records.data(), bytes);
}

[[nodiscard]] const AvsceneChunkEntry* find_chunk(
    std::span<const AvsceneChunkEntry> table, AvsceneChunkType type) noexcept {
    for (const auto& entry : table) {
        if (entry.type == type) {
            return &entry;
        }
    }
    return nullptr;
}

[[nodiscard]] std::optional<std::span<const std::byte>> chunk_payload(
    std::span<const std::byte> bytes, const AvsceneChunkEntry& entry) {
    if (entry.offset > bytes.size()) {
        return std::nullopt;
    }
    const auto remaining = bytes.size() - static_cast<std::size_t>(entry.offset);
    if (entry.size > remaining) {
        return std::nullopt;
    }
    return bytes.subspan(static_cast<std::size_t>(entry.offset), static_cast<std::size_t>(entry.size));
}

template<typename T>
[[nodiscard]] bool read_value(std::span<const std::byte> bytes, std::size_t& offset, T& out) {
    if (offset + sizeof(T) > bytes.size()) {
        return false;
    }
    std::memcpy(&out, bytes.data() + offset, sizeof(T));
    offset += sizeof(T);
    return true;
}

[[nodiscard]] bool read_records(std::span<const std::byte> bytes, std::size_t offset, std::size_t size,
    auto& out) {
    using Record = typename std::remove_cvref_t<decltype(out)>::value_type;
    if (size % sizeof(Record) != 0) {
        return false;
    }
    const auto count = size / sizeof(Record);
    if (offset + size > bytes.size()) {
        return false;
    }
    out.resize(count);
    if (count > 0) {
        std::memcpy(out.data(), bytes.data() + offset, size);
    }
    return true;
}

[[nodiscard]] std::uint32_t next_entity_id(const std::vector<AvsceneEntity>& entities) noexcept {
    std::uint32_t next = 1;
    for (const auto& entity : entities) {
        if (entity.id >= next) {
            next = entity.id + 1;
        }
    }
    return next;
}

[[nodiscard]] bool contains_entity(
    const std::vector<AvsceneEntity>& entities, std::uint32_t id) noexcept {
    for (const auto& entity : entities) {
        if (entity.id == id) {
            return true;
        }
    }
    return false;
}

template<typename T>
[[nodiscard]] bool entities_exist(
    const std::vector<AvsceneEntity>& entities, const std::vector<T>& records) noexcept {
    for (const auto& record : records) {
        if (!contains_entity(entities, record.entity_id)) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] std::vector<std::byte> write_strings(const std::vector<std::string>& strings) {
    Writer writer;
    writer.write(static_cast<std::uint32_t>(strings.size()));
    writer.write(std::uint32_t{0});
    for (const auto& value : strings) {
        writer.write(static_cast<std::uint32_t>(value.size()));
        writer.write_bytes(value.data(), value.size());
        writer.pad_to(4);
    }
    return std::move(writer.buffer());
}

[[nodiscard]] std::optional<std::vector<std::string>> read_strings(std::span<const std::byte> bytes) {
    std::size_t offset = 0;
    std::uint32_t count = 0;
    [[maybe_unused]] std::uint32_t reserved = 0;
    if (!read_value(bytes, offset, count) || !read_value(bytes, offset, reserved)) {
        return std::nullopt;
    }

    std::vector<std::string> strings;
    strings.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        std::uint32_t length = 0;
        if (!read_value(bytes, offset, length) || offset + length > bytes.size()) {
            return std::nullopt;
        }
        strings.emplace_back(
            reinterpret_cast<const char*>(bytes.data() + offset), static_cast<std::size_t>(length));
        offset = static_cast<std::size_t>(avscene_align_up(offset + length, 4));
    }
    return strings;
}

[[nodiscard]] std::vector<std::byte> write_dependencies(const std::vector<AvsceneDependency>& dependencies) {
    Writer writer;
    writer.write(static_cast<std::uint32_t>(dependencies.size()));
    writer.write(std::uint32_t{0});
    for (const auto& dependency : dependencies) {
        writer.write(dependency);
    }
    return std::move(writer.buffer());
}

[[nodiscard]] std::optional<std::vector<AvsceneDependency>> read_dependencies(
    std::span<const std::byte> bytes) {
    std::size_t offset = 0;
    std::uint32_t count = 0;
    [[maybe_unused]] std::uint32_t reserved = 0;
    if (!read_value(bytes, offset, count) || !read_value(bytes, offset, reserved)) {
        return std::nullopt;
    }

    std::vector<AvsceneDependency> dependencies(count);
    for (auto& dependency : dependencies) {
        if (!read_value(bytes, offset, dependency)) {
            return std::nullopt;
        }
    }
    return dependencies;
}

[[nodiscard]] std::uint64_t known_record_size(AvsceneComponentType type) noexcept {
    switch (type) {
    case AvsceneComponentType::transform:
        return sizeof(AvsceneTransform);
    case AvsceneComponentType::camera:
        return sizeof(AvsceneCamera);
    case AvsceneComponentType::mesh_renderer:
        return sizeof(AvsceneMeshRenderer);
    case AvsceneComponentType::rigid_body:
        return sizeof(AvsceneRigidBody);
    case AvsceneComponentType::sphere_collider:
        return sizeof(AvsceneSphereCollider);
    case AvsceneComponentType::box_collider:
        return sizeof(AvsceneBoxCollider);
    case AvsceneComponentType::spin:
        return sizeof(AvsceneSpin);
    case AvsceneComponentType::bob:
        return sizeof(AvsceneBob);
    case AvsceneComponentType::prefab_instance:
        return sizeof(AvscenePrefabInstance);
    }
    return 0;
}

[[nodiscard]] bool is_known_component(AvsceneComponentType type) noexcept {
    return known_record_size(type) != 0;
}

}  // namespace

std::uint32_t SceneDocument::intern(std::string_view text) {
    if (text.empty()) {
        return avscene_no_string;
    }
    for (std::uint32_t i = 0; i < strings.size(); ++i) {
        if (strings[i] == text) {
            return i;
        }
    }
    strings.emplace_back(text);
    return static_cast<std::uint32_t>(strings.size() - 1);
}

std::uint32_t SceneDocument::add_entity(std::string_view name, std::uint32_t flags) {
    const auto id = next_entity_id(entities);
    entities.push_back(AvsceneEntity{
        .id = id,
        .name_index = intern(name),
        .flags = flags,
        .reserved = 0,
    });
    return id;
}

void SceneDocument::add_transform(std::uint32_t entity_id, const Transform& transform) {
    transforms.push_back(AvsceneTransform{
        .entity_id = entity_id,
        .position = {transform.position.x, transform.position.y, transform.position.z},
        .rotation = {transform.rotation.x, transform.rotation.y, transform.rotation.z},
        .scale = {transform.scale.x, transform.scale.y, transform.scale.z},
    });
}

void SceneDocument::add_camera(std::uint32_t entity_id, const Camera& camera) {
    cameras.push_back(AvsceneCamera{
        .entity_id = entity_id,
        .fov_y_degrees = camera.fov_y_degrees,
        .aspect = camera.aspect,
        .near_plane = camera.near_plane,
        .far_plane = camera.far_plane,
        .primary = camera.primary ? std::uint8_t{1} : std::uint8_t{0},
        .reserved = {},
    });
}

void SceneDocument::add_mesh_renderer(std::uint32_t entity_id, const MeshRenderer& renderer) {
    mesh_renderers.push_back(AvsceneMeshRenderer{
        .entity_id = entity_id,
        .mesh_asset_id = renderer.mesh_asset_id,
        .material_asset_id = renderer.material_asset_id,
        .visible = renderer.visible ? std::uint8_t{1} : std::uint8_t{0},
        .reserved = {},
    });
    if (renderer.mesh_asset_id != 0) {
        add_dependency(renderer.mesh_asset_id, AvsceneAssetType::mesh);
    }
    if (renderer.material_asset_id != 0) {
        add_dependency(renderer.material_asset_id, AvsceneAssetType::material);
    }
}

void SceneDocument::add_rigid_body(std::uint32_t entity_id, AvsceneBodyMotion motion, float mass,
    float friction, float restitution, bool activate) {
    rigid_bodies.push_back(AvsceneRigidBody{
        .entity_id = entity_id,
        .motion = motion,
        .mass = mass,
        .friction = friction,
        .restitution = restitution,
        .activate = activate ? std::uint8_t{1} : std::uint8_t{0},
        .reserved = {},
    });
}

void SceneDocument::add_sphere_collider(std::uint32_t entity_id, float radius) {
    sphere_colliders.push_back(AvsceneSphereCollider{
        .entity_id = entity_id,
        .radius = radius,
    });
}

void SceneDocument::add_box_collider(std::uint32_t entity_id, Transform::Vec3 half_extents) {
    box_colliders.push_back(AvsceneBoxCollider{
        .entity_id = entity_id,
        .half_extents = {half_extents.x, half_extents.y, half_extents.z},
    });
}

void SceneDocument::add_spin(std::uint32_t entity_id, const Spin& spin) {
    spins.push_back(AvsceneSpin{
        .entity_id = entity_id,
        .axis = {spin.axis.x, spin.axis.y, spin.axis.z},
        .speed = spin.speed,
        .reserved = 0,
    });
}

void SceneDocument::add_bob(std::uint32_t entity_id, const Bob& bob) {
    bobs.push_back(AvsceneBob{
        .entity_id = entity_id,
        .axis = {bob.axis.x, bob.axis.y, bob.axis.z},
        .amplitude = bob.amplitude,
        .frequency = bob.frequency,
    });
}

void SceneDocument::add_prefab_instance(std::uint32_t entity_id, std::uint64_t prefab_asset_id) {
    prefab_instances.push_back(AvscenePrefabInstance{
        .entity_id = entity_id,
        .reserved = 0,
        .prefab_asset_id = prefab_asset_id,
    });
    add_dependency(prefab_asset_id, AvsceneAssetType::prefab);
}

void SceneDocument::add_dependency(std::uint64_t id, AvsceneAssetType type) {
    if (id == 0) {
        return;
    }
    for (const auto& dependency : dependencies) {
        if (dependency.asset_id == id && dependency.asset_type == type) {
            return;
        }
    }
    dependencies.push_back(AvsceneDependency{
        .asset_id = id,
        .asset_type = type,
        .reserved = 0,
    });
}

void SceneDocument::rebuild_dependencies() {
    dependencies.clear();
    for (const auto& renderer : mesh_renderers) {
        add_dependency(renderer.mesh_asset_id, AvsceneAssetType::mesh);
        add_dependency(renderer.material_asset_id, AvsceneAssetType::material);
    }
    for (const auto& instance : prefab_instances) {
        add_dependency(instance.prefab_asset_id, AvsceneAssetType::prefab);
    }
}

std::vector<std::byte> write_scene_file(const SceneDocument& document, std::array<char, 4> magic) {
    std::vector<std::byte> component_data;
    std::vector<AvsceneComponentTypeEntry> types;
    types.reserve(9 + document.extras.size());

    const auto push_type = [&](AvsceneComponentType type, std::uint32_t count, std::size_t bytes) {
        types.push_back(AvsceneComponentTypeEntry{
            .type = type,
            .version = component_version,
            .count = count,
            .reserved = 0,
            .data_offset = static_cast<std::uint64_t>(component_data.size() - bytes),
            .data_size = bytes,
        });
    };

    const auto write_known = [&](AvsceneComponentType type, const auto& records) {
        if (records.empty()) {
            return;
        }
        const auto before = component_data.size();
        append_records(component_data, records);
        push_type(type, static_cast<std::uint32_t>(records.size()), component_data.size() - before);
    };

    write_known(AvsceneComponentType::transform, document.transforms);
    write_known(AvsceneComponentType::camera, document.cameras);
    write_known(AvsceneComponentType::mesh_renderer, document.mesh_renderers);
    write_known(AvsceneComponentType::rigid_body, document.rigid_bodies);
    write_known(AvsceneComponentType::sphere_collider, document.sphere_colliders);
    write_known(AvsceneComponentType::box_collider, document.box_colliders);
    write_known(AvsceneComponentType::spin, document.spins);
    write_known(AvsceneComponentType::bob, document.bobs);
    write_known(AvsceneComponentType::prefab_instance, document.prefab_instances);

    for (const auto& extra : document.extras) {
        if (extra.bytes.empty() && extra.count == 0) {
            continue;
        }
        const auto before = component_data.size();
        component_data.insert(component_data.end(), extra.bytes.begin(), extra.bytes.end());
        types.push_back(AvsceneComponentTypeEntry{
            .type = extra.type,
            .version = extra.version,
            .count = extra.count,
            .reserved = 0,
            .data_offset = before,
            .data_size = extra.bytes.size(),
        });
    }

    std::vector<std::byte> entity_bytes;
    append_records(entity_bytes, document.entities);
    const auto string_bytes = write_strings(document.strings);
    const auto dependency_bytes = write_dependencies(document.dependencies);

    std::vector<std::byte> type_bytes;
    append_records(type_bytes, types);

    struct ChunkPayload {
        AvsceneChunkType type{};
        std::span<const std::byte> bytes{};
    };
    const ChunkPayload chunks[] = {
        {AvsceneChunkType::entities, entity_bytes},
        {AvsceneChunkType::component_types, type_bytes},
        {AvsceneChunkType::component_data, component_data},
        {AvsceneChunkType::strings, string_bytes},
        {AvsceneChunkType::dependencies, dependency_bytes},
    };

    Writer file;
    AvsceneFileHeader file_header{};
    std::memcpy(file_header.magic, magic.data(), 4);
    file_header.asset_id = document.asset_id;
    file_header.format_version = avscene_version;
    file_header.reserved = 0;
    file.write(file_header);

    AvsceneHeader scene_header{};
    scene_header.flags = document.flags;
    scene_header.entity_count = static_cast<std::uint32_t>(document.entities.size());
    scene_header.component_type_count = static_cast<std::uint32_t>(types.size());
    scene_header.chunk_count = chunk_count;
    file.write(scene_header);

    const auto table_offset = file.size();
    file.buffer().resize(table_offset + chunk_count * chunk_entry_size, std::byte{0});

    std::array<AvsceneChunkEntry, chunk_count> table{};
    for (std::uint32_t i = 0; i < chunk_count; ++i) {
        file.pad_to(avscene_chunk_alignment);
        auto& entry = table[i];
        entry.type = chunks[i].type;
        entry.version = chunk_version;
        entry.offset = file.size();
        entry.size = chunks[i].bytes.size();
        file.write_bytes(chunks[i].bytes.data(), chunks[i].bytes.size());
    }

    file.write_at(table_offset, table.data(), sizeof(table));
    return std::move(file.buffer());
}

std::optional<SceneDocument> read_scene_file(std::span<const std::byte> bytes, std::array<char, 4> magic) {
    if (bytes.size() < file_header_size + scene_header_size) {
        return std::nullopt;
    }

    AvsceneFileHeader file_header{};
    std::memcpy(&file_header, bytes.data(), sizeof(file_header));
    if (!has_magic(file_header, magic) || file_header.format_version != avscene_version) {
        return std::nullopt;
    }

    AvsceneHeader scene_header{};
    std::memcpy(&scene_header, bytes.data() + file_header_size, sizeof(scene_header));
    const auto table_bytes = static_cast<std::uint64_t>(scene_header.chunk_count) * chunk_entry_size;
    if (file_header_size + scene_header_size + table_bytes > bytes.size()) {
        return std::nullopt;
    }

    std::vector<AvsceneChunkEntry> table(scene_header.chunk_count);
    std::memcpy(table.data(), bytes.data() + file_header_size + scene_header_size,
        static_cast<std::size_t>(table_bytes));

    const auto* entities_entry = find_chunk(table, AvsceneChunkType::entities);
    const auto* types_entry = find_chunk(table, AvsceneChunkType::component_types);
    const auto* data_entry = find_chunk(table, AvsceneChunkType::component_data);
    const auto* strings_entry = find_chunk(table, AvsceneChunkType::strings);
    const auto* deps_entry = find_chunk(table, AvsceneChunkType::dependencies);
    if (entities_entry == nullptr || types_entry == nullptr || data_entry == nullptr ||
        strings_entry == nullptr || deps_entry == nullptr) {
        return std::nullopt;
    }
    if (entities_entry->version != chunk_version || types_entry->version != chunk_version ||
        data_entry->version != chunk_version || strings_entry->version != chunk_version ||
        deps_entry->version != chunk_version) {
        return std::nullopt;
    }

    const auto entity_bytes = chunk_payload(bytes, *entities_entry);
    const auto type_bytes = chunk_payload(bytes, *types_entry);
    const auto data_bytes = chunk_payload(bytes, *data_entry);
    const auto string_bytes = chunk_payload(bytes, *strings_entry);
    const auto dep_bytes = chunk_payload(bytes, *deps_entry);
    if (!entity_bytes || !type_bytes || !data_bytes || !string_bytes || !dep_bytes) {
        return std::nullopt;
    }

    SceneDocument document{};
    document.asset_id = file_header.asset_id;
    document.flags = scene_header.flags;

    if (!read_records(*entity_bytes, 0, entity_bytes->size(), document.entities)) {
        return std::nullopt;
    }
    if (document.entities.size() != scene_header.entity_count) {
        return std::nullopt;
    }

    std::unordered_set<std::uint32_t> ids;
    ids.reserve(document.entities.size());
    for (const auto& entity : document.entities) {
        if (entity.id == avscene_no_entity || !ids.insert(entity.id).second) {
            return std::nullopt;
        }
    }

    std::vector<AvsceneComponentTypeEntry> types;
    if (!read_records(*type_bytes, 0, type_bytes->size(), types)) {
        return std::nullopt;
    }
    if (types.size() != scene_header.component_type_count) {
        return std::nullopt;
    }

    const auto strings = read_strings(*string_bytes);
    const auto dependencies = read_dependencies(*dep_bytes);
    if (!strings || !dependencies) {
        return std::nullopt;
    }
    document.strings = std::move(*strings);
    document.dependencies = std::move(*dependencies);

    for (const auto& entity : document.entities) {
        if (entity.name_index != avscene_no_string && entity.name_index >= document.strings.size()) {
            return std::nullopt;
        }
    }

    const auto slice_records = [&](const AvsceneComponentTypeEntry& entry, auto& out) -> bool {
        const auto stride = known_record_size(entry.type);
        if (stride == 0 || entry.data_size != static_cast<std::uint64_t>(entry.count) * stride) {
            return false;
        }
        return read_records(*data_bytes, static_cast<std::size_t>(entry.data_offset),
            static_cast<std::size_t>(entry.data_size), out);
    };

    for (const auto& entry : types) {
        if (entry.data_offset + entry.data_size > data_bytes->size()) {
            return std::nullopt;
        }

        if (!is_known_component(entry.type)) {
            AvsceneOpaqueComponents extra{
                .type = entry.type,
                .version = entry.version,
                .count = entry.count,
            };
            extra.bytes.assign(data_bytes->begin() + static_cast<std::ptrdiff_t>(entry.data_offset),
                data_bytes->begin() + static_cast<std::ptrdiff_t>(entry.data_offset + entry.data_size));
            document.extras.push_back(std::move(extra));
            continue;
        }
        if (entry.version != component_version) {
            return std::nullopt;
        }

        bool ok = false;
        switch (entry.type) {
        case AvsceneComponentType::transform:
            if (!document.transforms.empty()) {
                return std::nullopt;
            }
            ok = slice_records(entry, document.transforms);
            break;
        case AvsceneComponentType::camera:
            if (!document.cameras.empty()) {
                return std::nullopt;
            }
            ok = slice_records(entry, document.cameras);
            break;
        case AvsceneComponentType::mesh_renderer:
            if (!document.mesh_renderers.empty()) {
                return std::nullopt;
            }
            ok = slice_records(entry, document.mesh_renderers);
            break;
        case AvsceneComponentType::rigid_body:
            if (!document.rigid_bodies.empty()) {
                return std::nullopt;
            }
            ok = slice_records(entry, document.rigid_bodies);
            break;
        case AvsceneComponentType::sphere_collider:
            if (!document.sphere_colliders.empty()) {
                return std::nullopt;
            }
            ok = slice_records(entry, document.sphere_colliders);
            break;
        case AvsceneComponentType::box_collider:
            if (!document.box_colliders.empty()) {
                return std::nullopt;
            }
            ok = slice_records(entry, document.box_colliders);
            break;
        case AvsceneComponentType::spin:
            if (!document.spins.empty()) {
                return std::nullopt;
            }
            ok = slice_records(entry, document.spins);
            break;
        case AvsceneComponentType::bob:
            if (!document.bobs.empty()) {
                return std::nullopt;
            }
            ok = slice_records(entry, document.bobs);
            break;
        case AvsceneComponentType::prefab_instance:
            if (!document.prefab_instances.empty()) {
                return std::nullopt;
            }
            ok = slice_records(entry, document.prefab_instances);
            break;
        }
        if (!ok) {
            return std::nullopt;
        }
    }

    if (!entities_exist(document.entities, document.transforms) ||
        !entities_exist(document.entities, document.cameras) ||
        !entities_exist(document.entities, document.mesh_renderers) ||
        !entities_exist(document.entities, document.rigid_bodies) ||
        !entities_exist(document.entities, document.sphere_colliders) ||
        !entities_exist(document.entities, document.box_colliders) ||
        !entities_exist(document.entities, document.spins) ||
        !entities_exist(document.entities, document.bobs) ||
        !entities_exist(document.entities, document.prefab_instances)) {
        return std::nullopt;
    }

    return document;
}

std::vector<std::byte> write_avscene(const SceneDocument& document) {
    return write_scene_file(document, avscene_magic);
}

std::optional<SceneDocument> read_avscene(std::span<const std::byte> bytes) {
    return read_scene_file(bytes, avscene_magic);
}

std::vector<std::byte> write_avprefab(const SceneDocument& document) {
    return write_scene_file(document, avprefab_magic);
}

std::optional<SceneDocument> read_avprefab(std::span<const std::byte> bytes) {
    return read_scene_file(bytes, avprefab_magic);
}

bool save_avprefab(const std::filesystem::path& path, const SceneDocument& document) {
    const auto bytes = write_avprefab(document);
    std::ofstream file{path, std::ios::binary};
    if (!file) {
        return false;
    }
    file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(file);
}

std::optional<SceneDocument> load_avprefab(const std::filesystem::path& path) {
    std::ifstream file{path, std::ios::binary | std::ios::ate};
    if (!file) {
        return std::nullopt;
    }
    const auto size = static_cast<std::size_t>(file.tellg());
    file.seekg(0, std::ios::beg);
    std::vector<std::byte> bytes(size);
    if (size > 0 &&
        !file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size))) {
        return std::nullopt;
    }
    return read_avprefab(bytes);
}

bool save_avscene(const std::filesystem::path& path, const SceneDocument& document) {
    const auto bytes = write_avscene(document);
    std::ofstream file{path, std::ios::binary};
    if (!file) {
        return false;
    }
    file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return static_cast<bool>(file);
}

std::optional<SceneDocument> load_avscene(const std::filesystem::path& path) {
    std::ifstream file{path, std::ios::binary | std::ios::ate};
    if (!file) {
        return std::nullopt;
    }
    const auto size = static_cast<std::size_t>(file.tellg());
    file.seekg(0, std::ios::beg);
    std::vector<std::byte> bytes(size);
    if (size > 0 &&
        !file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size))) {
        return std::nullopt;
    }
    return read_avscene(bytes);
}

SceneDocument capture_avscene(Scene& scene, std::uint64_t asset_id) {
    SceneDocument document{};
    document.asset_id = asset_id;

    scene.world().each<Name>([&](Entity entity, const Name& name) {
        const auto id = document.add_entity(name.value);
        if (const auto* bob = scene.world().try_get<Bob>(entity)) {
            if (const auto* transform = scene.world().try_get<Transform>(entity)) {
                auto rest_pose = *transform;
                rest_pose.position = bob->rest;
                document.add_transform(id, rest_pose);
            }
            document.add_bob(id, *bob);
        } else if (const auto* transform = scene.world().try_get<Transform>(entity)) {
            document.add_transform(id, *transform);
        }
        if (const auto* camera = scene.world().try_get<Camera>(entity)) {
            document.add_camera(id, *camera);
        }
        if (const auto* renderer = scene.world().try_get<MeshRenderer>(entity)) {
            document.add_mesh_renderer(id, *renderer);
        }
        if (const auto* spin = scene.world().try_get<Spin>(entity)) {
            document.add_spin(id, *spin);
        }
        if (const auto* instance = scene.world().try_get<PrefabInstance>(entity)) {
            document.add_prefab_instance(id, instance->prefab_asset_id);
        }
    });
    document.rebuild_dependencies();
    return document;
}

namespace {

PrefabInstantiation instantiate_document(
    Scene& scene, const SceneDocument& document, const Transform* world) {
    std::unordered_map<std::uint32_t, Entity> entities;
    entities.reserve(document.entities.size());

    PrefabInstantiation result{};
    result.entities.reserve(document.entities.size());

    for (const auto& record : document.entities) {
        std::string_view name{};
        if (record.name_index != avscene_no_string && record.name_index < document.strings.size()) {
            name = document.strings[record.name_index];
        }
        auto handle = scene.create_entity(name);
        entities.emplace(record.id, handle.id());
        if (!result.root) {
            result.root = handle;
        }
        result.entities.push_back(handle);
    }

    const auto lookup = [&](std::uint32_t id) -> Entity {
        const auto it = entities.find(id);
        AV_ENSURE(it != entities.end());
        return it->second;
    };

    for (const auto& record : document.transforms) {
        Transform local{
            .position = {record.position[0], record.position[1], record.position[2]},
            .rotation = {record.rotation[0], record.rotation[1], record.rotation[2]},
            .scale = {record.scale[0], record.scale[1], record.scale[2]},
        };
        if (world != nullptr) {
            local = compose_transform(*world, local);
        }
        scene.world().emplace<Transform>(lookup(record.entity_id), local);
    }
    for (const auto& record : document.cameras) {
        scene.world().emplace<Camera>(lookup(record.entity_id), Camera{
            .fov_y_degrees = record.fov_y_degrees,
            .aspect = record.aspect,
            .near_plane = record.near_plane,
            .far_plane = record.far_plane,
            .primary = record.primary != 0,
        });
    }
    for (const auto& record : document.mesh_renderers) {
        scene.world().emplace<MeshRenderer>(lookup(record.entity_id), MeshRenderer{
            .mesh_asset_id = record.mesh_asset_id,
            .material_asset_id = record.material_asset_id,
            .visible = record.visible != 0,
        });
    }
    for (const auto& record : document.spins) {
        scene.world().emplace<Spin>(lookup(record.entity_id), Spin{
            .axis = {record.axis[0], record.axis[1], record.axis[2]},
            .speed = record.speed,
        });
    }
    for (const auto& record : document.bobs) {
        const auto entity = lookup(record.entity_id);
        Bob bob{
            .axis = {record.axis[0], record.axis[1], record.axis[2]},
            .amplitude = record.amplitude,
            .frequency = record.frequency,
        };
        if (const auto* transform = scene.world().try_get<Transform>(entity)) {
            bob.rest = transform->position;
        }
        scene.world().emplace<Bob>(entity, bob);
    }
    for (const auto& record : document.prefab_instances) {
        scene.world().emplace<PrefabInstance>(lookup(record.entity_id), PrefabInstance{
            .prefab_asset_id = record.prefab_asset_id,
        });
    }
    return result;
}

}  // namespace

void instantiate_avscene(Scene& scene, const SceneDocument& document) {
    instantiate_document(scene, document, nullptr);
}

PrefabInstantiation instantiate_avprefab(
    Scene& scene, const SceneDocument& prefab, const Transform& transform) {
    return instantiate_document(scene, prefab, &transform);
}

}  // namespace avernal
