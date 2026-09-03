#pragma once

#include <avernal/scene/avscene.hpp>
#include <avernal/scene/scene.hpp>
#include <avernal/scene/transform.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <vector>

namespace avernal {

inline constexpr std::array<char, 4> avprefab_magic{'A', 'V', 'P', 'F'};

[[nodiscard]] Transform compose_transform(const Transform& parent, const Transform& local) noexcept;

[[nodiscard]] std::vector<std::byte> write_avprefab(const SceneDocument& document);
[[nodiscard]] std::optional<SceneDocument> read_avprefab(std::span<const std::byte> bytes);

[[nodiscard]] bool save_avprefab(const std::filesystem::path& path, const SceneDocument& document);
[[nodiscard]] std::optional<SceneDocument> load_avprefab(const std::filesystem::path& path);

struct PrefabInstantiation {
    SceneEntity root{};
    std::vector<SceneEntity> entities{};
};

[[nodiscard]] PrefabInstantiation instantiate_avprefab(
    Scene& scene, const SceneDocument& prefab, const Transform& transform = {});

std::size_t expand_prefab_instances(Scene& scene, const SceneDocument& prefab);

void tick_spin(Scene& scene, float dt);
void tick_bob(Scene& scene, float time);

}  // namespace avernal
