#include "star/runtime/navigation_view.hpp"

#include "star/rendering/debug_renderer.hpp"
#include "star/runtime/collision_meshes.hpp"

namespace star::runtime {
    constexpr Color4 EDGE_COLOR{0.3f, 0.85f, 1.0f, 1.0f};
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
        m_edges.clear();
        m_drawn = nullptr;
    }

    void NavigationView::draw(const navigation::NavigationSystem& navigation, rendering::DebugRenderer& debug) {
        if (std::exchange(m_drawn, &navigation) != &navigation ||
            std::exchange(m_drawn_revision, navigation.revision()) != navigation.revision())
            m_edges = navigation.edges();
        const Vector3 lift{0.0f, ABOVE_GROUND, 0.0f};
        for (const auto& [from, to] : m_edges)
            debug.draw_line(from + lift, to + lift, EDGE_COLOR);
    }
} // namespace star::runtime
