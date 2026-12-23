#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>

#include "star/resources/shader/shader_store.hpp"
#include "star/resources/source/asset_source.hpp"
#include "star/resources/texture/texture_store.hpp"

namespace star::resources {
    class ProjectAssetSource final : public AssetSource {
      public:
        explicit ProjectAssetSource(std::filesystem::path root);

        [[nodiscard]] std::optional<AssetId> resolve(const AssetId& id) override;

        [[nodiscard]] Result<RawMesh, AssetError> load_mesh(const std::string& name) override;
        [[nodiscard]] Result<Rig, AssetError> load_rig(const std::string& name) override;
        [[nodiscard]] Result<RawTexture, AssetError> load_texture(const std::string& name, TextureUse use) override;
        [[nodiscard]] Result<RawShader, AssetError>
        load_shader(const std::string& name, const std::vector<graphics::ShaderLanguage>& languages) override;
        [[nodiscard]] bool has_shader_ready(const std::string& name,
                                            const std::vector<graphics::ShaderLanguage>& languages) override;
        [[nodiscard]] Result<nlohmann::json, AssetError> load_document(AssetKind kind,
                                                                       const std::string& name) override;
        [[nodiscard]] Result<std::vector<u8>, AssetError> read_file(const std::string& name) override;

        void release_cache() override;

      private:
        void index_metas();
        [[nodiscard]] const Result<RawModel, AssetError>& model(const std::string& file);

        std::filesystem::path m_root;
        TextureStore m_textures;
        ShaderStore m_shaders;
        std::unordered_map<UUID, std::string> m_names;
        std::unordered_map<std::string, Result<RawModel, AssetError>> m_models;
    };
} // namespace star::resources
