#include "star/navigation/navigation_system.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <numeric>
#include <ranges>
#include <thread>
#include <utility>

#include "star/ecs/components/transform.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/navigation/components/navigation_agent.hpp"
#include "star/physics/components/character_controller.hpp"

namespace star::navigation {
    constexpr f32 SECONDS_BETWEEN_CHECKS = 0.25f;
    constexpr f32 TELEPORT = 1.0f;
    constexpr f32 SLOWEST_TURN = 0.1f;
    constexpr std::size_t TILES_WORTH_THREADS = 4;

    static bool is_close(const Vector3& a, const Vector3& b) {
        return a.distance_squared_to(b) < 1e-6f;
    }

    void NavigationSystem::reset() {
        m_agents.clear();
        m_areas.clear();
        m_obstacles.clear();
        m_since_checked = 0.0f;
        ++m_revision;
    }

    void NavigationSystem::forget_agents(const Area& area) {
        std::erase_if(m_agents, [&area](const auto& entry) { return entry.second.area == &area; });
    }

    void NavigationSystem::keep_areas(const ecs::World& world) {
        std::vector<std::unique_ptr<Area>> kept;
        world.each<const components::NavigationArea, const components::Transform>(
            [&](const ecs::Entity& entity, const components::NavigationArea& wanted, const auto&) {
                const auto center = ecs::world_position(entity);
                const auto known = std::ranges::find_if(m_areas, [&](const auto& area) {
                    return area && area->entity == entity.id() && area->made_from == wanted &&
                           is_close(area->center, center);
                });
                if (known != m_areas.end()) {
                    kept.push_back(std::move(*known));
                    return;
                }
                const Vector3 half = wanted.size * 0.5f;
                auto area = std::make_unique<Area>(Area{.entity = entity.id(), .made_from = wanted, .center = center});
                area->mesh = std::make_unique<NavMesh>(NavMeshSettings{.bounds = {center - half, center + half},
                                                                       .radius = wanted.radius,
                                                                       .height = wanted.height,
                                                                       .step_height = wanted.step_height,
                                                                       .max_slope = wanted.max_slope});
                area->is_new = true;
                kept.push_back(std::move(area));
            });
        for (const auto& area : m_areas)
            if (area)
                forget_agents(*area);
        m_areas = std::move(kept);
    }

    std::vector<AABB> NavigationSystem::changed_places(const physics::PhysicsWorld& bodies, const bool is_first) {
        std::vector<AABB> changed;
        for (auto& obstacle : m_obstacles | std::views::values)
            obstacle.was_seen = false;
        for (const auto& [body, bounds, position, rotation] : bodies.solid_bodies()) {
            const auto [known, is_new] = m_obstacles.try_emplace(body, Obstacle{bounds, position, rotation, is_first});
            auto& obstacle = known->second;
            obstacle.was_seen = true;
            if (is_new) {
                if (is_first)
                    changed.push_back(bounds);
                continue;
            }
            const bool has_moved =
                !is_close(obstacle.position, position) || std::abs(obstacle.rotation.dot(rotation)) < 0.99999f ||
                !is_close(obstacle.bounds.min, bounds.min) || !is_close(obstacle.bounds.max, bounds.max);
            if (has_moved == obstacle.is_still)
                changed.push_back(obstacle.bounds);
            obstacle = {bounds, position, rotation, !has_moved};
            if (!has_moved && !changed.empty())
                changed.push_back(bounds);
        }
        std::erase_if(m_obstacles, [&changed](const auto& entry) {
            if (entry.second.was_seen)
                return false;
            if (entry.second.is_still)
                changed.push_back(entry.second.bounds);
            return true;
        });
        return changed;
    }

