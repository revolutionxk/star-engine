#include "sun_handle.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

#include <spdlog/fmt/fmt.h>

#include "commands/entity_commands.hpp"
#include "light_aim.hpp"
#include "star/ecs/world.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/rendering/components/light.hpp"
#include "star/rendering/viewport.hpp"

namespace star::editor {
    constexpr f32 REACH = 26.0f;
    constexpr f32 GLOW_SPEED = 9.0f;
    constexpr int RAYS = 8;

    static ecs::Entity find_sun(const ecs::World& world) {
        ecs::Entity sun;
        world.each<const components::Light, const components::Transform>(
            [&sun](const ecs::Entity& entity, const components::Light& light, const auto&) {
                if (!sun.is_valid() && light.type == components::Light::Type::Directional)
                    sun = entity;
            });
        return sun;
    }

    void SunHandle::update(const ecs::World& world, const rendering::Viewport& viewport, const ImVec2& position,
                           const ImVec2& size, const bool can_interact, CommandStack& commands) {
        if (!is_dragging())
            m_sun = find_sun(world);
        m_is_over = false;
        if (!m_sun.is_valid() || size.x <= 0.0f || size.y <= 0.0f) {
            m_before.reset();
            return;
        }

        const auto& view_projection = viewport.cur_view_proj();
        const auto mouse = ImGui::GetMousePos();
        const auto center_of = [&]() -> std::optional<ImVec2> {
            const auto place = place_in_view(view_projection, -ecs::world_forward(m_sun));
            if (!place)
                return std::nullopt;
            return ImVec2{position.x + place->x * size.x, position.y + place->y * size.y};
        };

        if (is_dragging()) {
            const Vector2 place{(mouse.x + m_grab_offset.x - position.x) / size.x,
                                (mouse.y + m_grab_offset.y - position.y) / size.y};
            aim(m_sun, -sky_direction_at(view_projection, place));
            if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
                commands.push(std::make_unique<SetComponentCommand>(
                    m_sun, reflection::id_of<components::Transform>(), std::exchange(m_before, {}),
                    clone_component(m_sun, reflection::id_of<components::Transform>()), "Move the sun"));
        }

        const auto center = center_of();
        if (!center)
            return;
        m_is_over = can_interact && std::hypot(mouse.x - center->x, mouse.y - center->y) <= REACH;
        if (m_is_over && !is_dragging() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            m_before = clone_component(m_sun, reflection::id_of<components::Transform>());
            m_grab_offset = {center->x - mouse.x, center->y - mouse.y};
        }
        draw(*center, ImGui::GetIO().DeltaTime);
    }

    void SunHandle::draw(const ImVec2& center, const f32 delta_time) {
        const f32 wanted = is_dragging() ? 1.0f : m_is_over ? 0.7f : 0.0f;
        m_glow += (wanted - m_glow) * std::min(delta_time * GLOW_SPEED, 1.0f);
        if (m_glow < 0.01f)
            return;

        auto& canvas = *ImGui::GetWindowDrawList();
        const auto color = ImGui::ColorConvertFloat4ToU32({1.0f, 0.84f, 0.46f, m_glow});
        const f32 radius = 15.0f + 3.0f * m_glow;
        canvas.AddCircle(center, radius, color, 48, 1.75f);
        for (int i = 0; i < RAYS; ++i) {
            const f32 angle = static_cast<f32>(i) / RAYS * math::Constantsf::two_pi;
            const ImVec2 way{std::cos(angle), std::sin(angle)};
            const f32 start = radius + 4.0f;
            const f32 end = start + 5.0f * m_glow;
            canvas.AddLine({center.x + way.x * start, center.y + way.y * start},
                           {center.x + way.x * end, center.y + way.y * end}, color, 1.75f);
        }
        if (!is_dragging())
            return;

        const auto angles = ecs::world_rotation(m_sun).to_euler() * math::Constantsf::rad_to_deg;
        const auto text = fmt::format("{:.0f}\u00b0 high, {:.0f}\u00b0 around", -angles.x, angles.y);
        const auto extent = ImGui::CalcTextSize(text.c_str());
        const ImVec2 corner{center.x - extent.x * 0.5f, center.y + radius + 16.0f};
        canvas.AddRectFilled({corner.x - 7.0f, corner.y - 4.0f},
                             {corner.x + extent.x + 7.0f, corner.y + extent.y + 4.0f}, IM_COL32(23, 24, 26, 210), 5.0f);
        canvas.AddText(corner, IM_COL32(228, 229, 233, 255), text.c_str());
    }
} // namespace star::editor
