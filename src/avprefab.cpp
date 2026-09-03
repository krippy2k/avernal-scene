#include <avernal/scene/avprefab.hpp>

#include <avernal/scene/bob.hpp>
#include <avernal/scene/prefab_instance.hpp>
#include <avernal/scene/spin.hpp>

#include <cmath>
#include <numbers>
#include <vector>

namespace avernal {

Transform compose_transform(const Transform& parent, const Transform& local) noexcept {
    Transform out{};
    out.position.x = parent.position.x + local.position.x * parent.scale.x;
    out.position.y = parent.position.y + local.position.y * parent.scale.y;
    out.position.z = parent.position.z + local.position.z * parent.scale.z;
    out.rotation.x = parent.rotation.x + local.rotation.x;
    out.rotation.y = parent.rotation.y + local.rotation.y;
    out.rotation.z = parent.rotation.z + local.rotation.z;
    out.scale.x = parent.scale.x * local.scale.x;
    out.scale.y = parent.scale.y * local.scale.y;
    out.scale.z = parent.scale.z * local.scale.z;
    return out;
}

std::size_t expand_prefab_instances(Scene& scene, const SceneDocument& prefab) {
    std::vector<Entity> placeholders;
    scene.each<PrefabInstance>([&](Entity entity, const PrefabInstance& instance) {
        if (prefab.asset_id != 0 && instance.prefab_asset_id != prefab.asset_id) {
            return;
        }
        placeholders.push_back(entity);
    });

    std::size_t spawned = 0;
    for (const Entity id : placeholders) {
        Transform transform = Transform::identity();
        if (const auto* local = scene.world().try_get<Transform>(id)) {
            transform = *local;
        }
        spawned += instantiate_avprefab(scene, prefab, transform).entities.size();
        scene.world().destroy(id);
    }
    return spawned;
}

void tick_spin(Scene& scene, float dt) {
    if (dt == 0.0f) {
        return;
    }
    scene.each<Transform, Spin>([&](Entity, Transform& transform, const Spin& spin) {
        transform.rotation.x += spin.axis.x * spin.speed * dt;
        transform.rotation.y += spin.axis.y * spin.speed * dt;
        transform.rotation.z += spin.axis.z * spin.speed * dt;
    });
}

void tick_bob(Scene& scene, float time) {
    scene.each<Transform, Bob>([&](Entity, Transform& transform, const Bob& bob) {
        const float phase = bob.rest.x * 1.37f + bob.rest.z * 0.91f;
        const float wave =
            std::sin(time * bob.frequency * (2.0f * std::numbers::pi_v<float>) + phase) * bob.amplitude;
        transform.position.x = bob.rest.x + bob.axis.x * wave;
        transform.position.y = bob.rest.y + bob.axis.y * wave;
        transform.position.z = bob.rest.z + bob.axis.z * wave;
    });
}

}  // namespace avernal
