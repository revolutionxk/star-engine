#include "star/resources/source/pack_asset_source.hpp"

#include "star/resources/pack/asset_codec.hpp"

namespace star::resources {
    template<typename T>
    static Result<T, AssetError> decoded(std::optional<T> asset, const std::string& name) {
        if (!asset)
            return fail(AssetError::Malformed, name);
        return std::move(*asset);
    }

    PackAssetSource::PackAssetSource(AssetPack pack) : m_pack(std::move(pack)) {}

    std::optional<AssetId> PackAssetSource::resolve(const AssetId& id) {
        if (auto name = m_pack.name_of(id.uuid))
            return AssetId{id.uuid, std::move(*name)};
        if (const auto uuid = m_pack.uuid_of(id.name))
            return AssetId{*uuid, id.name};
        return std::nullopt;
    }

    Result<RawMesh, AssetError> PackAssetSource::load_mesh(const std::string& name) {
        return read(AssetKind::Mesh, name).and_then([&name](const std::vector<u8>& bytes) {
            return decoded(decode_mesh(bytes), name);
        });
    }

    Result<Rig, AssetError> PackAssetSource::load_rig(const std::string& name) {
        auto rig = read(AssetKind::Rig, name).and_then([&name](const std::vector<u8>& bytes) {
            return decoded(decode_rig(bytes), name);
        });
        if (rig)
            rig->name = name;
        return rig;
    }

    Result<RawTexture, AssetError> PackAssetSource::load_texture(const std::string& name, const TextureUse use) {
        auto texture = read(kind_of(use), name).and_then([&name](const std::vector<u8>& bytes) {
            return decoded(decode_texture(bytes), name);
        });
        if (texture) {
            texture->name = name;
            texture->use = use;
        }
        return texture;
    }

    Result<RawShader, AssetError> PackAssetSource::load_shader(const std::string& name,
                                                               const std::vector<graphics::ShaderLanguage>&) {
        auto shader = read(AssetKind::Shader, name).and_then([&name](const std::vector<u8>& bytes) {
            return decoded(decode_shader(bytes), name);
        });
        if (shader)
            shader->name = name;
        return shader;
    }

    Result<nlohmann::json, AssetError> PackAssetSource::load_document(const AssetKind kind, const std::string& name) {
        return read(kind, name).and_then([&name](const std::vector<u8>& bytes) {
            return decoded(decode_document(bytes), name);
        });
    }

    Result<std::vector<u8>, AssetError> PackAssetSource::read_file(const std::string& name) {
        return read(AssetKind::File, name);
    }

    Result<std::vector<u8>, AssetError> PackAssetSource::read(const AssetKind kind, const std::string& name) const {
        const auto* entry = m_pack.find(kind, name);
        if (!entry)
            return fail(AssetError::NotFound, name);

        return m_pack.read(*entry).transform_error([&name](const Error<PackError>& error) {
            return Error<AssetError>{AssetError::Malformed, name, std::string{describe(error.code)}};
        });
    }
} // namespace star::resources
