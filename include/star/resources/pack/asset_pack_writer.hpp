#pragma once

#include <filesystem>
#include <fstream>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "star/resources/pack/asset_pack.hpp"

namespace star::resources {
    class AssetPackWriter {
      public:
        explicit AssetPackWriter(std::filesystem::path path);
        ~AssetPackWriter();

        AssetPackWriter(const AssetPackWriter&) = delete;
        AssetPackWriter& operator=(const AssetPackWriter&) = delete;

        void add(AssetKind kind, const UUID& uuid, const std::string& name, std::span<const u8> bytes);
        [[nodiscard]] bool contains(AssetKind kind, const std::string& name) const;
        [[nodiscard]] Result<void, PackError> finish();

      private:
        std::filesystem::path m_path;
        std::filesystem::path m_partial_path;
        std::ofstream m_file;
        u64 m_offset{0};
        std::vector<PackEntry> m_entries;
        std::set<std::pair<AssetKind, std::string>> m_names;
    };
} // namespace star::resources
