#include "star/runtime/navigation_view.hpp"

#include "star/rendering/debug_renderer.hpp"
#include "star/runtime/collision_meshes.hpp"

namespace star::runtime {
    constexpr Color4 SURFACE_COLOR{0.1f, 0.55f, 1.0f, 1.0f};
    constexpr f32 SURFACE_FILL = 0.32f;
    constexpr f32 ABOVE_GROUND = 0.04f;

    void NavigationView::follow(ecs::World& world, const resources::ResourceManager& resources, const f32 delta_time) {
        if (!std::exchange(m_is_following, true)) {
            m_physics.take_meshes_from(resources, &meshes_shown_by);
            m_physics.track(world);
            m_navigation.build(world, m_physics.bodies());
            return;
        }
        m_physics.track(world);
        m_navigation.follow_changes(world, m_physics.bodies(), delta_time);
    }

    void NavigationView::forget() {
        if (!std::exchange(m_is_following, false))
            return;
        m_navigation.reset();
        m_physics.reset();
        m_surface = {};
        m_drawn = nullptr;
    }

    void NavigationView::draw(const navigation::NavigationSystem& navigation, rendering::DebugRenderer& debug) {
        if (std::exchange(m_drawn, &navigation) != &navigation ||
            std::exchange(m_drawn_revision, navigation.revision()) != navigation.revision())
            m_surface = navigation.surface();
        const Vector3 lift{0.0f, ABOVE_GROUND, 0.0f};
        const auto& [triangles, borders] = m_surface;
        debug.use_fill(SURFACE_FILL);
        for (std::size_t i = 0; i + 2 < triangles.size(); i += 3)
            debug.draw_face(triangles[i] + lift, triangles[i + 1] + lift, triangles[i + 2] + lift, SURFACE_COLOR);
        debug.use_fill(0.0f);
        for (const auto& [from, to] : borders)
            debug.draw_line(from + lift, to + lift, SURFACE_COLOR);
    }
} // namespace star::runtime
