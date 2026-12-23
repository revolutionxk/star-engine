#pragma once

#include <filesystem>
#include <optional>
#include <vector>

#include "star/core/types.hpp"

namespace star::pictures {
    struct Picture {
        u32 width{0};
        u32 height{0};
        std::vector<u8> pixels;

        [[nodiscard]] static std::optional<Picture> open(const std::filesystem::path& file);
        [[nodiscard]] bool save(const std::filesystem::path& file) const;
    };

    struct Comparison {
        f32 average{0.0f};
        f32 changed{0.0f};
        Picture difference;

        [[nodiscard]] bool is_close() const noexcept;
    };

    [[nodiscard]] std::optional<Comparison> compare(const Picture& drawn, const Picture& reference);
} // namespace star::pictures
