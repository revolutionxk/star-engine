#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "commands/entity_commands.hpp"

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::editor {
    struct PresetSource {
        const ecs::World& world;
        const resources::ResourceManager& resources;
    };

    struct Preset {
        std::string name;
        std::string icon;
        std::function<std::vector<SavedComponent>(const PresetSource&)> components;
        bool is_placed{true};
    };

    struct PresetGroup {
        std::string name;
        std::string icon;
        std::vector<Preset> presets;
    };

    struct SkyPreset {
        std::string name;
        std::string icon;
        f32 height{0.0f};
        f32 heading{0.0f};
        f32 haze{2.0f};
        f32 intensity{1.0f};
    };

    [[nodiscard]] const Preset& empty_preset();
    [[nodiscard]] const std::vector<PresetGroup>& preset_groups();
    [[nodiscard]] const std::vector<SkyPreset>& sky_presets();
    [[nodiscard]] std::unique_ptr<ICommand> apply_sky(ecs::World& world, const ecs::Entity& root,
                                                      const SkyPreset& preset);
} // namespace star::editor
