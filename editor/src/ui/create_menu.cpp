#include "create_menu.hpp"

#include "../core/presets.hpp"
#include "../editor_window.hpp"

namespace star::editor {
    using platform::MenuItem;

    std::vector<MenuItem> create_menu(EditorWindow& editor, const ecs::Entity& parent) {
        const auto item = [&editor, parent](const Preset& preset) {
            return MenuItem{.label = preset.name,
                            .action = [&editor, parent, &preset] { editor.create(preset, parent); },
                            .icon = preset.icon};
        };

        std::vector<MenuItem> items{item(empty_preset()), {}};
        items.front().label = "Empty entity";
        for (const auto& [name, icon, presets] : preset_groups()) {
            MenuItem group{.label = name, .icon = icon};
            for (const auto& preset : presets)
                group.items.push_back(item(preset));
            items.push_back(std::move(group));
        }

        MenuItem skies{.label = "Sky", .icon = "globe"};
        for (const auto& preset : sky_presets())
            skies.items.push_back({.label = preset.name,
                                   .action = [&editor, &preset] { editor.change_sky(preset); },
                                   .icon = preset.icon});
        items.push_back(std::move(skies));
        items.emplace_back();
        items.push_back({.label = "Import a model...",
                         .action = [&editor] { editor.open_file_dialog(FileRequest::Model); },
                         .icon = "download"});
        return items;
    }
} // namespace star::editor
