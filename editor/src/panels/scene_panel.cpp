#include "scene_panel.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include <imgui.h>
#include <spdlog/fmt/fmt.h>

#include "../core/icon_registry.hpp"
#include "../core/preferences.hpp"
#include "../core/scene_camera.hpp"
#include "../core/visuals.hpp"
#include "../editor_window.hpp"
#include "../ui/popups.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/rendering/components/light.hpp"
#include "star/rendering/passes/picking_pass.hpp"
#include "star/scene/scene.hpp"

namespace star::editor {
    constexpr f32 MARKER_HALF = 11.0f;
    constexpr ImVec4 CAMERA_COLOR{0.56f, 0.69f, 1.0f, 1.0f};
    constexpr ImVec4 LIGHT_COLOR{1.0f, 0.88f, 0.56f, 1.0f};
    constexpr ImVec4 SELECTED_COLOR{1.0f, 0.70f, 0.25f, 1.0f};
    constexpr std::array TOOLS{GizmoSystem::Operation::Translate, GizmoSystem::Operation::Rotate,
                               GizmoSystem::Operation::Scale};

    ScenePanel::ScenePanel(EditorWindow& editor, rendering::PickingPass& picking, Popups& popups,
                           Preferences& preferences, SceneCamera& camera)
        : ViewportPanel("Scene", "axis-3d", editor.device()), m_editor(editor), m_picking(picking), m_popups(popups),
          m_preferences(preferences), m_camera(camera) {}

    static Vector2 below(Rml::Event& event) {
        auto& button = *event.GetCurrentElement();
        const auto origin = ui::origin_of(button);
        return {origin.x, origin.y + ui::size_of(button).y + 5.0f * ui::scale_of(button)};
    }

    void ScenePanel::show_in(ui::Model& model) {
        model.show("state", m_state);
        model.show("tool", m_tool);
        model.show("uses_world", m_uses_world);
        model.show("has_selection", m_has_selection);
        model.show("step", m_step);
        model.show("preferences", m_preferences);
        model.show("mode", m_mode_name);
        model.on("use", [this](const int tool) { m_gizmo.set_operation(TOOLS[static_cast<std::size_t>(tool)]); });
        model.on("toggle_space",
                 [this] { m_gizmo.set_space(*m_uses_world ? GizmoSystem::Space::Local : GizmoSystem::Space::World); });
        model.on("toggle_snap", [this, &model] {
            m_preferences.snaps = !m_preferences.snaps;
            model.changed("preferences");
        });
        model.on("focus", [this] { focus_selection(); });
        model.on("open_steps", [this](Rml::Event& event) { open_steps(below(event)); });
        model.on("open_views", [this](Rml::Event& event) { open_views(below(event)); });
        model.on("open_modes", [this](Rml::Event& event) { open_modes(below(event)); });
        model.on("open_shown", [this](Rml::Event& event) { open_shown(below(event)); });
    }

    f32& ScenePanel::step_setting() const {
        switch (m_gizmo.operation()) {
            case GizmoSystem::Operation::Rotate:
                return m_preferences.snap_turn;
            case GizmoSystem::Operation::Scale:
                return m_preferences.snap_scale;
            default:
                return m_preferences.snap_move;
        }
    }

    bool ScenePanel::is_snapping() const {
        const auto& io = ImGui::GetIO();
        return m_preferences.snaps != (io.KeyCtrl || io.KeySuper);
    }

    f32 ScenePanel::move_step() const {
        return is_snapping() ? m_preferences.snap_move : 0.0f;
    }

    static std::string step_text(const GizmoSystem::Operation operation, const f32 step) {
        const char* unit = operation == GizmoSystem::Operation::Rotate      ? "\u00b0"
                           : operation == GizmoSystem::Operation::Translate ? " m"
                                                                            : "";
        return fmt::format("{:g}{}", step, unit);
    }

    void ScenePanel::open_steps(const Vector2& at) {
        static constexpr std::array MOVES{0.05f, 0.1f, 0.25f, 0.5f, 1.0f, 5.0f};
        static constexpr std::array TURNS{1.0f, 5.0f, 15.0f, 30.0f, 45.0f, 90.0f};
        static constexpr std::array SCALES{0.05f, 0.1f, 0.25f, 0.5f, 1.0f, 2.0f};
        const auto operation = m_gizmo.operation();
        const auto& steps = operation == GizmoSystem::Operation::Rotate  ? TURNS
                            : operation == GizmoSystem::Operation::Scale ? SCALES
                                                                         : MOVES;
        std::vector<MenuItem> items;
        for (const f32 step : steps)
            items.push_back({.label = step_text(operation, step),
                             .action =
                                 [this, step] {
                                     step_setting() = step;
                                     m_preferences.snaps = true;
                                 },
                             .checked = step == step_setting()});
        m_popups.open_menu(at, items);
    }

    void ScenePanel::open_views(const Vector2& at) {
        const std::array<std::pair<const char*, Vector3>, 6> sides{{{"Front", {0.0f, 0.0f, 1.0f}},
                                                                    {"Back", {0.0f, 0.0f, -1.0f}},
                                                                    {"Left", {-1.0f, 0.0f, 0.0f}},
                                                                    {"Right", {1.0f, 0.0f, 0.0f}},
                                                                    {"Top", {0.0f, 1.0f, 0.0f}},
                                                                    {"Bottom", {0.0f, -1.0f, 0.0f}}}};
        std::vector<MenuItem> items;
        for (const auto& [name, side] : sides)
            items.push_back({.label = name, .action = [this, side] { m_camera.look_from(side); }});
        m_popups.open_menu(at, items);
    }

