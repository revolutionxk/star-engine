#pragma once

#include "star/resources/source/asset_source.hpp"

namespace star::resources {
    class PackAssetSource final : public AssetSource {
      public:
        explicit PackAssetSource(AssetPack pack);

        [[nodiscard]] std::optional<AssetId> resolve(const AssetId& id) override;

        [[nodiscard]] std::optional<RawMesh> load_mesh(const std::string& name) override;
        [[nodiscard]] std::optional<RawTexture> load_texture(const std::string& name, TextureUse use) override;
        [[nodiscard]] std::optional<nlohmann::json> load_document(AssetKind kind, const std::string& name) override;

      private:
        [[nodiscard]] std::optional<std::vector<u8>> read(AssetKind kind, const std::string& name) const;

        AssetPack m_pack;
    };
} // namespace star::resources
