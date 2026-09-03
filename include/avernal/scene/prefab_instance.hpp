#pragma once

#include <cstdint>

namespace avernal {

struct PrefabInstance {
    std::uint64_t prefab_asset_id{};

    [[nodiscard]] constexpr bool operator==(const PrefabInstance&) const = default;
};

}  // namespace avernal
