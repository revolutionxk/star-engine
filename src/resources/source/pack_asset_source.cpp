#include "star/resources/source/pack_asset_source.hpp"

#include "star/core/logger.hpp"
#include "star/resources/pack/asset_codec.hpp"

namespace star::resources {
    PackAssetSource::PackAssetSource(AssetPack pack) : m_pack(std::move(pack)) {}

    std::optional<AssetId> PackAssetSource::resolve(const AssetId& id) {
        if (auto name = m_pack.name_of(id.uuid))
            return AssetId{id.uuid, std::move(*name)};
        if (const auto uuid = m_pack.uuid_of(id.name))
            return AssetId{*uuid, id.name};
        return std::nullopt;
    }

    std::optional<RawMesh> PackAssetSource::load_mesh(const std::string& name) {
        const auto bytes = read(AssetKind::Mesh, name);
        return bytes ? decode_mesh(*bytes) : std::nullopt;
    }

    std::optional<RawTexture> PackAssetSource::load_texture(const std::string& name, const TextureUse use) {
        const auto bytes = read(kind_of(use), name);
        auto texture = bytes ? decode_texture(*bytes) : std::nullopt;
        if (texture) {
            texture->name = name;
            texture->use = use;
        }
        return texture;
    }

    std::optional<nlohmann::json> PackAssetSource::load_document(const AssetKind kind, const std::string& name) {
        const auto bytes = read(kind, name);
        return bytes ? decode_document(*bytes) : std::nullopt;
    }

    std::optional<std::vector<u8>> PackAssetSource::read(const AssetKind kind, const std::string& name) const {
        const auto* entry = m_pack.find(kind, name);
        if (!entry)
            return std::nullopt;

        auto bytes = m_pack.read(*entry);
        if (!bytes) {
            STAR_LOG_ERROR(LogCategory::Resources, "Cannot read '{}' from the asset pack: {}", name,
                           describe(bytes.error()));
            return std::nullopt;
        }
        return std::move(*bytes);
    }
} // namespace star::resources
