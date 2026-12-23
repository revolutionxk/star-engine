#include "star/resources/sound/sound_asset.hpp"

#include <algorithm>
#include <filesystem>

#include "star/core/reflection/json.hpp"
#include "star/core/text.hpp"
#include "star/project/project.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::resources {
    bool is_sound_file(const std::string_view name) {
        return std::ranges::contains(SOUND_FILES, lowercase(std::filesystem::path{name}.extension().string()));
    }

    bool is_sound(const std::string_view name) {
        return name.ends_with(project::layout::SOUND_EXTENSION) || is_sound_file(name);
    }

    std::optional<AssetId> find_sound(const std::string& name, const ResourceManager& resources) {
        const auto resolve = [&resources](const std::filesystem::path& file) {
            return resources.resolve({.name = file.generic_string()});
        };
        if (const auto found = resolve(name))
            return found;
        const auto place = std::filesystem::path{project::layout::SOUNDS} / name;
        for (const auto& start : {place, place / place.filename()}) {
            if (const auto found = resolve(start.string() + std::string{project::layout::SOUND_EXTENSION}))
                return found;
            for (const auto extension : SOUND_FILES)
                if (const auto found = resolve(start.string() + std::string{extension}))
                    return found;
        }
        return std::nullopt;
    }

    std::vector<AssetId> sound_clips(const nlohmann::json& document) {
        return document.value("clips", std::vector<AssetId>{});
    }

    nlohmann::json sound_to_json(const Sound& sound, const ResourceManager& resources) {
        auto document = reflection::write_json(sound);
        auto& clips = document["clips"] = nlohmann::json::array();
        for (const auto clip : sound.clips)
            clips.push_back(resources.id_of(clip));
        return document;
    }

    Sound sound_from_json(const nlohmann::json& document, ResourceManager& resources,
                          std::vector<std::string>& problems) {
        Sound sound;
        reflection::read_json(document, sound, [&](const std::string& problem) { problems.push_back(problem); });
        for (const auto& id : sound_clips(document)) {
            const auto clip = resources.load_sound_clip(id);
            if (!clip)
                problems.push_back(describe(clip.error()));
            sound.clips.push_back(clip.value_or(resources.missing<SoundClip>(id)));
        }
        return sound;
    }
} // namespace star::resources
