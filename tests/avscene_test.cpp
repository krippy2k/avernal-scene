#include <avernal/scene/avscene.hpp>

#include <gtest/gtest.h>

#include <cstring>
#include <filesystem>

namespace {

[[nodiscard]] avernal::SceneDocument make_collectathon_like_scene() {
    avernal::SceneDocument document{};
    document.asset_id = 0xA11CE5;
    document.flags = 0;

    const auto platform = document.add_entity("Platform");
    document.add_transform(platform, avernal::Transform{
        .position = {0.0f, -0.15f, 0.0f},
        .scale = {16.0f, 0.3f, 16.0f},
    });
    document.add_mesh_renderer(platform, avernal::MeshRenderer{
        .mesh_asset_id = 11,
        .material_asset_id = 21,
        .visible = true,
    });
    document.add_rigid_body(platform, avernal::AvsceneBodyMotion::static_body, 0.0f, 0.7f, 0.0f, false);
    document.add_box_collider(platform, {8.0f, 0.15f, 8.0f});

    const auto player = document.add_entity("Player");
    document.add_transform(player, avernal::Transform{.position = {0.0f, 1.25f, 0.0f}});
    document.add_mesh_renderer(player, avernal::MeshRenderer{
        .mesh_asset_id = 12,
        .material_asset_id = 22,
    });
    document.add_rigid_body(player, avernal::AvsceneBodyMotion::dynamic, 1.0f, 0.85f, 0.15f, true);
    document.add_sphere_collider(player, 0.5f);

    const auto coin = document.add_entity("Coin");
    document.add_transform(coin, avernal::Transform{.position = {4.0f, 0.4f, 4.0f}});
    document.add_mesh_renderer(coin, avernal::MeshRenderer{
        .mesh_asset_id = 12,
        .material_asset_id = 23,
    });

    const auto camera = document.add_entity("Camera");
    document.add_transform(camera, avernal::Transform{.position = {5.0f, 6.75f, 9.0f}});
    document.add_camera(camera, avernal::Camera{.fov_y_degrees = 50.0f, .primary = true});

    return document;
}

}  // namespace

TEST(Avscene, EmptyRoundtrip) {
    const avernal::SceneDocument original{};
    const auto bytes = avernal::write_avscene(original);
    ASSERT_GE(bytes.size(), sizeof(avernal::AvsceneFileHeader) + sizeof(avernal::AvsceneHeader));

    avernal::AvsceneFileHeader header{};
    std::memcpy(&header, bytes.data(), sizeof(header));
    EXPECT_EQ(header.magic[0], 'A');
    EXPECT_EQ(header.magic[1], 'V');
    EXPECT_EQ(header.magic[2], 'S');
    EXPECT_EQ(header.magic[3], 'C');
    EXPECT_EQ(header.format_version, avernal::avscene_version);

    const auto loaded = avernal::read_avscene(bytes);
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(*loaded, original);
}

TEST(Avscene, RoundtripsEntitiesComponentsStringsAndDependencies) {
    const auto original = make_collectathon_like_scene();
    const auto loaded = avernal::read_avscene(avernal::write_avscene(original));
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded->asset_id, original.asset_id);
    EXPECT_EQ(loaded->entities.size(), 4u);
    EXPECT_EQ(loaded->strings, (std::vector<std::string>{"Platform", "Player", "Coin", "Camera"}));
    EXPECT_EQ(loaded->transforms.size(), 4u);
    EXPECT_EQ(loaded->cameras.size(), 1u);
    EXPECT_EQ(loaded->mesh_renderers.size(), 3u);
    EXPECT_EQ(loaded->rigid_bodies.size(), 2u);
    EXPECT_EQ(loaded->sphere_colliders.size(), 1u);
    EXPECT_EQ(loaded->box_colliders.size(), 1u);
    EXPECT_EQ(loaded->sphere_colliders[0].radius, 0.5f);
    EXPECT_EQ(loaded->box_colliders[0].half_extents[0], 8.0f);
    ASSERT_EQ(loaded->dependencies.size(), 5u);
    EXPECT_EQ(loaded->dependencies[0].asset_id, 11u);
    EXPECT_EQ(loaded->dependencies[0].asset_type, avernal::AvsceneAssetType::mesh);
    EXPECT_EQ(*loaded, original);
}

TEST(Avscene, InternsDuplicateNames) {
    avernal::SceneDocument document{};
    const auto a = document.add_entity("Coin");
    const auto b = document.add_entity("Coin");
    EXPECT_EQ(document.strings.size(), 1u);
    EXPECT_EQ(document.entities[0].name_index, document.entities[1].name_index);
    EXPECT_NE(a, b);
}

