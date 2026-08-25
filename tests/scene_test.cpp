#include <avernal/scene/scene.hpp>

#include <gtest/gtest.h>

#include <cstdint>
#include <string_view>
#include <vector>

TEST(Scene, CreateNamedEntities) {
    avernal::Scene scene;
    EXPECT_TRUE(scene.empty());

    const auto cube = scene.create_entity("Cube 1");
    EXPECT_TRUE(cube);
    EXPECT_TRUE(scene.is_alive(cube));
    EXPECT_EQ(cube.name(), "Cube 1");
    EXPECT_EQ(scene.size(), 1u);
    EXPECT_TRUE(cube.has<avernal::Name>());
}

TEST(Scene, AddGetRemoveComponents) {
    avernal::Scene scene;
    auto cube = scene.create_entity("Cube 1");
    cube.add<avernal::Transform>(avernal::Transform{.position = {1.0f, 2.0f, 3.0f}});
    cube.add<avernal::MeshRenderer>();

    EXPECT_TRUE(cube.has<avernal::Transform>());
    EXPECT_TRUE(cube.has<avernal::MeshRenderer>());
    EXPECT_EQ(cube.get<avernal::Transform>().position, (avernal::Transform::Vec3{1.0f, 2.0f, 3.0f}));
    EXPECT_EQ(cube.get<avernal::Transform>().scale, (avernal::Transform::Vec3{1.0f, 1.0f, 1.0f}));
    EXPECT_TRUE(cube.get<avernal::MeshRenderer>().visible);

    EXPECT_TRUE(cube.remove<avernal::MeshRenderer>());
    EXPECT_FALSE(cube.has<avernal::MeshRenderer>());
    EXPECT_EQ(cube.try_get<avernal::MeshRenderer>(), nullptr);
}

TEST(Scene, AddReturnsHandleForChaining) {
    avernal::Scene scene;
    const auto cube = scene.create_entity("Cube 1")
                          .add<avernal::Transform>(avernal::Transform{.position = {0.0f, 1.0f, 0.0f}})
                          .add<avernal::MeshRenderer>();

    EXPECT_TRUE((cube.has<avernal::Transform>()));
    EXPECT_TRUE((cube.has<avernal::MeshRenderer>()));
    EXPECT_EQ(cube.name(), "Cube 1");
}

TEST(Scene, FindByName) {
    avernal::Scene scene;
    [[maybe_unused]] const auto cube1 = scene.create_entity("Cube 1");
    const auto cube2 = scene.create_entity("Cube 2");
    [[maybe_unused]] const auto camera = scene.create_entity("Camera");

    const auto found = scene.find("Cube 2");
    EXPECT_TRUE(found);
    EXPECT_EQ(found.id(), cube2.id());
    EXPECT_FALSE(scene.find("Missing"));
}

TEST(Scene, RenameEntity) {
    avernal::Scene scene;
    auto cube = scene.create_entity("Cube 1");
    cube.set_name("Hero Cube");
    EXPECT_EQ(cube.name(), "Hero Cube");
    EXPECT_TRUE(scene.find("Hero Cube"));
    EXPECT_FALSE(scene.find("Cube 1"));
}

TEST(Scene, DestroyEntity) {
    avernal::Scene scene;
    auto cube = scene.create_entity("Cube 1");
    cube.add<avernal::Transform>();
    cube.destroy();

    EXPECT_FALSE(cube);
    EXPECT_FALSE(scene.find("Cube 1"));
    EXPECT_TRUE(scene.empty());
}

TEST(Scene, DestroyFromScene) {
    avernal::Scene scene;
    const auto cube = scene.create_entity("Cube 1");
    scene.destroy(cube);
    EXPECT_FALSE(scene.is_alive(cube));
    EXPECT_EQ(scene.size(), 0u);
}

TEST(Scene, ClearInvalidatesHandles) {
    avernal::Scene scene;
    auto cube = scene.create_entity("Cube 1");
    cube.add<avernal::Transform>();
    scene.clear();

    EXPECT_TRUE(scene.empty());
    EXPECT_FALSE(cube);
    EXPECT_FALSE(scene.find("Cube 1"));
}

TEST(Scene, DefaultTransformScaleIsOne) {
    const auto transform = avernal::Transform::identity();
    EXPECT_EQ(transform.position, avernal::Transform::Vec3{});
    EXPECT_EQ(transform.scale, (avernal::Transform::Vec3{1.0f, 1.0f, 1.0f}));
}

TEST(Scene, PrimaryCamera) {
    avernal::Scene scene;
    auto cube = scene.create_entity("Cube 1");
    cube.add<avernal::Transform>();

    auto camera = scene.create_entity("Camera");
    camera.add<avernal::Transform>(avernal::Transform{.position = {0.0f, 1.0f, -6.0f}});
    camera.add<avernal::Camera>();

    const auto primary = scene.primary_camera();
    EXPECT_TRUE(primary);
    EXPECT_EQ(primary.name(), "Camera");
    EXPECT_TRUE(primary.get<avernal::Camera>().primary);
}

TEST(Scene, ViewNamedTransforms) {
    avernal::Scene scene;
    scene.create_entity("Cube 1").add<avernal::Transform>(avernal::Transform{.position = {0.0f, 0.0f, 0.0f}});
    scene.create_entity("Cube 2").add<avernal::Transform>(avernal::Transform{.position = {2.0f, 0.0f, 0.0f}});
    scene.create_entity("Camera").add<avernal::Camera>();

    std::vector<std::string_view> names;
    std::uint32_t count = 0;
    scene.each<avernal::Name, avernal::Transform>(
        [&](avernal::Entity, const avernal::Name& name, const avernal::Transform&) {
            ++count;
            names.push_back(name.value);
        });

    EXPECT_EQ(count, 2u);
    EXPECT_EQ(names.size(), 2u);
}

TEST(Scene, WorldEscapeHatch) {
    avernal::Scene scene;
    const auto cube = scene.create_entity("Cube 1").add<avernal::Transform>();
    EXPECT_TRUE(scene.world().is_alive(cube.id()));
    EXPECT_TRUE((scene.world().has<avernal::Transform>(cube.id())));
}
