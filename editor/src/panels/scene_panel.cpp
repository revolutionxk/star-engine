#include "scene_panel.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include <imgui.h>
#include <spdlog/fmt/fmt.h>

#include "../core/icon_registry.hpp"
#include "../core/placement.hpp"
#include "../core/preferences.hpp"
#include "../core/scene_camera.hpp"
#include "../core/visuals.hpp"
#include "../editor_window.hpp"
#include "../ui/popups.hpp"
#include "star/audio/components/sound_source.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/rendering/components/decal.hpp"
#include "star/rendering/components/light.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/rendering/components/particles.hpp"
#include "star/rendering/passes/picking_pass.hpp"
#include "star/scene/scene.hpp"

namespace star::editor {
    constexpr f32 MARKER_HALF = 11.0f;
    constexpr ImVec4 CAMERA_COLOR{0.56f, 0.69f, 1.0f, 1.0f};
    constexpr ImVec4 LIGHT_COLOR{1.0f, 0.88f, 0.56f, 1.0f};
    constexpr ImVec4 OTHER_COLOR{0.86f, 0.88f, 0.92f, 0.9f};
    constexpr ImVec4 SELECTED_COLOR{1.0f, 0.70f, 0.25f, 1.0f};
    constexpr ImVec4 BOX_COLOR{1.0f, 0.70f, 0.25f, 0.12f};
    constexpr f32 SMALLEST_BOX = 4.0f;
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
        m_popups.open_menu(at, {toggle("Grid", &Preferences::show_grid), toggle("Icons", &Preferences::show_icons),
                                toggle("Shapes of what is selected", &Preferences::show_outlines),
                                toggle("Colliders", &Preferences::show_colliders),
                                toggle("Navigation", &Preferences::show_navigation)});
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
        m_camera.look_at(m_editor.selection().entities(), m_editor.resources());
    }

    void ScenePanel::update(const f32 delta_time) {
        m_state = name_of(m_editor.play_state());
        m_mode_name = std::string{rendering::VIEW_MODE_NAMES[static_cast<std::size_t>(m_mode)]};
        m_tool = static_cast<int>(std::ranges::find(TOOLS, m_gizmo.operation()) - TOOLS.begin());
        m_uses_world = m_gizmo.space() == GizmoSystem::Space::World;
        m_has_selection = m_editor.selection().entity().is_valid();
        m_step = step_text(m_gizmo.operation(), step_setting());
        take_picked();
    }

    void ScenePanel::draw(const bool can_interact, const rendering::DebugOverlay& gizmos) {
        draw_image();
        const ImVec2 position = ImGui::GetItemRectMin();
        const ImVec2 size = ImGui::GetItemRectSize();
        m_sun.update(m_editor.scene().world(), viewport(), position, size,
                     can_interact && !GizmoSystem::is_over() && !GizmoSystem::is_using(), m_editor.commands());
        auto& brush = m_editor.terrain_brush();
        const auto shaped = m_editor.selection().entity();
        const bool shapes_ground = m_editor.play_state() == PlayState::Editing && brush.is_ready_for(shaped);
        if (shapes_ground) {
            const auto& io = ImGui::GetIO();
            const f32 density = m_editor.window().pixel_density();
            const bool can_shape = can_interact && !io.KeyAlt && !m_sun.is_over();
            brush.update(shaped,
                         {.ray = ray_through(Vector2{io.MousePos.x, io.MousePos.y} * density),
                          .is_over = can_shape,
                          .is_pressed = (can_shape || brush.is_painting()) && ImGui::IsMouseDown(ImGuiMouseButton_Left),
                          .is_reversed = io.KeyShift},
                         io.DeltaTime, m_editor.resources(), m_editor.commands());
        }
        m_is_shaping = brush.is_painting();
        ImGui::BeginDisabled((!can_interact && !GizmoSystem::is_using()) || m_sun.is_dragging() || shapes_ground);
        m_gizmo.set_step(is_snapping() ? step_setting() : 0.0f);
        const auto& selection = m_editor.selection();
        const bool is_asked = m_editor.entity_request().is_open();
        if (!is_asked)
            m_gizmo.manipulate(selection.entity(), selection.topmost(), position, size, viewport(),
                               m_editor.commands());
        ImGui::EndDisabled();
        draw_labels(m_editor.simulation().overlay());
        draw_labels(gizmos);

        const auto markers = m_preferences.show_icons ? draw_markers(position, size) : std::vector<Marker>{};
        const bool is_on_gizmo = !is_asked && (GizmoSystem::is_over() || GizmoSystem::is_using());
        const bool can_select =
            can_interact && !ImGui::GetIO().KeyAlt && (is_asked || (!shapes_ground && !is_on_gizmo));
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            if (m_sun.is_over() && !is_asked)
                m_editor.selection().select(m_sun.sun());
            else if (can_select)
                m_pressed_at = ImGui::GetMousePos();
        }
        if (m_pressed_at)
            select_with_mouse(markers, position, size);
    }

    void ScenePanel::select_with_mouse(const std::vector<Marker>& markers, const ImVec2& origin, const ImVec2& size) {
        const ImVec2 mouse = ImGui::GetMousePos();
        const ImVec2 end{std::clamp(mouse.x, origin.x, origin.x + size.x),
                         std::clamp(mouse.y, origin.y, origin.y + size.y)};
        const ImVec2 low{std::min(m_pressed_at->x, end.x), std::min(m_pressed_at->y, end.y)};
        const ImVec2 high{std::max(m_pressed_at->x, end.x), std::max(m_pressed_at->y, end.y)};
        const bool is_box = std::max(high.x - low.x, high.y - low.y) >= SMALLEST_BOX;
        if (is_box) {
            auto& list = *ImGui::GetWindowDrawList();
            list.AddRectFilled(low, high, ImGui::ColorConvertFloat4ToU32(BOX_COLOR));
            list.AddRect(low, high, ImGui::ColorConvertFloat4ToU32(SELECTED_COLOR));
        }
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
            return;

        const auto& io = ImGui::GetIO();
        m_pick = {.is_box = is_box,
                  .adds = io.KeyShift || io.KeyCtrl || io.KeySuper,
                  .low = {(low.x - origin.x) / size.x, (low.y - origin.y) / size.y},
                  .high = {(high.x - origin.x) / size.x, (high.y - origin.y) / size.y},
                  .markers = {}};
        const ImVec2 press = *std::exchange(m_pressed_at, std::nullopt);
        const auto reach = [&](const Marker& marker) {
            return std::max(std::abs(press.x - marker.place.x), std::abs(press.y - marker.place.y));
        };
        if (is_box) {
            for (const auto& marker : markers)
                if (marker.place.x >= low.x && marker.place.x <= high.x && marker.place.y >= low.y &&
                    marker.place.y <= high.y)
                    m_pick.markers.push_back(marker.entity);
        } else if (const auto nearest = std::ranges::min_element(markers, {}, reach);
                   nearest != markers.end() && reach(*nearest) <= MARKER_HALF) {
            pick({nearest->entity});
            return;
        }

        const Vector2 pixels{static_cast<f32>(viewport().width()), static_cast<f32>(viewport().height())};
        const Vector2 from = m_pick.low * pixels;
        const Vector2 to = is_box ? m_pick.high * pixels : from;
        m_picking.request({.x = static_cast<u32>(from.x),
                           .y = static_cast<u32>(from.y),
                           .width = static_cast<u32>(to.x - from.x) + 1,
                           .height = static_cast<u32>(to.y - from.y) + 1});
    }

    void ScenePanel::take_picked() {
        const auto found = m_picking.poll();
        if (!found)
            return;
        std::vector<ecs::Entity> entities;
        for (const u64 id : *found)
            entities.push_back(m_editor.scene().world().entity(id));
        if (m_pick.is_box) {
            const auto [around, inside] =
                std::ranges::partition(entities, [this](const ecs::Entity& entity) { return !surrounds_box(entity); });
            if (around != entities.begin())
                entities.erase(around, inside);
        }
        entities.insert(entities.end(), m_pick.markers.begin(), m_pick.markers.end());
        pick(std::move(entities));
    }

    bool ScenePanel::surrounds_box(const ecs::Entity& entity) const {
        const auto bounds = bounds_of(entity, m_editor.resources());
        const Matrix4 view_proj = viewport().cur_view_proj();
        Vector2 low{1.0f, 1.0f};
        Vector2 high{0.0f, 0.0f};
        for (int i = 0; i < 8; ++i) {
            const Vector3 corner = bounds.corner(i);
            const Vector4 clip = view_proj * Vector4{corner.x, corner.y, corner.z, 1.0f};
            if (clip.w <= 1e-4f)
                return true;
            const Vector2 place{clip.x / clip.w * 0.5f + 0.5f, 0.5f - clip.y / clip.w * 0.5f};
            low = {std::min(low.x, place.x), std::min(low.y, place.y)};
            high = {std::max(high.x, place.x), std::max(high.y, place.y)};
        }
        return low.x < m_pick.low.x && low.y < m_pick.low.y && high.x > m_pick.high.x && high.y > m_pick.high.y;
    }

    void ScenePanel::pick(std::vector<ecs::Entity> entities) const {
        auto& selection = m_editor.selection();
        if (auto& request = m_editor.entity_request(); request.is_open()) {
            if (!entities.empty())
                request.answer(entities.front());
            return;
        }
        if (!m_pick.adds)
            selection.select(std::move(entities));
        else if (m_pick.is_box)
            selection.add(entities);
        else if (!entities.empty())
            selection.toggle(entities.front());
    }

    std::vector<ScenePanel::Marker> ScenePanel::draw_markers(const ImVec2& origin, const ImVec2& size) const {
        const Matrix4 view_proj = viewport().cur_view_proj();
        const auto& selection = m_editor.selection();
        std::vector<Marker> markers;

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
                ImGui::ColorConvertFloat4ToU32(selection.contains(entity) ? SELECTED_COLOR : color));
            markers.push_back({entity, {x, y}});
        };

        const auto& world = m_editor.scene().world();
        world.each<const components::Camera, const components::Transform>(
            [&](const ecs::Entity& entity, const auto&, const auto&) { draw(entity, CAMERA_COLOR); });
        world.each<const components::Light, const components::Transform>(
            [&](const ecs::Entity& entity, const auto&, const auto&) { draw(entity, LIGHT_COLOR); });
        if (m_editor.play_state() == PlayState::Editing) {
            const auto draw_bodiless = [&](const ecs::Entity& entity, const auto&) {
                if (!entity.has<components::MeshRenderer>())
                    draw(entity, OTHER_COLOR);
            };
            world.each<const components::Decal>(draw_bodiless);
            world.each<const components::Particles>(draw_bodiless);
            world.each<const components::SoundSource>(draw_bodiless);
        }
        return markers;
    }
} // namespace star::editor
