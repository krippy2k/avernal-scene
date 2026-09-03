#include <avernal/scene/avscene.hpp>
#include <avernal/scene/scene.hpp>

#include <print>

int main() {
    avernal::Scene scene;

    auto cube1 = scene.create_entity("Cube 1");
    cube1.add<avernal::Transform>(avernal::Transform{.position = {0.0f, 0.0f, 0.0f}});
    cube1.add<avernal::MeshRenderer>(avernal::MeshRenderer{.mesh_asset_id = 1, .material_asset_id = 2});

    auto cube2 = scene.create_entity("Cube 2");
    cube2.add<avernal::Transform>(avernal::Transform{.position = {2.0f, 0.0f, 0.0f}});
    cube2.add<avernal::MeshRenderer>(avernal::MeshRenderer{.mesh_asset_id = 1, .material_asset_id = 2});

    auto camera = scene.create_entity("Camera");
    camera.add<avernal::Transform>(avernal::Transform{.position = {0.0f, 1.0f, -6.0f}});
    camera.add<avernal::Camera>();

    const auto document = avernal::capture_avscene(scene, 1);
    const auto bytes = avernal::write_avscene(document);
    const auto loaded_document = avernal::read_avscene(bytes);
    if (!loaded_document) {
        std::println("failed to roundtrip avscene");
        return 1;
    }

    avernal::Scene loaded;
    avernal::instantiate_avscene(loaded, *loaded_document);

    std::println("bytes = {}", bytes.size());
    std::println("entities = {}", loaded.size());
    std::println("dependencies = {}", loaded_document->dependencies.size());
    loaded.each<avernal::Name, avernal::Transform>(
        [](avernal::Entity, const avernal::Name& name, const avernal::Transform& transform) {
            std::println("{} at ({}, {}, {})", name.value, transform.position.x, transform.position.y,
                transform.position.z);
        });

    if (auto primary = loaded.primary_camera()) {
        std::println("primary camera = {}", primary.name());
    }
    return 0;
}
