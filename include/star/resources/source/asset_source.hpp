#pragma once

#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include "star/core/uuid.hpp"
#include "star/resources/pack/asset_pack.hpp"
#include "star/resources/raw_assets.hpp"

namespace star::resources {
    struct AssetId {
        UUID uuid{};
        std::string name{};
    };

    class AssetSource {
      public:
        virtual ~AssetSource() = default;

        [[nodiscard]] virtual std::optional<AssetId> resolve(const AssetId& id) = 0;

        [[nodiscard]] virtual std::optional<RawMesh> load_mesh(const std::string& name) = 0;
        [[nodiscard]] virtual std::optional<RawTexture> load_texture(const std::string& name, TextureUse use) = 0;
        [[nodiscard]] virtual std::optional<nlohmann::json> load_document(AssetKind kind, const std::string& name) = 0;

        virtual void release_cache() {}
    };
} // namespace star::resources
