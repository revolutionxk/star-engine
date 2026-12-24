#pragma once

#include <expected>
#include <filesystem>
#include <span>
#include <string>

#include "star/core/types.hpp"

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::editor {
    enum class NewFile : u8 {
        Folder,
        Scene,
        Prefab,
        Material,
        Sound,
        AnimationGraph,
        SurfaceShader,
        EffectShader,
        GradeShader
    };

    struct NewFileOffer {
        NewFile kind;
        const char* label;
        const char* icon;
    };

    [[nodiscard]] std::span<const NewFileOffer> new_file_offers();

    using FileResult = std::expected<std::filesystem::path, std::string>;

    [[nodiscard]] FileResult create_file(NewFile kind, const std::filesystem::path& folder,
                                         resources::ResourceManager& resources);
    [[nodiscard]] FileResult rename_file(const std::filesystem::path& file, const std::string& name);
    [[nodiscard]] FileResult move_file(const std::filesystem::path& file, const std::filesystem::path& folder);
    [[nodiscard]] FileResult duplicate_file(const std::filesystem::path& file);
} // namespace star::editor
