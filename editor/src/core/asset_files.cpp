#include "asset_files.hpp"

#include <array>
#include <string_view>

#include <nlohmann/json.hpp>

#include "../scenes/sample_scene.hpp"
#include "star/core/file.hpp"
#include "star/project/project.hpp"
#include "star/publish/game_exporter.hpp"
#include "star/resources/animation/animation_graph.hpp"
#include "star/resources/asset_meta.hpp"
#include "star/resources/material/material.hpp"
#include "star/resources/material_asset.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/sound/sound_asset.hpp"
#include "star/scene/prefab.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/scene_serializer.hpp"

namespace star::editor {
    constexpr std::array OFFERS{
        NewFileOffer{NewFile::Folder, "New folder", "folder"},
        NewFileOffer{NewFile::Scene, "New scene", "clapperboard"},
        NewFileOffer{NewFile::Prefab, "New prefab", "package"},
        NewFileOffer{NewFile::Material, "New material", "palette"},
        NewFileOffer{NewFile::Sound, "New sound", "audio-waveform"},
        NewFileOffer{NewFile::AnimationGraph, "New animation graph", "workflow"},
        NewFileOffer{NewFile::SurfaceShader, "New surface shader", "sparkles"},
        NewFileOffer{NewFile::EffectShader, "New screen effect", "sparkles"},
        NewFileOffer{NewFile::GradeShader, "New color grade", "sparkles"},
    };

    constexpr std::string_view SURFACE_SHADER = R"(uniform vec4 u_tint; // color 1.0, 0.6, 0.2, 1

void surface(inout Material material, Pixel pixel)
{
    material.baseColor *= u_tint.rgb;
}
)";

    constexpr std::string_view EFFECT_SHADER = R"(uniform vec4 u_tint; // color 1.0, 0.9, 0.8, 1

void effect(inout vec3 color, vec2 uv)
{
    color *= u_tint.rgb;
}
)";

    constexpr std::string_view GRADE_SHADER = R"(uniform vec4 u_tint; // color 1.0, 0.96, 0.9, 1

void grade(inout vec3 color, vec2 uv)
{
    color *= u_tint.rgb;
}
)";

    std::span<const NewFileOffer> new_file_offers() {
        return OFFERS;
    }

    static FileResult written(const std::filesystem::path& file, const std::string_view text) {
        if (const auto error = write_file(file, text))
            return std::unexpected(error.message());
        return file;
    }

    static std::filesystem::path free_folder(const std::filesystem::path& parent, const std::string& name) {
        auto folder = parent / name;
        std::error_code ec;
        for (u32 number = 2; std::filesystem::exists(folder, ec); ++number)
            folder = parent / (name + " " + std::to_string(number));
        return folder;
    }

    FileResult create_file(const NewFile kind, const std::filesystem::path& folder,
                           resources::ResourceManager& resources) {
        namespace layout = project::layout;
        const auto place = [&folder](const char* name, const std::string_view extension) {
            return project::free_path(folder, name, extension);
        };
        switch (kind) {
            case NewFile::Folder: {
                const auto created = free_folder(folder, "New folder");
                std::error_code ec;
                std::filesystem::create_directories(created, ec);
                return ec ? FileResult{std::unexpected(ec.message())} : created;
            }
            case NewFile::Scene: {
                const auto file = place("New scene", layout::SCENE_EXTENSION);
                scene::Scene scene{file.stem().string()};
                build_empty_scene(scene);
                if (const auto saved = scene::save_scene(scene, file, resources); !saved)
                    return std::unexpected(describe(saved.error()));
                return file;
            }
            case NewFile::Prefab: {
                const auto file = place("New prefab", layout::PREFAB_EXTENSION);
                scene::Scene scene{"Prefab"};
                const auto entity = scene.create_entity(file.stem().string());
                scene::name_parts(entity);
                return written(file, scene::write_new_prefab(scene, entity, resources).dump(2));
            }
            case NewFile::Material:
                return written(place("New material", layout::MATERIAL_EXTENSION),
                               resources::material_to_json(resources::Material{}, resources).dump(4));
            case NewFile::Sound:
                return written(place("New sound", layout::SOUND_EXTENSION),
                               resources::sound_to_json(resources::Sound{}, resources).dump(4));
            case NewFile::AnimationGraph:
                return written(place("New animation", layout::GRAPH_EXTENSION),
                               resources::graph_to_json(resources::AnimationGraph{}).dump(4));
            case NewFile::SurfaceShader:
                return written(place("New surface", layout::SHADER_EXTENSION), SURFACE_SHADER);
            case NewFile::EffectShader:
                return written(place("New effect", layout::SHADER_EXTENSION), EFFECT_SHADER);
            case NewFile::GradeShader:
                return written(place("New grade", layout::SHADER_EXTENSION), GRADE_SHADER);
        }
        return std::unexpected("This kind of file is unknown");
    }

    static FileResult put_at(const std::filesystem::path& file, const std::filesystem::path& target) {
        std::error_code ec;
        if (target == file)
            return file;
        if (std::filesystem::exists(target, ec) && !std::filesystem::equivalent(file, target, ec))
            return std::unexpected("There is already a '" + target.filename().string() + "' there");
        const auto meta = resources::meta_path_for(file);
        const bool has_meta = std::filesystem::exists(meta, ec);
        std::filesystem::rename(file, target, ec);
        if (!ec && has_meta)
            std::filesystem::rename(meta, resources::meta_path_for(target), ec);
        if (ec)
            return std::unexpected(ec.message());
        return target;
    }

    FileResult rename_file(const std::filesystem::path& file, const std::string& name) {
        std::error_code ec;
        const auto clean = publish::file_name_for(name);
        const auto extension = std::filesystem::is_directory(file, ec) ? std::string{} : file.extension().string();
        return put_at(file, file.parent_path() / (clean + extension));
    }

    FileResult move_file(const std::filesystem::path& file, const std::filesystem::path& folder) {
        const auto inside = folder.lexically_relative(file);
        if (!inside.empty() && *inside.begin() != "..")
            return std::unexpected("A folder can't go inside itself");
        return put_at(file, folder / file.filename());
    }

    FileResult duplicate_file(const std::filesystem::path& file) {
        std::error_code ec;
        if (std::filesystem::is_directory(file, ec))
            return std::unexpected("Only files can be duplicated");
        const auto copy = project::free_path(file.parent_path(), file.stem().string(), file.extension().string());
        std::filesystem::copy_file(file, copy, ec);
        if (ec)
            return std::unexpected(ec.message());
        return copy;
    }
} // namespace star::editor
