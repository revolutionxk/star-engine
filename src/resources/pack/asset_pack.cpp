#include "star/resources/pack/asset_pack.hpp"

#include <fstream>
#include <mutex>

#include <zstd.h>

#include "byte_stream.hpp"
#include "pack_format.hpp"

namespace star::resources {
    struct AssetPack::File {
        std::mutex mutex;
        std::ifstream stream;
        u64 start{0};
        u64 size{0};

        [[nodiscard]] bool holds(const u64 offset, const u64 length) const {
            return offset <= size && length <= size - offset;
        }

        [[nodiscard]] Result<std::vector<u8>, PackError> read(const u64 offset, const u64 length) {
            if (!holds(offset, length))
                return fail(PackError::Corrupt);

            std::vector<u8> bytes(length);
            const std::lock_guard lock{mutex};
            stream.clear();
            stream.seekg(static_cast<std::streamoff>(start + offset));
            if (!stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(length)))
                return fail(PackError::Corrupt);
            return bytes;
        }

        [[nodiscard]] Result<std::vector<u8>, PackError> unpack(const u64 offset, const u64 stored_size,
                                                                const u64 size_unpacked) {
            const auto stored = read(offset, stored_size);
            if (!stored)
                return std::unexpected(stored.error());
            const u64 frame_size = ZSTD_getFrameContentSize(stored->data(), stored->size());
            if (frame_size >= ZSTD_CONTENTSIZE_ERROR || frame_size != size_unpacked)
                return fail(PackError::Corrupt);

            std::vector<u8> bytes(size_unpacked);
            if (ZSTD_decompress(bytes.data(), bytes.size(), stored->data(), stored->size()) != size_unpacked)
                return fail(PackError::Corrupt);
            return bytes;
        }
    };

    static bool read_entry(ByteReader& table, PackEntry& entry) {
        u64 high = 0;
        u64 low = 0;
        if (!table.read(entry.kind) || !table.read(high) || !table.read(low) || !table.read_string(entry.name) ||
            !table.read(entry.offset) || !table.read(entry.stored_size) || !table.read(entry.size))
            return false;
        entry.uuid = UUID{high, low};
        return entry.kind < AssetKind::Count;
    }

    AssetKind kind_of(const TextureUse use) {
        switch (use) {
            case TextureUse::Data:
            case TextureUse::Table:
                return AssetKind::DataTexture;
            case TextureUse::Normal:
                return AssetKind::NormalTexture;
            case TextureUse::Environment:
                return AssetKind::Environment;
            case TextureUse::Color:
            default:
                return AssetKind::ColorTexture;
        }
    }

    std::string_view describe(const PackError error) {
        switch (error) {
            case PackError::NotFound:
                return "the file does not exist or cannot be opened";
            case PackError::NotAPack:
                return "the file is not an asset pack";
            case PackError::UnsupportedVersion:
                return "the pack was made by another version of the engine";
            case PackError::Corrupt:
                return "the file is damaged";
            case PackError::WriteFailed:
                return "the file could not be written";
        }
        return "unknown error";
    }

    AssetPack::AssetPack() = default;
    AssetPack::~AssetPack() = default;
    AssetPack::AssetPack(AssetPack&&) noexcept = default;
    AssetPack& AssetPack::operator=(AssetPack&&) noexcept = default;

    Result<AssetPack, PackError> AssetPack::open(const FilePart& part) {
        const auto& path = part.path;
        AssetPack pack;
        pack.m_file = std::make_unique<File>();
        File& file = *pack.m_file;

        file.stream.open(path, std::ios::binary | std::ios::ate);
        if (!file.stream)
            return fail(PackError::NotFound, path.string());
        file.start = part.offset;
        file.size = part.size.value_or(static_cast<u64>(file.stream.tellg()));

        const auto magic = file.read(0, PACK_MAGIC.size());
        if (!magic || std::memcmp(magic->data(), PACK_MAGIC.data(), magic->size()) != 0)
            return fail(PackError::NotAPack, path.string());

        const auto header_bytes = file.read(0, sizeof(PackHeader));
        if (!header_bytes)
            return fail(header_bytes.error().code, path.string());
        PackHeader header;
        std::memcpy(&header, header_bytes->data(), sizeof(header));
        if (header.version != PACK_VERSION)
            return fail(PackError::UnsupportedVersion, path.string());

        const auto table_bytes = file.unpack(header.table_offset, header.table_stored_size, header.table_size);
        if (!table_bytes)
            return fail(table_bytes.error().code, path.string());

        ByteReader table{*table_bytes};
        while (!table.at_end()) {
            PackEntry entry;
            if (!read_entry(table, entry) || !file.holds(entry.offset, entry.stored_size))
                return fail(PackError::Corrupt, path.string());

            const std::size_t index = pack.m_entries.size();
            pack.m_by_name.emplace(std::pair{entry.kind, entry.name}, index);
            pack.m_uuids.emplace(entry.name, entry.uuid);
            if (entry.uuid.is_valid())
                pack.m_by_uuid.emplace(entry.uuid, index);
            pack.m_entries.push_back(std::move(entry));
        }
        return pack;
    }

    const PackEntry* AssetPack::find(const AssetKind kind, const std::string& name) const {
        const auto it = m_by_name.find({kind, name});
        return it != m_by_name.end() ? &m_entries[it->second] : nullptr;
    }

    std::optional<std::string> AssetPack::name_of(const UUID& uuid) const {
        const auto it = m_by_uuid.find(uuid);
        if (it == m_by_uuid.end())
            return std::nullopt;
        return m_entries[it->second].name;
    }

    std::optional<UUID> AssetPack::uuid_of(const std::string& name) const {
        const auto it = m_uuids.find(name);
        return it != m_uuids.end() ? std::optional{it->second} : std::nullopt;
    }

    Result<std::vector<u8>, PackError> AssetPack::read(const PackEntry& entry) const {
        auto bytes = m_file->unpack(entry.offset, entry.stored_size, entry.size);
        if (!bytes)
            bytes.error().subject = entry.name;
        return bytes;
    }
} // namespace star::resources
