#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "star/core/file.hpp"
#include "star/core/result.hpp"
#include "star/core/types.hpp"
#include "star/core/uuid.hpp"
#include "star/resources/texture/texture.hpp"

namespace star::resources {
    enum class AssetKind : u8 {
        Project,
        Scene,
        Material,
        Mesh,
        ColorTexture,
        DataTexture,
        Environment,
        File,
        Shader,
        NormalTexture,
        Prefab,
        Rig,
        AnimationGraph,
        Sound,
        Count
    };

    [[nodiscard]] AssetKind kind_of(TextureUse use);

    enum class PackError : u8 {
        NotFound,
        NotAPack,
        UnsupportedVersion,
        Corrupt,
        WriteFailed
    };

    [[nodiscard]] std::string_view describe(PackError error);

    struct PackEntry {
        AssetKind kind{AssetKind::Scene};
        UUID uuid{};
        std::string name;
        u64 offset{0};
        u64 stored_size{0};
        u64 size{0};
    };

    class AssetPack {
      public:
        [[nodiscard]] static Result<AssetPack, PackError> open(const FilePart& file);

        AssetPack(AssetPack&&) noexcept;
        AssetPack& operator=(AssetPack&&) noexcept;
        ~AssetPack();

        [[nodiscard]] const std::vector<PackEntry>& entries() const noexcept {
            return m_entries;
        }

        [[nodiscard]] const PackEntry* find(AssetKind kind, const std::string& name) const;
        [[nodiscard]] std::optional<std::string> name_of(const UUID& uuid) const;
        [[nodiscard]] std::optional<UUID> uuid_of(const std::string& name) const;
        [[nodiscard]] Result<std::vector<u8>, PackError> read(const PackEntry& entry) const;

      private:
        struct File;

        AssetPack();

        std::unique_ptr<File> m_file;
        std::vector<PackEntry> m_entries;
        std::map<std::pair<AssetKind, std::string>, std::size_t> m_by_name;
        std::unordered_map<UUID, std::size_t> m_by_uuid;
        std::unordered_map<std::string, UUID> m_uuids;
    };
} // namespace star::resources
