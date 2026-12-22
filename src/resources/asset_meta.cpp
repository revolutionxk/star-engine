#include "star/resources/asset_meta.hpp"

#include <fstream>

#include <nlohmann/json.hpp>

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

        std::ifstream in(path);
        if (!in) {
            return std::nullopt;
        }

        const auto document = nlohmann::json::parse(in, nullptr, false);
        if (!document.is_object()) {
            STAR_LOG_WARN(LogCategory::Resources, "Malformed asset meta '{}'", path.string());
            return std::nullopt;
        }

        const UUID uuid = detail::uuid_in(document);
        if (!uuid.is_valid()) {
            STAR_LOG_WARN(LogCategory::Resources, "Asset meta '{}' has no usable uuid", path.string());
            return std::nullopt;
        }
        return AssetMeta{uuid, detail::parts_in(document)};
    }

    bool write_asset_meta(const std::filesystem::path& asset_path, const AssetMeta& meta) {
        const std::filesystem::path path = meta_path_for(asset_path);

        std::ofstream out(path);
        if (!out) {
            STAR_LOG_ERROR(LogCategory::Resources, "Failed to write asset meta: {}", path.string());
            return false;
        }

        nlohmann::json document;
        document["uuid"] = meta.uuid.to_string();
        document["version"] = 1;
        if (!meta.parts.empty())
            document["parts"] = meta.parts;
        out << document.dump(4);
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
