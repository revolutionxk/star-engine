#include "star/resources/asset_meta.hpp"

#include "star/core/json_file.hpp"
#include "star/core/logger.hpp"

namespace star::resources {
    namespace detail {
        UUID uuid_in(const nlohmann::json& document) {
            const auto it = document.find("uuid");
            if (it == document.end() || !it->is_string())
                return {};
            return UUID::parse(it->get_ref<const std::string&>()).value_or(UUID{});
        }

        std::vector<std::string> parts_in(const nlohmann::json& document) {
            std::vector<std::string> parts;
            const auto it = document.find("parts");
            if (it == document.end() || !it->is_array())
                return parts;
            for (const auto& part : *it)
                if (part.is_string() && part.get_ref<const std::string&>().starts_with('#'))
                    parts.push_back(part);
            return parts;
        }
    } // namespace detail

    std::filesystem::path meta_path_for(const std::filesystem::path& asset_path) {
        std::filesystem::path meta = asset_path;
        meta += META_EXTENSION;
        return meta;
    }

    std::optional<AssetMeta> read_asset_meta(const std::filesystem::path& asset_path) {
        const std::filesystem::path path = meta_path_for(asset_path);

        const auto document = read_json(path);
        if (!document) {
            if (document.error() == JsonError::Malformed)
                STAR_LOG_WARN(LogCategory::Resources, "Ignored an asset meta. {}", describe(document.error()));
            return std::nullopt;
        }

        const UUID uuid = detail::uuid_in(*document);
        if (!uuid.is_valid()) {
            STAR_LOG_WARN(LogCategory::Resources, "Asset meta '{}' has no usable uuid", path.string());
            return std::nullopt;
        }
        return AssetMeta{uuid, detail::parts_in(*document)};
    }

    bool write_asset_meta(const std::filesystem::path& asset_path, const AssetMeta& meta) {
        const std::filesystem::path path = meta_path_for(asset_path);

        nlohmann::json document;
        document["uuid"] = meta.uuid.to_string();
        document["version"] = 1;
        if (!meta.parts.empty())
            document["parts"] = meta.parts;

        if (const auto error = write_file(path, document.dump(4))) {
            STAR_LOG_ERROR(LogCategory::Resources, "Cannot write '{}': {}", path.string(), error.message());
            return false;
        }
        return true;
    }

    UUID read_asset_uuid(const std::filesystem::path& asset_path) {
        const auto meta = read_asset_meta(asset_path);
        return meta ? meta->uuid : UUID{};
    }

    UUID ensure_asset_uuid(const std::filesystem::path& asset_path) {
        if (const UUID existing = read_asset_uuid(asset_path); existing.is_valid()) {
            return existing;
        }

        const UUID created = UUID::generate();
        write_asset_meta(asset_path, {created});
        return created;
    }

    UUID ensure_asset_uuid(const std::filesystem::path& asset_path, const std::vector<std::string>& parts) {
        auto meta = read_asset_meta(asset_path);
        if (meta && meta->parts == parts)
            return meta->uuid;

        const UUID uuid = meta ? meta->uuid : UUID::generate();
        write_asset_meta(asset_path, {uuid, parts});
        return uuid;
    }

    UUID asset_part_uuid(const UUID& asset, const std::string_view name) {
        return UUID::derive(asset, name.substr(name.find('#')));
    }
} // namespace star::resources