TEST(Avscene, OpaqueComponentTypesRoundtrip) {
    avernal::SceneDocument document{};
    const auto entity = document.add_entity("Scripted");
    document.extras.push_back(avernal::AvsceneOpaqueComponents{
        .type = static_cast<avernal::AvsceneComponentType>(100),
        .version = 3,
        .count = 1,
        .bytes = {std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}},
    });
    (void)entity;

    const auto loaded = avernal::read_avscene(avernal::write_avscene(document));
    ASSERT_TRUE(loaded.has_value());
    ASSERT_EQ(loaded->extras.size(), 1u);
    EXPECT_EQ(loaded->extras[0].type, static_cast<avernal::AvsceneComponentType>(100));
    EXPECT_EQ(loaded->extras[0].version, 3u);
    EXPECT_EQ(loaded->extras[0].count, 1u);
    ASSERT_EQ(loaded->extras[0].bytes.size(), 4u);
    EXPECT_EQ(loaded->extras[0].bytes[0], std::byte{1});
}

TEST(Avscene, RejectsBadMagicAndTruncation) {
    auto bytes = avernal::write_avscene({});
    bytes[0] = std::byte{'X'};
    EXPECT_FALSE(avernal::read_avscene(bytes).has_value());

    const std::byte truncated[] = {std::byte{'A'}, std::byte{'V'}, std::byte{'S'}, std::byte{'C'}};
    EXPECT_FALSE(avernal::read_avscene(truncated).has_value());
}

TEST(Avscene, RejectsDuplicateEntityIdsAndDanglingComponents) {
    avernal::SceneDocument duplicate{};
    duplicate.entities.push_back({.id = 1, .name_index = avernal::avscene_no_string, .flags = 0, .reserved = 0});
    duplicate.entities.push_back({.id = 1, .name_index = avernal::avscene_no_string, .flags = 0, .reserved = 0});
    EXPECT_FALSE(avernal::read_avscene(avernal::write_avscene(duplicate)).has_value());

    avernal::SceneDocument dangling{};
    dangling.entities.push_back({.id = 1, .name_index = avernal::avscene_no_string, .flags = 0, .reserved = 0});
    dangling.transforms.push_back({
        .entity_id = 99,
        .position = {1.0f, 2.0f, 3.0f},
        .rotation = {},
        .scale = {1.0f, 1.0f, 1.0f},
    });
    EXPECT_FALSE(avernal::read_avscene(avernal::write_avscene(dangling)).has_value());
}

TEST(Avscene, FileRoundtrip) {
    const auto path = std::filesystem::temp_directory_path() / "avernal-test.avscene";
    const auto original = make_collectathon_like_scene();
    ASSERT_TRUE(avernal::save_avscene(path, original));
    const auto loaded = avernal::load_avscene(path);
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(*loaded, original);
    std::filesystem::remove(path);
}

TEST(Avscene, MissingFileReturnsNull) {
    EXPECT_FALSE(avernal::load_avscene("no-such-file.avscene").has_value());
}

TEST(Avscene, CapturesAndInstantiatesScene) {
    avernal::Scene source;
    auto cube = source.create_entity("Cube 1");
    cube.add<avernal::Transform>(avernal::Transform{.position = {2.0f, 0.0f, 0.0f}});
    cube.add<avernal::MeshRenderer>(avernal::MeshRenderer{
        .mesh_asset_id = 7,
        .material_asset_id = 8,
        .visible = false,
    });
    auto camera = source.create_entity("Camera");
    camera.add<avernal::Transform>(avernal::Transform{.position = {0.0f, 1.0f, -6.0f}});
    camera.add<avernal::Camera>(avernal::Camera{.fov_y_degrees = 45.0f});

    const auto document = avernal::capture_avscene(source, 42);
    EXPECT_EQ(document.asset_id, 42u);
    EXPECT_EQ(document.entities.size(), 2u);
    EXPECT_EQ(document.transforms.size(), 2u);
    EXPECT_EQ(document.cameras.size(), 1u);
    EXPECT_EQ(document.mesh_renderers.size(), 1u);
    EXPECT_EQ(document.mesh_renderers[0].visible, 0);
    ASSERT_EQ(document.dependencies.size(), 2u);

    avernal::Scene loaded;
    avernal::instantiate_avscene(loaded, document);
    EXPECT_EQ(loaded.size(), 2u);

    const auto loaded_cube = loaded.find("Cube 1");
    ASSERT_TRUE(loaded_cube);
    EXPECT_EQ(loaded_cube.get<avernal::Transform>().position, (avernal::Transform::Vec3{2.0f, 0.0f, 0.0f}));
    EXPECT_EQ(loaded_cube.get<avernal::MeshRenderer>().mesh_asset_id, 7u);
    EXPECT_EQ(loaded_cube.get<avernal::MeshRenderer>().material_asset_id, 8u);
    EXPECT_FALSE(loaded_cube.get<avernal::MeshRenderer>().visible);
    EXPECT_EQ(loaded_cube.get<avernal::MeshRenderer>().mesh, nullptr);

    const auto loaded_camera = loaded.primary_camera();
    ASSERT_TRUE(loaded_camera);
    EXPECT_EQ(loaded_camera.get<avernal::Camera>().fov_y_degrees, 45.0f);
}