    void NavigationSystem::cook(Area& area, const std::vector<std::size_t>& tiles,
                                const physics::PhysicsWorld& bodies) {
        std::vector<physics::BodyHandle> still;
        for (const auto& [body, obstacle] : m_obstacles)
            if (obstacle.is_still)
                still.push_back(body);
        std::vector<TileData> cooked(tiles.size());
        const auto cook_one = [&](const std::size_t index) {
            cooked[index] =
                area.mesh->cook_tile(tiles[index], bodies.triangles_in(area.mesh->tile_bounds(tiles[index]), still));
        };
        if (tiles.size() < TILES_WORTH_THREADS) {
            for (std::size_t i = 0; i < tiles.size(); ++i)
                cook_one(i);
        } else {
            std::atomic<std::size_t> next{0};
            const auto work = [&] {
                for (std::size_t i = next++; i < tiles.size(); i = next++)
                    cook_one(i);
            };
            std::vector<std::thread> helpers;
            for (u32 i = 1; i < std::max(std::thread::hardware_concurrency(), 2u) - 1; ++i)
                helpers.emplace_back(work);
            work();
            for (auto& helper : helpers)
                helper.join();
        }
        for (std::size_t i = 0; i < tiles.size(); ++i)
            area.mesh->set_tile(tiles[i], std::move(cooked[i]));
        ++m_revision;
    }

    void NavigationSystem::build(const ecs::World& world, const physics::PhysicsWorld& bodies) {
        reset();
        keep_areas(world);
        static_cast<void>(changed_places(bodies, true));
        for (const auto& area : m_areas) {
            std::vector<std::size_t> all(area->mesh->tile_count());
            std::iota(all.begin(), all.end(), std::size_t{0});
            cook(*area, all, bodies);
            area->is_new = false;
        }
    }

    void NavigationSystem::follow_changes(const ecs::World& world, const physics::PhysicsWorld& bodies,
                                          const f32 delta_time) {
        m_since_checked += delta_time;
        if (m_since_checked < SECONDS_BETWEEN_CHECKS)
            return;
        m_since_checked = 0.0f;
        const auto areas = m_areas.size();
        keep_areas(world);
        if (m_areas.size() != areas)
            ++m_revision;
        if (m_areas.empty())
            return;
        const auto changed = changed_places(bodies, m_obstacles.empty());
        for (const auto& area : m_areas) {
            std::vector<std::size_t> tiles;
            if (std::exchange(area->is_new, false)) {
                tiles.resize(area->mesh->tile_count());
                std::iota(tiles.begin(), tiles.end(), std::size_t{0});
            } else
                for (const auto& place : changed)
                    std::ranges::copy(area->mesh->tiles_touching(place), std::back_inserter(tiles));
            std::ranges::sort(tiles);
            tiles.erase(std::ranges::unique(tiles).begin(), tiles.end());
            if (!tiles.empty())
                cook(*area, tiles, bodies);
        }
    }

    NavigationSystem::Area* NavigationSystem::area_at(const Vector3& place) {
        const auto it =
            std::ranges::find_if(m_areas, [&place](const auto& area) { return area->mesh->contains(place); });
        return it != m_areas.end() ? it->get() : nullptr;
    }

    const NavigationSystem::Area* NavigationSystem::area_at(const Vector3& place) const {
        const auto it =
            std::ranges::find_if(m_areas, [&place](const auto& area) { return area->mesh->contains(place); });
        return it != m_areas.end() ? it->get() : nullptr;
    }

    std::vector<Vector3> NavigationSystem::find_path(const Vector3& from, const Vector3& to) const {
        const auto* area = area_at(from);
        return area ? area->mesh->find_path(from, to) : std::vector<Vector3>{};
    }

    std::optional<Vector3> NavigationSystem::closest(const Vector3& place, const f32 reach) const {
        const auto* area = area_at(place);
        return area ? area->mesh->closest(place, reach) : std::nullopt;
    }

    std::optional<Vector3> NavigationSystem::random_around(const Vector3& center, const f32 radius) const {
        const auto* area = area_at(center);
        return area ? area->mesh->random_around(center, radius) : std::nullopt;
    }

    std::vector<std::pair<Vector3, Vector3>> NavigationSystem::edges() const {
        std::vector<std::pair<Vector3, Vector3>> all;
        for (const auto& area : m_areas)
            std::ranges::copy(area->mesh->edges(), std::back_inserter(all));
        return all;
    }

