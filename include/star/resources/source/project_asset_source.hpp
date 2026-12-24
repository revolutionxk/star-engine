#pragma once

#include <filesystem>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

#include "star/resources/shader/shader_store.hpp"
#include "star/resources/source/asset_source.hpp"
#include "star/resources/texture/texture_store.hpp"

namespace star::resources {
    class ProjectAssetSource final : public AssetSource {
      public:
        explicit ProjectAssetSource(std::filesystem::path root,
                                    graphics::BlockFamily family = graphics::BlockFamily::Desktop);

        void read_first_from(std::filesystem::path folder) {
            m_first = std::move(folder);
        }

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

        void follow_moved_file(const std::string& from, const std::string& to) override;
        void release_cache() override;

      private:
        using Model = std::shared_ptr<const Result<RawModel, AssetError>>;

        void index_metas();
        [[nodiscard]] Model model(const std::string& file);

        [[nodiscard]] std::filesystem::path place_of(const std::string& name) const;

        std::filesystem::path m_root;
        std::filesystem::path m_first;
        TextureStore m_textures;
        ShaderStore m_shaders;
        std::mutex m_names_mutex;
        std::unordered_map<UUID, std::string> m_names;
        std::mutex m_models_mutex;
        std::unordered_map<std::string, std::shared_future<Model>> m_models;
    };
} // namespace star::resources
