#include "rendering_panel.hpp"

#include "../editor_window.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/scene.hpp"

namespace star::editor {
    RenderingPanel::RenderingPanel(EditorWindow& editor, PropertyInstancer& instancer, Popups& popups,
                                   ColorPicker& colors)
        : Panel("Rendering", "palette", Region::Right), m_editor(editor), m_sheet(instancer, popups, colors) {
        auto& types = reflection::TypeRegistry::instance();
        types.register_type<rendering::PostProcessSettings>();
        types.register_type<rendering::ShadowSettings>();
        const Edit edit{.begin = [] {}, .commit = [this] { m_editor.mark_changed(); }};
        m_sheet.add_section("Post processing", "image", "g")
            .add_fields(
                *types.find<rendering::PostProcessSettings>(),
                [this] { return &m_editor.scene().render_settings().post; }, edit);
        m_sheet.add_section("Shadows", "sun", "k")
            .add_fields(
                *types.find<rendering::ShadowSettings>(),
                [this] { return &m_editor.scene().render_settings().shadows; }, edit);
        add_environment();
    }

    void RenderingPanel::add_environment() {
        auto& list = m_sheet.add_section("Environment photo", "globe", "b");
        const auto settings = [this]() -> rendering::RenderSettings& { return m_editor.scene().render_settings(); };
        const Edit edit{.begin = [] {}, .commit = [this] { m_editor.mark_changed(); }};
        auto& photo = list.add_asset(
            "Photo", "globe", [this, settings] { return m_editor.resources().id_of(settings().environment).name; },
            [this](const std::string& asset) {
                const auto* project = m_editor.projects().active();
                if (project && asset.ends_with(".hdr"))
                    m_editor.load_environment(project->resolve(asset));
            });
        photo.tip = "An .hdr picture around the scene. It replaces the sky";
        list.add_number("Brightness",
                        {.get = [settings] { return settings().environment_intensity; },
                         .set = [settings](const f32& value) { settings().environment_intensity = value; }},
                        {.step = 0.02f, .min = 0.0f, .max = 8.0f, .decimals = 2}, edit);
        list.add_button("Choose a photo...", [this] { m_editor.open_file_dialog(FileRequest::Environment); });
        list.add_button("Use the sky instead", [this, settings] {
            settings().environment = {};
            m_editor.mark_changed();
        });
    }

    void RenderingPanel::show_in(ui::Model& model) {
        m_sheet.show_in(model);
        m_sheet.publish();
    }

    void RenderingPanel::update(const f32) {
        if (is_visible())
            m_sheet.refresh();
    }
} // namespace star::editor
