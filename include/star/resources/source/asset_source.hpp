#pragma once

#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include "star/resources/asset_error.hpp"
#include "star/resources/pack/asset_pack.hpp"
#include "star/resources/raw_assets.hpp"
#include "star/resources/source/asset_id.hpp"

namespace star::resources {
    class AssetSource {
      public:
        virtual ~AssetSource() = default;

        [[nodiscard]] virtual std::optional<AssetId> resolve(const AssetId& id) = 0;

        [[nodiscard]] virtual Result<RawMesh, AssetError> load_mesh(const std::string& name) = 0;
        [[nodiscard]] virtual Result<Rig, AssetError> load_rig(const std::string& name) = 0;
        [[nodiscard]] virtual Result<RawTexture, AssetError> load_texture(const std::string& name, TextureUse use) = 0;
        [[nodiscard]] virtual Result<RawShader, AssetError>
        load_shader(const std::string& name, const std::vector<graphics::ShaderLanguage>& languages) = 0;

        [[nodiscard]] virtual bool has_shader_ready(const std::string&, const std::vector<graphics::ShaderLanguage>&) {
            return true;
        }

        [[nodiscard]] virtual Result<nlohmann::json, AssetError> load_document(AssetKind kind,
                                                                               const std::string& name) = 0;

        [[nodiscard]] virtual Result<std::vector<u8>, AssetError> read_file(const std::string& name) = 0;

        virtual void follow_moved_file(const std::string& /*from*/, const std::string& /*to*/) {}

        virtual void release_cache() {}
    };
} // namespace star::resources
