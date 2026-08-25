#pragma once

#include <avernal/core/assert.hpp>
#include <avernal/ecs/ecs.hpp>
#include <avernal/scene/camera.hpp>
#include <avernal/scene/mesh_renderer.hpp>
#include <avernal/scene/name.hpp>
#include <avernal/scene/transform.hpp>

#include <cstddef>
#include <string_view>
#include <utility>

namespace avernal {

class Scene;

class SceneEntity {
public:
    SceneEntity() = default;

    template<typename T, typename... Args>
    SceneEntity add(Args&&... args);

    template<typename T>
    bool remove();

    template<typename T>
    [[nodiscard]] bool has() const;

    template<typename T>
    [[nodiscard]] T& get();

    template<typename T>
    [[nodiscard]] const T& get() const;

    template<typename T>
    [[nodiscard]] T* try_get();

    template<typename T>
    [[nodiscard]] const T* try_get() const;

    [[nodiscard]] std::string_view name() const;
    void set_name(std::string_view name);

    void destroy();

    [[nodiscard]] Entity id() const noexcept { return id_; }
    [[nodiscard]] bool is_alive() const noexcept;
    [[nodiscard]] explicit operator bool() const noexcept { return is_alive(); }

    [[nodiscard]] Scene& scene() const;
    [[nodiscard]] constexpr auto operator<=>(const SceneEntity&) const noexcept = default;
    [[nodiscard]] constexpr bool operator==(const SceneEntity&) const noexcept = default;

private:
    friend class Scene;

    SceneEntity(Scene* scene, Entity id) noexcept : scene_(scene), id_(id) {}

    Scene* scene_{};
    Entity id_{};
};

class Scene {
public:
    Scene() = default;
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;
    Scene(Scene&&) = delete;
    Scene& operator=(Scene&&) = delete;
    ~Scene() = default;

    [[nodiscard]] SceneEntity create_entity(std::string_view name = {});
    void destroy(SceneEntity entity);
    void clear();

    [[nodiscard]] SceneEntity find(std::string_view name);
    [[nodiscard]] SceneEntity primary_camera();

    [[nodiscard]] bool is_alive(SceneEntity entity) const noexcept;
    [[nodiscard]] std::size_t size() const noexcept { return world_.size(); }
    [[nodiscard]] bool empty() const noexcept { return world_.empty(); }

    [[nodiscard]] World& world() noexcept { return world_; }
    [[nodiscard]] const World& world() const noexcept { return world_; }

    template<typename... Ts>
    [[nodiscard]] View<Ts...> view() {
        return world_.view<Ts...>();
    }

    template<typename... Ts, typename Fn>
    void each(Fn&& fn) {
        world_.each<Ts...>(std::forward<Fn>(fn));
    }

private:
    friend class SceneEntity;

    World world_;
};

template<typename T, typename... Args>
SceneEntity SceneEntity::add(Args&&... args) {
    AV_ASSERT(is_alive());
    scene_->world_.emplace<T>(id_, std::forward<Args>(args)...);
    return *this;
}

template<typename T>
bool SceneEntity::remove() {
    AV_ASSERT(is_alive());
    return scene_->world_.remove<T>(id_);
}

template<typename T>
bool SceneEntity::has() const {
    AV_ASSERT(is_alive());
    return scene_->world_.has<T>(id_);
}

template<typename T>
T& SceneEntity::get() {
    AV_ASSERT(is_alive());
    return scene_->world_.get<T>(id_);
}

template<typename T>
const T& SceneEntity::get() const {
    AV_ASSERT(is_alive());
    return scene_->world_.get<T>(id_);
}

template<typename T>
T* SceneEntity::try_get() {
    if (!is_alive()) {
        return nullptr;
    }
    return scene_->world_.try_get<T>(id_);
}

template<typename T>
const T* SceneEntity::try_get() const {
    if (!is_alive()) {
        return nullptr;
    }
    return scene_->world_.try_get<T>(id_);
}

}  // namespace avernal
