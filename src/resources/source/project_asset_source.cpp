#include "star/resources/source/project_asset_source.hpp"

#include <algorithm>

#include "star/core/json_file.hpp"
#include "star/project/project.hpp"
#include "star/resources/asset_meta.hpp"
#include "star/resources/import/gltf_importer.hpp"
#include "star/resources/material_asset.hpp"

namespace star::resources {
    static std::string file_of(const std::string& name) {
        return name.substr(0, name.find('#'));
    }

    static bool is_part(const std::string& name) {
        return name.contains('#');
    }

    template<typename T>
    static Result<T, AssetError> part_of(const Result<RawModel, AssetError>& model, std::vector<T> RawModel::* parts,
                                         const std::string& name) {
        if (!model)
            return std::unexpected(model.error());
        const auto it = std::ranges::find((*model).*parts, name, &T::name);
        if (it == ((*model).*parts).end())
            return fail(AssetError::NotFound, name, "the model no longer has this part");
        return *it;
    }

    ProjectAssetSource::ProjectAssetSource(std::filesystem::path root)
        : m_root(std::move(root)), m_textures(TextureStore::of_project(m_root)),
          m_shaders(ShaderStore::of_project(m_root)) {
        if (!m_root.empty())
            index_metas();
    }

    void ProjectAssetSource::index_metas() {
        std::error_code ec;
        for (std::filesystem::recursive_directory_iterator it{m_root / project::layout::ASSETS, ec}, end;
             !ec && it != end; it.increment(ec)) {
            if (it->path().extension() != META_EXTENSION)
                continue;

            const auto file = std::filesystem::path{it->path()}.replace_extension();
            const auto meta = read_asset_meta(file);
            if (!meta || !std::filesystem::exists(file))
                continue;

            const std::string name = file.lexically_relative(m_root).generic_string();
            m_names[meta->uuid] = name;
            for (const auto& part : meta->parts)
                m_names[asset_part_uuid(meta->uuid, part)] = name + part;
        }
    }

    std::optional<AssetId> ProjectAssetSource::resolve(const AssetId& id) {
        if (const auto it = m_names.find(id.uuid); it != m_names.end())
            return AssetId{id.uuid, it->second};
        if (id.name.empty())
            return std::nullopt;

        const auto file = m_root / file_of(id.name);
        std::error_code ec;
        if (!std::filesystem::is_regular_file(file, ec))
            return std::nullopt;

        const UUID uuid = ensure_asset_uuid(file);
        m_names.try_emplace(uuid, file_of(id.name));
        return AssetId{is_part(id.name) ? asset_part_uuid(uuid, id.name) : uuid, id.name};
    }

    Result<RawMesh, AssetError> ProjectAssetSource::load_mesh(const std::string& name) {
        return part_of(model(file_of(name)), &RawModel::meshes, name);
    }

    Result<Rig, AssetError> ProjectAssetSource::load_rig(const std::string& name) {
        return part_of(model(file_of(name)), &RawModel::rigs, name);
    }

    Result<RawTexture, AssetError> ProjectAssetSource::load_texture(const std::string& name, const TextureUse use) {
        if (is_part(name))
            return part_of(model(file_of(name)), &RawModel::textures, name);

        const auto bytes = read_file(name);
        if (!bytes)
            return std::unexpected(bytes.error());

        auto texture = m_textures.load(*bytes, use);
        if (texture)
            texture->name = name;
        else
            texture.error().subject = name;
        return texture;
    }

    Result<RawShader, AssetError>
    ProjectAssetSource::load_shader(const std::string& name, const std::vector<graphics::ShaderLanguage>& languages) {
        return read_file(name).and_then([&](const std::vector<u8>& bytes) {
            return m_shaders.load(name, std::string{bytes.begin(), bytes.end()}, languages);
        });
    }

    bool ProjectAssetSource::has_shader_ready(const std::string& name,
                                              const std::vector<graphics::ShaderLanguage>& languages) {
        const auto bytes = read_file(name);
        return !bytes || m_shaders.has(name, std::string{bytes->begin(), bytes->end()}, languages);
    }

    Result<nlohmann::json, AssetError> ProjectAssetSource::load_document(const AssetKind kind,
                                                                         const std::string& name) {
        if (kind == AssetKind::Material && is_part(name)) {
            const auto& raw = model(file_of(name));
            return part_of(raw, &RawModel::materials, name).transform([&raw](const RawMaterial& material) {
                return material_to_json(material, *raw);
            });
        }

        return read_json(m_root / name).transform_error([&name](const Error<JsonError>& error) {
            const auto code = error == JsonError::Unreadable ? AssetError::NotFound : AssetError::Malformed;
            return Error<AssetError>{code, name, error.detail};
        });
    }

    Result<std::vector<u8>, AssetError> ProjectAssetSource::read_file(const std::string& name) {
        auto bytes = star::read_file(m_root / name);
        if (!bytes)
            return fail(AssetError::NotFound, name);
        return std::move(*bytes);
    }

    void ProjectAssetSource::release_cache() {
        m_models.clear();
    }

    const Result<RawModel, AssetError>& ProjectAssetSource::model(const std::string& file) {
        if (const auto it = m_models.find(file); it != m_models.end())
            return it->second;

        const auto& raw = m_models.emplace(file, parse_gltf(m_root / file, file, &m_textures)).first->second;
        if (raw)
            (void)ensure_asset_uuid(m_root / file, part_names(*raw));
        return raw;
    }
} // namespace star::resources
