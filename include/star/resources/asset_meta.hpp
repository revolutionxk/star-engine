#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "star/core/uuid.hpp"

namespace star::resources {
    inline constexpr std::string_view META_EXTENSION = ".meta";

    struct AssetMeta {
        UUID uuid{};
        std::vector<std::string> parts;
    };

    [[nodiscard]] std::filesystem::path meta_path_for(const std::filesystem::path& asset_path);

    [[nodiscard]] std::optional<AssetMeta> read_asset_meta(const std::filesystem::path& asset_path);
    bool write_asset_meta(const std::filesystem::path& asset_path, const AssetMeta& meta);

    [[nodiscard]] UUID read_asset_uuid(const std::filesystem::path& asset_path);
    [[nodiscard]] UUID ensure_asset_uuid(const std::filesystem::path& asset_path);
    [[nodiscard]] UUID ensure_asset_uuid(const std::filesystem::path& asset_path,
                                         const std::vector<std::string>& parts);

    [[nodiscard]] UUID asset_part_uuid(const UUID& asset, std::string_view name);
} // namespace star::resources
