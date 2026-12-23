#pragma once

#include <deque>
#include <functional>
#include <set>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "star/resources/source/asset_source.hpp"

namespace star::resources {
    struct AssetReference {
        AssetKind kind{AssetKind::File};
        AssetId asset;
        TextureUse use{TextureUse::Color};

        [[nodiscard]] std::pair<AssetKind, std::string> key() const {
            return {kind, asset.name};
        }
    };

    using RawAsset = std::variant<RawMesh, Rig, RawTexture, RawShader, std::vector<u8>>;

    [[nodiscard]] bool is_raw(AssetKind kind) noexcept;
    [[nodiscard]] Result<RawAsset, AssetError> read_raw(AssetSource& source, const graphics::Device& device,
                                                        const AssetReference& reference);

    class AssetReferences {
      public:
        using Found = std::function<void(const AssetReference& reference)>;
        using Missing = std::function<void(const std::string& name)>;

        AssetReferences(AssetSource& source, Found found, Missing missing);

        void follow(const nlohmann::json& node);
        void follow_prefab(const AssetId& prefab);
        void follow_sound(const AssetId& sound);

      private:
        void look_in(const nlohmann::json& node);
        void add(AssetKind kind, const AssetId& id, TextureUse use = TextureUse::Color);
        void add_texture(const AssetId& id, TextureUse use);
        void add_sound(const AssetId& id);
        void add_shader(const AssetId& id, const nlohmann::json& inputs);
        void open_documents();
        void look_in_document(AssetKind kind, const nlohmann::json& document);

        AssetSource& m_source;
        Found m_found;
        Missing m_missing;
        std::set<std::pair<AssetKind, std::string>> m_seen;
        std::deque<AssetReference> m_documents;
    };
} // namespace star::resources
