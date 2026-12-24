#include "rendering_panel.hpp"

#include <filesystem>
#include <utility>

#include "../core/asset_kinds.hpp"
#include "../editor_window.hpp"
#include "../ui/popups.hpp"
#include "../ui/shader_fields.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/scene.hpp"

namespace star::editor {
    RenderingPanel::RenderingPanel(EditorWindow& editor, const FieldTools& tools)
        : Panel("Rendering", "palette"), m_editor(editor), m_popups(tools.popups), m_sheet(tools) {
        auto& types = reflection::TypeRegistry::instance();
        types.register_type<rendering::PostProcessSettings>();
        types.register_type<rendering::ShadowSettings>();
        build();
    }

    void RenderingPanel::build() {
        m_shown = current();
        const auto& types = reflection::TypeRegistry::instance();
        const Edit edit{.begin = [] {}, .commit = [this] { m_editor.mark_changed(); }};
        m_sheet.add_groups(
            *types.find<rendering::PostProcessSettings>(), [this] { return &m_editor.scene().render_settings().post; },
            edit);
        m_sheet.add_groups(
            *types.find<rendering::ShadowSettings>(), [this] { return &m_editor.scene().render_settings().shadows; },
            edit);
        add_color_table();
        add_environment();
        add_effects();
    }

    RenderingPanel::Shown RenderingPanel::current() const {
        Shown shown{.shader_revision = m_editor.shader_revision()};
        for (const auto& effect : m_editor.scene().render_settings().post.effects)
            shown.effects.push_back(effect.shader);
        return shown;
    }

    void RenderingPanel::change_effects(const std::function<void(std::vector<rendering::ImageEffect>&)>& change) {
        change(m_editor.scene().render_settings().post.effects);
        m_editor.mark_changed();
    }

    void RenderingPanel::add_effects() {
        auto& list = m_sheet.add_section("Image shaders", "sparkles", "m").properties;
        auto& slot = list.add_asset(
            "Add", "sparkles", [] { return std::string{}; },
            {.accept =
                 [this](const std::string& asset) {
                     auto& resources = m_editor.resources();
                     const auto shader = resources.load_shader({.name = asset});
                     if (!shader)
                         m_editor.notifications().error("The shader was not loaded", describe(shader.error()));
                     else if (resources.get(*shader)->kind == resources::ShaderKind::Surface)
                         m_editor.notifications().error("This shader is for materials",
                                                        "An image shader has an effect() or a grade() function");
                     else
                         change_effects([&](auto& effects) { effects.push_back({.shader = *shader}); });
                 },
             .fits = is_shader});
        slot.tip = "A .starshader file with an effect() or a grade() function";
        for (std::size_t place = 0; place < m_shown.effects.size(); ++place)
            add_effect(place);
    }

    void RenderingPanel::add_effect(const std::size_t place) {
        const auto find = [this, place]() -> rendering::ImageEffect* {
            auto& effects = m_editor.scene().render_settings().post.effects;
            return place < effects.size() ? &effects[place] : nullptr;
        };
        const Edit edit{.begin = [] {}, .commit = [this] { m_editor.mark_changed(); }};
        const auto name = m_editor.resources().id_of(m_shown.effects[place]).name;
        auto& section = m_sheet.add_section(
            std::filesystem::path{name}.stem().string(), "sparkles", "m", [this, place](const Vector2& at) {
                std::vector<MenuItem> items;
                if (place > 0)
                    items.push_back({.label = "Draw earlier", .action = [this, place] {
                                         change_effects(
                                             [place](auto& effects) { std::swap(effects[place - 1], effects[place]); });
                                     }});
                items.push_back({.label = "Remove",
                                 .action =
                                     [this, place] {
                                         change_effects([place](auto& effects) {
                                             effects.erase(effects.begin() + static_cast<std::ptrdiff_t>(place));
                                         });
                                     },
                                 .icon = "trash-2"});
                m_popups.open_menu(at, items);
            });
        section.toggle = Toggle{{.get = [find] { return find() && find()->enabled; },
                                 .set =
                                     [find](const bool& enabled) {
                                         if (auto* effect = find())
                                             effect->enabled = enabled;
                                     }},
                                edit};
        add_shader_fields(
            section.properties, m_editor.resources(), m_shown.effects[place],
            [find]() -> resources::ShaderInputs* { return find() ? &find()->inputs : nullptr; }, edit);
    }

    void RenderingPanel::add_color_table() {
        auto& list = m_sheet.add_section("Color table", "palette", "m").properties;
        const auto post = [this]() -> rendering::PostProcessSettings& {
            return m_editor.scene().render_settings().post;
        };
        auto& slot = list.add_asset(
            "Table", "palette", [this, post] { return m_editor.resources().id_of(post().color_table).name; },
            {.accept =
                 [this, post](const std::string& asset) {
                     const auto table =
                         m_editor.resources().load_texture({.name = asset}, resources::TextureUse::Table);
                     if (!table) {
                         m_editor.notifications().error("The color table was not used", describe(table.error()));
                         return;
                     }
                     post().color_table = *table;
                     m_editor.mark_changed();
                 },
             .fits = is_color_table,
             .clear =
                 [this, post] {
                     post().color_table = {};
                     m_editor.mark_changed();
                 }});
        slot.tip = "A .cube file, or a strip of squares such as 1024 by 32";
    }

    void RenderingPanel::add_environment() {
        auto& list = m_sheet.add_section("Environment photo", "globe", "b").properties;
        const auto settings = [this]() -> rendering::RenderSettings& { return m_editor.scene().render_settings(); };
        const Edit edit{.begin = [] {}, .commit = [this] { m_editor.mark_changed(); }};
        auto& photo = list.add_asset(
            "Photo", "globe", [this, settings] { return m_editor.resources().id_of(settings().environment).name; },
            {.accept =
                 [this](const std::string& asset) {
                     m_editor.load_environment(m_editor.projects().active()->resolve(asset));
                 },
             .fits = is_photo,
             .clear =
                 [this, settings] {
                     settings().environment = {};
                     m_editor.mark_changed();
                 }});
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
        if (!is_visible())
            return;
        if (current() != m_shown) {
            m_sheet.clear();
            build();
            m_sheet.publish();
        }
        m_sheet.refresh();
    }
} // namespace star::editor
