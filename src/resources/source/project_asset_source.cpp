#include "star/resources/source/project_asset_source.hpp"

#include <algorithm>
#include <fstream>

#include "star/core/logger.hpp"
#include "star/project/project.hpp"
#include "star/resources/asset_meta.hpp"
#include "star/resources/import/gltf_importer.hpp"
#include "star/resources/material_asset.hpp"
#include "star/resources/texture/image.hpp"
#include "star/utils/file_utils.hpp"

namespace star::resources {
    namespace detail {
        std::string file_of(const std::string& name) {
            return name.substr(0, name.find('#'));
        }

        bool is_part(const std::string& name) {
            return name.contains('#');
        }

        template<typename T>
        const T* find_part(const std::vector<T>& parts, const std::string& name) {
            const auto it = std::ranges::find(parts, name, &T::name);
            return it != parts.end() ? &*it : nullptr;
        }
    } // namespace detail

    ProjectAssetSource::ProjectAssetSource(std::filesystem::path root) : m_root(std::move(root)) {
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

        const auto file = m_root / detail::file_of(id.name);
        std::error_code ec;
        if (!std::filesystem::is_regular_file(file, ec))
            return std::nullopt;

        const UUID uuid = ensure_asset_uuid(file);
        return AssetId{detail::is_part(id.name) ? asset_part_uuid(uuid, id.name) : uuid, id.name};
    }

    std::optional<RawMesh> ProjectAssetSource::load_mesh(const std::string& name) {
        const auto* mesh = detail::find_part(model(detail::file_of(name)).meshes, name);
        return mesh ? std::optional{*mesh} : std::nullopt;
    }

    std::optional<RawTexture> ProjectAssetSource::load_texture(const std::string& name, const TextureUse use) {
        if (detail::is_part(name)) {
            const auto* texture = detail::find_part(model(detail::file_of(name)).textures, name);
            return texture ? std::optional{*texture} : std::nullopt;
        }

        auto texture = decode_image(utils::read_binary_file(m_root / name), use);
        if (texture)
            texture->name = name;
        return texture;
    }

    std::optional<nlohmann::json> ProjectAssetSource::load_document(const AssetKind kind, const std::string& name) {
        if (kind == AssetKind::Material && detail::is_part(name)) {
            const RawModel& raw = model(detail::file_of(name));
            const auto* material = detail::find_part(raw.materials, name);
            return material ? std::optional{material_to_json(*material, raw)} : std::nullopt;
        }

        std::ifstream in{m_root / name};
        if (!in)
            return std::nullopt;
        auto document = nlohmann::json::parse(in, nullptr, false);
        if (document.is_discarded()) {
            STAR_LOG_ERROR(LogCategory::Resources, "Malformed asset '{}'", name);
            return std::nullopt;
        }
        return document;
    }

    void ProjectAssetSource::release_cache() {
        m_models.clear();
    }

    const RawModel& ProjectAssetSource::model(const std::string& file) {
        const auto [it, inserted] = m_models.try_emplace(file);
        if (inserted) {
            it->second = parse_gltf(m_root / file, file);
            if (it->second.ok)
                ensure_asset_uuid(m_root / file, part_names(it->second));
        }
        return it->second;
    }
} // namespace star::resources
