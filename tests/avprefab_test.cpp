#include <avernal/scene/avprefab.hpp>

#include <gtest/gtest.h>

#include <cstring>
#include <filesystem>

namespace {

[[nodiscard]] avernal::SceneDocument make_coin_prefab() {
    avernal::SceneDocument document{};
    document.asset_id = 0xC01A;
    const auto coin = document.add_entity("Coin");
    document.add_transform(coin, avernal::Transform{.position = {0.0f, 0.1f, 0.0f}});
    document.add_mesh_renderer(coin, avernal::MeshRenderer{
        .mesh_asset_id = 12,
        .material_asset_id = 23,
    });
    document.add_spin(coin, avernal::Spin{.axis = {0.0f, 1.0f, 0.0f}, .speed = 2.4f});
    document.add_bob(coin, avernal::Bob{.amplitude = 0.12f, .frequency = 2.2f});
    return document;
}

}  // namespace

TEST(Avprefab, EmptyRoundtripUsesPrefabMagic) {
    const avernal::SceneDocument original{};
    const auto bytes = avernal::write_avprefab(original);
    ASSERT_GE(bytes.size(), sizeof(avernal::AvsceneFileHeader));

    avernal::AvsceneFileHeader header{};
    std::memcpy(&header, bytes.data(), sizeof(header));
    EXPECT_EQ(header.magic[0], 'A');
    EXPECT_EQ(header.magic[1], 'V');
    EXPECT_EQ(header.magic[2], 'P');
    EXPECT_EQ(header.magic[3], 'F');

    const auto loaded = avernal::read_avprefab(bytes);
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(*loaded, original);
    EXPECT_FALSE(avernal::read_avscene(bytes).has_value());
}

TEST(Avprefab, RoundtripsMeshSpinAndBob) {
    const auto original = make_coin_prefab();
    const auto loaded = avernal::read_avprefab(avernal::write_avprefab(original));
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(*loaded, original);
    ASSERT_EQ(loaded->spins.size(), 1u);
    EXPECT_FLOAT_EQ(loaded->spins[0].speed, 2.4f);
    ASSERT_EQ(loaded->bobs.size(), 1u);
    EXPECT_FLOAT_EQ(loaded->bobs[0].amplitude, 0.12f);
    ASSERT_EQ(loaded->dependencies.size(), 2u);
}

TEST(Avprefab, SceneRejectsPrefabMagic) {
    const auto prefab_bytes = avernal::write_avprefab({});
    EXPECT_FALSE(avernal::read_avscene(prefab_bytes).has_value());
    const auto scene_bytes = avernal::write_avscene({});
    EXPECT_FALSE(avernal::read_avprefab(scene_bytes).has_value());
}

TEST(Avprefab, InstantiatesWithWorldTransform) {
    const auto prefab = make_coin_prefab();
    avernal::Scene scene;
    const auto spawned = avernal::instantiate_avprefab(scene, prefab,
        avernal::Transform{.position = {4.0f, 0.5f, -2.0f}, .scale = {2.0f, 2.0f, 2.0f}});
    ASSERT_EQ(spawned.entities.size(), 1u);
    ASSERT_TRUE(spawned.root);

    const auto& transform = spawned.root.get<avernal::Transform>();
    EXPECT_FLOAT_EQ(transform.position.x, 4.0f);
    EXPECT_FLOAT_EQ(transform.position.y, 0.7f);
    EXPECT_FLOAT_EQ(transform.position.z, -2.0f);
    EXPECT_FLOAT_EQ(transform.scale.x, 2.0f);

    EXPECT_EQ(spawned.root.get<avernal::MeshRenderer>().mesh_asset_id, 12u);
    EXPECT_FLOAT_EQ(spawned.root.get<avernal::Spin>().speed, 2.4f);
    EXPECT_FLOAT_EQ(spawned.root.get<avernal::Bob>().rest.y, 0.7f);
}

TEST(Avprefab, ExpandsScenePrefabInstances) {
    avernal::SceneDocument scene_document{};
    const auto platform = scene_document.add_entity("Platform");
    scene_document.add_transform(platform, avernal::Transform{.position = {0.0f, -0.15f, 0.0f}});
    const auto coin = scene_document.add_entity("Coin");
    scene_document.add_transform(coin, avernal::Transform{.position = {4.0f, 0.52f, 4.0f}});
    scene_document.add_prefab_instance(coin, 0xC01A);

    avernal::Scene scene;
    avernal::instantiate_avscene(scene, scene_document);
    EXPECT_EQ(scene.size(), 2u);

    const auto prefab = make_coin_prefab();
    EXPECT_EQ(avernal::expand_prefab_instances(scene, prefab), 1u);
    EXPECT_EQ(scene.size(), 2u);

    const auto spawned = scene.find("Coin");
    ASSERT_TRUE(spawned);
    EXPECT_TRUE(spawned.has<avernal::MeshRenderer>());
    EXPECT_TRUE(spawned.has<avernal::Spin>());
    EXPECT_TRUE(spawned.has<avernal::Bob>());
    EXPECT_FALSE(spawned.has<avernal::PrefabInstance>());
    EXPECT_FLOAT_EQ(spawned.get<avernal::Transform>().position.x, 4.0f);
    EXPECT_FLOAT_EQ(spawned.get<avernal::Transform>().position.y, 0.62f);
}

TEST(Avprefab, TickSpinAndBob) {
    avernal::Scene scene;
    auto coin = scene.create_entity("Coin");
    coin.add<avernal::Transform>(avernal::Transform{.position = {0.0f, 1.0f, 0.0f}});
    coin.add<avernal::Spin>(avernal::Spin{.speed = 2.0f});
    coin.add<avernal::Bob>(avernal::Bob{
        .amplitude = 0.5f,
        .frequency = 1.0f,
        .rest = {0.0f, 1.0f, 0.0f},
    });

    avernal::tick_spin(scene, 0.5f);
    EXPECT_FLOAT_EQ(coin.get<avernal::Transform>().rotation.y, 1.0f);

    avernal::tick_bob(scene, 0.0f);
    EXPECT_FLOAT_EQ(coin.get<avernal::Transform>().position.y, 1.0f);

    avernal::tick_bob(scene, 0.25f);
    EXPECT_FLOAT_EQ(coin.get<avernal::Transform>().position.y, 1.5f);
}

TEST(Avprefab, FileRoundtrip) {
    const auto path = std::filesystem::temp_directory_path() / "avernal-test.avprefab";
    const auto original = make_coin_prefab();
    ASSERT_TRUE(avernal::save_avprefab(path, original));
    const auto loaded = avernal::load_avprefab(path);
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(*loaded, original);
    std::filesystem::remove(path);
}

TEST(ComposeTransform, ScalesAndOffsetsPosition) {
    const avernal::Transform parent{
        .position = {1.0f, 2.0f, 3.0f},
        .scale = {2.0f, 3.0f, 4.0f},
    };
    const avernal::Transform local{.position = {0.5f, 0.25f, 0.125f}};
    const auto composed = avernal::compose_transform(parent, local);
    EXPECT_FLOAT_EQ(composed.position.x, 2.0f);
    EXPECT_FLOAT_EQ(composed.position.y, 2.75f);
    EXPECT_FLOAT_EQ(composed.position.z, 3.5f);
    EXPECT_FLOAT_EQ(composed.scale.y, 3.0f);
}