    void ScenePanel::open_shown(const Vector2& at) {
        const auto toggle = [this](const char* label, bool Preferences::* setting) {
            return MenuItem{.label = label,
                            .action = [this, setting] { m_preferences.*setting = !(m_preferences.*setting); },
                            .checked = m_preferences.*setting};
        };
        m_popups.open_menu(at, {toggle("Grid", &Preferences::show_grid),
                                toggle("Icons of lights and cameras", &Preferences::show_icons),
                                toggle("Outlines of lights and cameras", &Preferences::show_outlines),
                                toggle("Colliders", &Preferences::show_colliders)});
    }

    void ScenePanel::open_modes(const Vector2& at) {
        std::vector<MenuItem> items;
        for (std::size_t i = 0; i < rendering::VIEW_MODE_NAMES.size(); ++i) {
            const auto mode = static_cast<rendering::ViewMode>(i);
            if (mode == rendering::ViewMode::BaseColor)
                items.emplace_back();
            items.push_back({.label = std::string{rendering::VIEW_MODE_NAMES[i]},
                             .action = [this, mode] { m_mode = mode; },
                             .checked = mode == m_mode});
        }
        m_popups.open_menu(at, items);
    }

    void ScenePanel::focus_selection() const {
        if (const auto entity = m_editor.selection().entity(); entity.is_valid())
            m_camera.look_at(entity, m_editor.resources());
    }

    void ScenePanel::update(const f32 delta_time) {
        m_state = name_of(m_editor.play_state());
        m_mode_name = std::string{rendering::VIEW_MODE_NAMES[static_cast<std::size_t>(m_mode)]};
        m_tool = static_cast<int>(std::ranges::find(TOOLS, m_gizmo.operation()) - TOOLS.begin());
        m_uses_world = m_gizmo.space() == GizmoSystem::Space::World;
        m_has_selection = m_editor.selection().entity().is_valid();
        m_step = step_text(m_gizmo.operation(), step_setting());
    }

    void ScenePanel::draw(const bool can_interact) {
        draw_image();
        const ImVec2 position = ImGui::GetItemRectMin();
        const ImVec2 size = ImGui::GetItemRectSize();
        m_sun.update(m_editor.scene().world(), viewport(), position, size,
                     can_interact && !GizmoSystem::is_over() && !GizmoSystem::is_using(), m_editor.commands());
        ImGui::BeginDisabled((!can_interact && !GizmoSystem::is_using()) || m_sun.is_dragging());
        m_gizmo.set_step(is_snapping() ? step_setting() : 0.0f);
        m_gizmo.manipulate(m_editor.selection().entity(), position, size, viewport(), m_editor.commands());
        ImGui::EndDisabled();
        draw_labels(m_editor.simulation().overlay());

        const auto marker = draw_markers();
        if (m_sun.is_over() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            m_editor.selection().select(m_sun.sun());
            return;
        }
        if (!can_interact || GizmoSystem::is_over() || GizmoSystem::is_using() || ImGui::GetIO().KeyAlt ||
            !ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            return;
        if (marker.is_valid())
            m_editor.selection().select(marker);
        else
            pick_under_mouse();
    }

    ecs::Entity ScenePanel::draw_markers() const {
        const ImVec2 origin = ImGui::GetItemRectMin();
        const ImVec2 size = ImGui::GetItemRectSize();
        const ImVec2 mouse = ImGui::GetMousePos();
        const Matrix4 view_proj = viewport().cur_view_proj();
        const auto selected = m_editor.selection().entity();
        ecs::Entity under_mouse;
        if (!m_preferences.show_icons)
            return under_mouse;
        f32 nearest = std::numeric_limits<f32>::max();

        const auto draw = [&](const ecs::Entity& entity, const ImVec4& color) {
            const Vector3 place = ecs::world_position(entity);
            const Vector4 clip = view_proj * Vector4{place.x, place.y, place.z, 1.0f};
            if (clip.w <= 1e-4f || std::abs(clip.x) > clip.w * 1.1f || std::abs(clip.y) > clip.w * 1.1f)
                return;
            const f32 x = origin.x + (clip.x / clip.w * 0.5f + 0.5f) * size.x;
            const f32 y = origin.y + (0.5f - clip.y / clip.w * 0.5f) * size.y;
            ImGui::GetWindowDrawList()->AddImage(
                m_editor.icons().icon(visual_of(entity).icon), {x - MARKER_HALF, y - MARKER_HALF},
                {x + MARKER_HALF, y + MARKER_HALF}, {0, 0}, {1, 1},
                ImGui::ColorConvertFloat4ToU32(entity == selected ? SELECTED_COLOR : color));

            const f32 away = std::max(std::abs(mouse.x - x), std::abs(mouse.y - y));
            if (away <= MARKER_HALF && away < nearest) {
                nearest = away;
                under_mouse = entity;
            }
        };

        const auto& world = m_editor.scene().world();
        world.each<const components::Camera, const components::Transform>(
            [&](const ecs::Entity& entity, const auto&, const auto&) { draw(entity, CAMERA_COLOR); });
        world.each<const components::Light, const components::Transform>(
            [&](const ecs::Entity& entity, const auto&, const auto&) { draw(entity, LIGHT_COLOR); });
        return under_mouse;
    }

    void ScenePanel::pick_under_mouse() const {
        const ImVec2 origin = ImGui::GetItemRectMin();
        const ImVec2 size = ImGui::GetItemRectSize();
        const ImVec2 mouse = ImGui::GetMousePos();
        const f32 u = (mouse.x - origin.x) / size.x;
        const f32 v = (mouse.y - origin.y) / size.y;
        if (u >= 0.0f && u < 1.0f && v >= 0.0f && v < 1.0f)
            m_picking.request(static_cast<u32>(u * static_cast<f32>(viewport().width())),
                              static_cast<u32>(v * static_cast<f32>(viewport().height())));
    }
} // namespace star::editor
