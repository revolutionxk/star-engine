#include "zip_writer.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <limits>
#include <span>

namespace star::publish {
    constexpr u32 FILE_HEADER = 0x04034b50;
    constexpr u32 LIST_HEADER = 0x02014b50;
    constexpr u32 END_HEADER = 0x06054b50;
    constexpr u16 VERSION = 20;
    constexpr u16 UTF8_NAMES = 1 << 11;
    constexpr u16 FIRST_DAY = 0x21;
    constexpr u32 FILE_HEADER_SIZE = 30;
    constexpr u64 LARGEST = std::numeric_limits<u32>::max();

    constexpr std::array<u32, 256> CHECKSUMS = [] {
        std::array<u32, 256> table{};
        for (u32 i = 0; i < table.size(); ++i) {
            u32 value = i;
            for (u32 bit = 0; bit < 8; ++bit)
                value = (value & 1) != 0 ? 0xEDB88320u ^ (value >> 1) : value >> 1;
            table[i] = value;
        }
        return table;
    }();

    static u32 add_to_checksum(u32 checksum, const std::span<const char> bytes) {
        for (const char byte : bytes)
            checksum = CHECKSUMS[(checksum ^ static_cast<u8>(byte)) & 0xFF] ^ (checksum >> 8);
        return checksum;
    }

    template<std::unsigned_integral... Numbers>
    static void write(std::ofstream& stream, const Numbers... numbers) {
        const auto write_one = [&stream](const auto number) {
            for (std::size_t i = 0; i < sizeof(number); ++i)
                stream.put(static_cast<char>((number >> (i * 8)) & 0xFF));
        };
        (write_one(numbers), ...);
    }

    ZipWriter::ZipWriter(const std::filesystem::path& file) : m_stream(file, std::ios::binary | std::ios::trunc) {}

    void ZipWriter::write_header(const Entry& entry, const u16 padding) {
        write(m_stream, FILE_HEADER, VERSION, UTF8_NAMES, u16{0}, u16{0}, FIRST_DAY, entry.checksum, entry.size,
              entry.size, static_cast<u16>(entry.name.size()), padding);
        m_stream << entry.name << std::string(padding, '\0');
    }

    bool ZipWriter::add(const std::string& name, const std::filesystem::path& file, const u32 alignment) {
        std::ifstream source{file, std::ios::binary};
        const auto place = static_cast<u64>(m_stream.tellp());
        std::error_code ec;
        const auto size = std::filesystem::file_size(file, ec);
        if (!source || ec || place + size + alignment + name.size() + FILE_HEADER_SIZE > LARGEST)
            return false;

        Entry entry{.name = name, .size = static_cast<u32>(size), .place = static_cast<u32>(place)};
        const u64 content = place + FILE_HEADER_SIZE + name.size();
        const auto padding = static_cast<u16>((alignment - content % alignment) % alignment);
        write_header(entry, padding);

        std::vector<char> part(1 << 20);
        u32 checksum = 0xFFFFFFFFu;
        for (u64 left = size; left > 0;) {
            const auto count = static_cast<std::size_t>(std::min<u64>(left, part.size()));
            if (!source.read(part.data(), static_cast<std::streamsize>(count)))
                return false;
            checksum = add_to_checksum(checksum, {part.data(), count});
            m_stream.write(part.data(), static_cast<std::streamsize>(count));
            left -= count;
        }
        entry.checksum = ~checksum;

        const auto end = m_stream.tellp();
        m_stream.seekp(static_cast<std::streamoff>(place));
        write_header(entry, padding);
        m_stream.seekp(end);
        m_entries.push_back(std::move(entry));
        return m_stream.good();
    }

    bool ZipWriter::finish() {
        const auto start = static_cast<u64>(m_stream.tellp());
        for (const auto& entry : m_entries) {
            write(m_stream, LIST_HEADER, VERSION, VERSION, UTF8_NAMES, u16{0}, u16{0}, FIRST_DAY, entry.checksum,
                  entry.size, entry.size, static_cast<u16>(entry.name.size()), u16{0}, u16{0}, u16{0}, u16{0}, u32{0},
                  entry.place);
            m_stream << entry.name;
        }
        const auto end = static_cast<u64>(m_stream.tellp());
        const auto count = static_cast<u16>(m_entries.size());
        write(m_stream, END_HEADER, u16{0}, u16{0}, count, count, static_cast<u32>(end - start),
              static_cast<u32>(start), u16{0});
        m_stream.close();
        return end <= LARGEST && m_entries.size() <= std::numeric_limits<u16>::max() && !m_stream.fail();
    }
} // namespace star::publish
