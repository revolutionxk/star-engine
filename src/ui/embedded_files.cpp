#include "embedded_files.hpp"

#include <algorithm>

namespace star::ui {
    struct EmbeddedFile {
        std::string_view name;
        std::span<const u8> bytes;
    };

#include <engine_ui_files.inl>

    std::span<const u8> embedded_file(const std::string_view name) {
        const auto file = std::ranges::find(FILES, name, &EmbeddedFile::name);
        return file != std::end(FILES) ? file->bytes : std::span<const u8>{};
    }
} // namespace star::ui
