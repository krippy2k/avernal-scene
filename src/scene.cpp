#include <avernal/scene/scene.hpp>

#include <string>

namespace avernal {

SceneEntity Scene::create_entity(std::string_view name) {
    const Entity id = world_.create();
    world_.emplace<Name>(id, std::string{name});
    return SceneEntity{this, id};
}

void Scene::destroy(SceneEntity entity) {
    AV_ASSERT(entity.scene_ == this);
    AV_ASSERT(is_alive(entity));
    world_.destroy(entity.id_);
}

void Scene::clear() { world_.clear(); }

SceneEntity Scene::find(std::string_view name) {
    for (auto&& [id, component] : world_.view<Name>()) {
        if (component.value == name) {
            return SceneEntity{this, id};
        }
    }
    return {};
}

SceneEntity Scene::primary_camera() {
    for (auto&& [id, camera] : world_.view<Camera>()) {
        if (camera.primary) {
            return SceneEntity{this, id};
        }
    }
    return {};
}

bool Scene::is_alive(SceneEntity entity) const noexcept {
    return entity.scene_ == this && world_.is_alive(entity.id_);
}

bool SceneEntity::is_alive() const noexcept {
    return scene_ != nullptr && scene_->world_.is_alive(id_);
}

Scene& SceneEntity::scene() const {
    AV_ASSERT(scene_ != nullptr);
    return *scene_;
}

std::string_view SceneEntity::name() const {
    AV_ASSERT(is_alive());
    return get<Name>().value;
}

void SceneEntity::set_name(std::string_view name) {
    AV_ASSERT(is_alive());
    get<Name>().value = std::string{name};
}

void SceneEntity::destroy() {
    AV_ASSERT(scene_ != nullptr);
    scene_->destroy(*this);
}

}  // namespace avernal
