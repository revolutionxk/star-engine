#include "star/core/file.hpp"

#include <atomic>
#include <fstream>
#include <string>

namespace star {
    std::optional<std::vector<u8>> read_file(const std::filesystem::path& path) {
        return read_file(FilePart{path});
    }

    std::optional<std::vector<u8>> read_file(const FilePart& part) {
        std::error_code ec;
        const auto size = part.size ? *part.size : std::filesystem::file_size(part.path, ec);
        std::ifstream file{part.path, std::ios::binary};
        if (ec || !file.seekg(static_cast<std::streamoff>(part.offset)))
            return std::nullopt;

        std::vector<u8> bytes(size);
        if (!file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size)))
            return std::nullopt;
        return bytes;
    }

    std::error_code write_file(const std::filesystem::path& path, const std::string_view contents) {
        std::error_code ec;
        const auto target = std::filesystem::exists(path, ec) ? std::filesystem::canonical(path, ec) : path;
        if (ec)
            return ec;
        if (target.has_parent_path())
            std::filesystem::create_directories(target.parent_path(), ec);
        if (ec)
            return ec;

        static std::atomic<u32> s_written{0};
        auto partial = target;
        partial += "." + std::to_string(s_written++) + ".partial";
        std::ofstream file{partial, std::ios::binary | std::ios::trunc};
        file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
        file.close();

        if (!file)
            ec = std::make_error_code(std::errc::io_error);
        else
            std::filesystem::rename(partial, target, ec);
        if (ec) {
            std::error_code ignored;
            std::filesystem::remove(partial, ignored);
        }
        return ec;
    }
} // namespace star