    void NavigationSystem::move(const ecs::Entity& entity, Agent& agent, const f32 delta_time) {
        auto& wanted = *entity.get_mut<components::NavigationAgent>();
        const auto place = ecs::world_position(entity);
        const AgentSettings settings{.radius = wanted.radius,
                                     .height = wanted.height,
                                     .speed = wanted.speed,
                                     .acceleration = wanted.acceleration,
                                     .avoids_others = wanted.avoids_others};
        if (agent.handle == NO_AGENT) {
            agent.area = area_at(place);
            if (!agent.area)
                return;
            agent.handle = agent.area->mesh->add_agent(place, settings);
            agent.made_from = settings;
            agent.place = place;
            if (agent.handle == NO_AGENT)
                return;
        }
        auto& mesh = *agent.area->mesh;
        if (settings != agent.made_from) {
            mesh.change_agent(agent.handle, settings);
            agent.made_from = settings;
        }
        if (place.distance_squared_to(agent.place) > TELEPORT * TELEPORT) {
            mesh.remove_agent(agent.handle);
            agent = {.was_seen = true};
            return;
        }
        if (!is_close(place, agent.place))
            mesh.place_agent(agent.handle, place);
        agent.place = place;

        if (wanted.has_target && (!agent.is_going || !is_close(agent.target, wanted.target))) {
            agent.is_going = mesh.send_agent(agent.handle, wanted.target);
            agent.target = wanted.target;
            wanted.is_lost = !agent.is_going;
            wanted.has_arrived = false;
        } else if (!wanted.has_target && std::exchange(agent.is_going, false))
            mesh.stop_agent(agent.handle);
    }

    static void face(const ecs::Entity& entity, const Vector3& way, const f32 degrees) {
        const Vector3 flat{way.x, 0.0f, way.z};
        if (degrees <= 0.0f || flat.length_squared() < SLOWEST_TURN * SLOWEST_TURN)
            return;
        auto* transform = entity.get_mut<components::Transform>();
        const auto wanted = Quaternion::looking_along(flat.normalized());
        const auto parent = entity.parent();
        const auto local = parent.is_valid() ? ecs::world_rotation(parent).inverse() * wanted : wanted;
        const f32 angle = 2.0f * std::acos(std::min(std::abs(transform->rotation.dot(local)), 1.0f));
        const f32 share = angle > 1e-4f ? std::min(radians(degrees) / angle, 1.0f) : 1.0f;
        transform->rotation = transform->rotation.slerp(local, share).normalized();
    }

    void NavigationSystem::move_agents(const ecs::World& world, const f32 delta_time) {
        if (delta_time <= 0.0f)
            return;
        for (auto& agent : m_agents | std::views::values)
            agent.was_seen = false;
        std::vector<ecs::Entity> walkers;
        world.each<const components::NavigationAgent, const components::Transform>(
            [&walkers](const ecs::Entity& entity, const auto&, const auto&) { walkers.push_back(entity); });
        for (const auto& entity : walkers) {
            auto& agent = m_agents[entity.id()];
            agent.was_seen = true;
            move(entity, agent, delta_time);
        }
        std::erase_if(m_agents, [](const auto& entry) {
            const auto& agent = entry.second;
            if (!agent.was_seen && agent.handle != NO_AGENT)
                agent.area->mesh->remove_agent(agent.handle);
            return !agent.was_seen;
        });
        for (const auto& area : m_areas)
            area->mesh->update_agents(delta_time);

        for (const auto& entity : walkers) {
            auto& agent = m_agents.at(entity.id());
            auto& wanted = *entity.get_mut<components::NavigationAgent>();
            if (agent.handle == NO_AGENT) {
                wanted.is_lost = wanted.has_target;
                continue;
            }
            const auto state = agent.area->mesh->agent(agent.handle);
            const f32 left =
                Vector3{agent.target.x - state.position.x, 0.0f, agent.target.z - state.position.z}.length();
            if (agent.is_going && left <= wanted.stopping_distance) {
                agent.area->mesh->stop_agent(agent.handle);
                agent.is_going = false;
                wanted.has_target = false;
                wanted.has_arrived = true;
            }
            wanted.velocity = agent.is_going ? state.velocity : Vector3{};
            wanted.is_lost = agent.is_going && state.is_lost;
            if (auto* controller = entity.get_mut<components::CharacterController>()) {
                controller->walk = {wanted.velocity.x, 0.0f, wanted.velocity.z};
            } else if (agent.is_going) {
                const auto parent = entity.parent();
                entity.get_mut<components::Transform>()->position =
                    parent.is_valid() ? ecs::world_to_local(parent, state.position) : state.position;
                agent.place = ecs::world_position(entity);
            }
            face(entity, wanted.velocity, wanted.turn_speed * delta_time);
        }
    }
} // namespace star::navigation
