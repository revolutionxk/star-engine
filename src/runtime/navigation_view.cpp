#include "star/runtime/navigation_view.hpp"

#include "star/ecs/world.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/navigation/components/navigation_agent.hpp"
#include "star/rendering/debug_renderer.hpp"
#include "star/scene/collision_meshes.hpp"
#include "star/scene/scene.hpp"

namespace star::runtime {
    constexpr Color4 SURFACE_COLOR{0.1f, 0.55f, 1.0f, 1.0f};
    constexpr f32 SURFACE_FILL = 0.32f;
    constexpr Color4 PATH_COLOR{1.0f, 0.55f, 0.05f, 1.0f};
    constexpr f32 ABOVE_GROUND = 0.04f;
    constexpr f32 PATH_ABOVE_GROUND = 0.12f;
    constexpr f32 PATH_WIDTH = 0.12f;
    constexpr f32 PATH_FILL = 0.7f;

    void NavigationView::follow(scene::Scene& scene, const resources::ResourceManager& resources,
                                const f32 delta_time) {
        auto& world = scene.world();
        if (!std::exchange(m_is_following, true)) {
            m_physics.take_meshes_from(resources, &scene::meshes_shown_by);
            m_physics.take_grounds_from([&scene, &resources](std::vector<physics::PlacedGround>& found) {
                scene::grounds_in(scene, resources, found);
            });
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

    void NavigationView::draw_paths(const ecs::World& world, const navigation::NavigationSystem& navigation,
                                    rendering::DebugRenderer& debug) {
        const Vector3 lift{0.0f, PATH_ABOVE_GROUND, 0.0f};
        debug.use_fill(PATH_FILL);
        world.each<const components::NavigationAgent>(
            [&](const ecs::Entity& entity, const components::NavigationAgent& agent) {
                if (!agent.has_target)
                    return;
                const auto corners = navigation.find_path(ecs::world_position(entity), agent.target);
                for (std::size_t i = 1; i < corners.size(); ++i) {
                    const Vector3 from = corners[i - 1] + lift;
                    const Vector3 to = corners[i] + lift;
                    const Vector3 side = (to - from).cross(Vector3::up()).normalized() * (PATH_WIDTH * 0.5f);
                    debug.draw_face(from - side, from + side, to + side, PATH_COLOR);
                    debug.draw_face(from - side, to + side, to - side, PATH_COLOR);
                }
                if (!corners.empty())
                    debug.draw_circle(corners.back() + lift, Vector3::up(), agent.stopping_distance, PATH_COLOR);
            });
        debug.use_fill(0.0f);
    }
} // namespace star::runtime
