#include <avernal/scene/scene.hpp>

#include <print>

int main() {
    avernal::Scene scene;

    auto cube1 = scene.create_entity("Cube 1");
    cube1.add<avernal::Transform>(avernal::Transform{.position = {0.0f, 0.0f, 0.0f}});
    cube1.add<avernal::MeshRenderer>();

    auto cube2 = scene.create_entity("Cube 2");
    cube2.add<avernal::Transform>(avernal::Transform{.position = {2.0f, 0.0f, 0.0f}});
    cube2.add<avernal::MeshRenderer>();

    auto camera = scene.create_entity("Camera");
    camera.add<avernal::Transform>(avernal::Transform{.position = {0.0f, 1.0f, -6.0f}});
    camera.add<avernal::Camera>();

    std::println("entities = {}", scene.size());
    scene.each<avernal::Name, avernal::Transform>(
        [](avernal::Entity, const avernal::Name& name, const avernal::Transform& transform) {
            std::println("{} at ({}, {}, {})", name.value, transform.position.x, transform.position.y,
                transform.position.z);
        });

    if (auto primary = scene.primary_camera()) {
        std::println("primary camera = {}", primary.name());
    }
    return 0;
}
