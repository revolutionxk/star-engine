#include "ui_files.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>

#include "embedded_files.hpp"
#include "star/core/file.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::ui {
    struct UiFiles::OpenFile {
        std::string contents;
        std::size_t position{0};
    };

    UiFiles::OpenFile& UiFiles::open_file(const Rml::FileHandle handle) {
        return *reinterpret_cast<OpenFile*>(handle);
    }

    static void make_tintable(std::string& svg) {
        constexpr std::string_view placeholder = "currentColor";
        for (auto at = svg.find(placeholder); at != std::string::npos; at = svg.find(placeholder, at))
            svg.replace(at, placeholder.size(), "#ffffff");
    }

    bool UiFiles::LoadFile(const Rml::String& path, Rml::String& contents) {
        const auto take = [&](const auto& bytes) {
            contents.assign(bytes.begin(), bytes.end());
            if (path.ends_with(".svg"))
                make_tintable(contents);
            return true;
        };

        for (const auto& [prefix, folder] : m_mounts)
            if (path.starts_with(prefix))
                if (const auto bytes = read_file(folder / path.substr(prefix.size())))
                    return take(*bytes);
        if (const auto bytes = embedded_file(path); !bytes.empty())
            return take(bytes);
        if (const auto bytes = m_resources.read_file(path))
            return take(*bytes);
        constexpr std::string_view plain = ".rcss";
        return path.ends_with(plain) && LoadFile(path.substr(0, path.size() - plain.size()) + ".scss", contents);
    }

    Rml::FileHandle UiFiles::Open(const Rml::String& path) {
        auto file = std::make_unique<OpenFile>();
        if (!LoadFile(path, file->contents))
            return 0;
        return reinterpret_cast<Rml::FileHandle>(file.release());
    }

    void UiFiles::Close(const Rml::FileHandle file) {
        delete &open_file(file);
    }

    size_t UiFiles::Read(void* buffer, const size_t size, const Rml::FileHandle file) {
        auto& [contents, position] = open_file(file);
        const std::size_t count = std::min(size, contents.size() - position);
        std::memcpy(buffer, contents.data() + position, count);
        position += count;
        return count;
    }

    bool UiFiles::Seek(const Rml::FileHandle file, const long offset, const int origin) {
        auto& [contents, position] = open_file(file);
        const std::size_t base = origin == SEEK_CUR ? position : origin == SEEK_END ? contents.size() : 0;
        const auto target = static_cast<std::ptrdiff_t>(base) + offset;
        if (target < 0 || target > static_cast<std::ptrdiff_t>(contents.size()))
            return false;
        position = static_cast<std::size_t>(target);
        return true;
    }

    size_t UiFiles::Tell(const Rml::FileHandle file) {
        return open_file(file).position;
    }

    size_t UiFiles::Length(const Rml::FileHandle file) {
        return open_file(file).contents.size();
    }
} // namespace star::ui
