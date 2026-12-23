#pragma once

#include "star/resources/source/asset_source.hpp"

namespace star::resources {
    class PackAssetSource final : public AssetSource {
      public:
        explicit PackAssetSource(AssetPack pack);

        [[nodiscard]] std::optional<AssetId> resolve(const AssetId& id) override;

        [[nodiscard]] Result<RawMesh, AssetError> load_mesh(const std::string& name) override;
        [[nodiscard]] Result<Rig, AssetError> load_rig(const std::string& name) override;
        [[nodiscard]] Result<RawTexture, AssetError> load_texture(const std::string& name, TextureUse use) override;
        [[nodiscard]] Result<RawShader, AssetError>
        load_shader(const std::string& name, const std::vector<graphics::ShaderLanguage>& languages) override;
        [[nodiscard]] Result<nlohmann::json, AssetError> load_document(AssetKind kind,
                                                                       const std::string& name) override;
        [[nodiscard]] Result<std::vector<u8>, AssetError> read_file(const std::string& name) override;

      private:
        [[nodiscard]] Result<std::vector<u8>, AssetError> read(AssetKind kind, const std::string& name) const;

        AssetPack m_pack;
    };
} // namespace star::resources
