#include "star/resources/pack/asset_pack_writer.hpp"

#include <memory>

#include <zstd.h>

#include "byte_stream.hpp"
#include "pack_format.hpp"

namespace star::resources {
    namespace detail {
        constexpr int COMPRESSION_LEVEL = 9;

        std::vector<u8> compress(const std::span<const u8> bytes) {
            const std::unique_ptr<ZSTD_CCtx, decltype(&ZSTD_freeCCtx)> context{ZSTD_createCCtx(), &ZSTD_freeCCtx};
            ZSTD_CCtx_setParameter(context.get(), ZSTD_c_compressionLevel, COMPRESSION_LEVEL);
            ZSTD_CCtx_setParameter(context.get(), ZSTD_c_checksumFlag, 1);

            std::vector<u8> packed(ZSTD_compressBound(bytes.size()));
            packed.resize(ZSTD_compress2(context.get(), packed.data(), packed.size(), bytes.data(), bytes.size()));
            return packed;
        }

        template<typename T>
        void write_raw(std::ofstream& file, const T* data, const std::size_t count) {
            file.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(count * sizeof(T)));
        }
    } // namespace detail

    AssetPackWriter::AssetPackWriter(std::filesystem::path path) : m_path(std::move(path)), m_partial_path(m_path) {
        m_partial_path += ".partial";
        m_file.open(m_partial_path, std::ios::binary | std::ios::trunc);

        constexpr detail::PackHeader placeholder{};
        detail::write_raw(m_file, &placeholder, 1);
        m_offset = sizeof(placeholder);
    }

    AssetPackWriter::~AssetPackWriter() {
        if (!m_file.is_open())
            return;
        m_file.close();
        std::error_code ec;
        std::filesystem::remove(m_partial_path, ec);
    }

    void AssetPackWriter::add(const AssetKind kind, const UUID& uuid, const std::string& name,
                              const std::span<const u8> bytes) {
        if (!m_names.emplace(kind, name).second)
            return;

        const auto packed = detail::compress(bytes);
        detail::write_raw(m_file, packed.data(), packed.size());
        m_entries.push_back({kind, uuid, name, m_offset, packed.size(), bytes.size()});
        m_offset += packed.size();
    }

    bool AssetPackWriter::contains(const AssetKind kind, const std::string& name) const {
        return m_names.contains({kind, name});
    }

    Result<void, PackError> AssetPackWriter::finish() {
        detail::ByteWriter table;
        for (const auto& entry : m_entries) {
            table.write(entry.kind);
            table.write(entry.uuid.high());
            table.write(entry.uuid.low());
            table.write_string(entry.name);
            table.write(entry.offset);
            table.write(entry.stored_size);
            table.write(entry.size);
        }

        const auto table_bytes = table.take();
        const auto packed = detail::compress(table_bytes);
        detail::write_raw(m_file, packed.data(), packed.size());

        const detail::PackHeader header{
            .table_offset = m_offset, .table_stored_size = packed.size(), .table_size = table_bytes.size()};
        m_file.seekp(0);
        detail::write_raw(m_file, &header, 1);
        m_file.flush();
        if (!m_file)
            return fail(PackError::WriteFailed, m_path.string());
        m_file.close();

        std::error_code ec;
        std::filesystem::rename(m_partial_path, m_path, ec);
        if (ec)
            return fail(PackError::WriteFailed, m_path.string(), ec.message());
        return {};
    }
} // namespace star::resources
