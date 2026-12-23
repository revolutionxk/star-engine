#include "star/scene/scattering.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

#include "ground_growth.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/ecs/world.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/physics/body_shape.hpp"
#include "star/physics/components/collider.hpp"
#include "star/rendering/components/material_instance.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/collision_meshes.hpp"
#include "star/scene/prefab_library.hpp"

namespace star::scene {
    constexpr f32 AREA = 1000.0f;
    constexpr f32 MOST_THINGS = 60000.0f;
    constexpr u32 STROKE_CALLS = 8;

    class Dice {
      public:
        Dice(const u32 seed, const u32 number) : m_state(number * 0x9E3779B1u ^ seed * 0x85EBCA77u) {}

        f32 roll() {
            m_state += 0x6D2B79F5u;
            u32 mixed = m_state;
            mixed = (mixed ^ mixed >> 15) * (mixed | 1u);
            mixed ^= mixed + (mixed ^ mixed >> 7) * (mixed | 61u);
            return static_cast<f32>((mixed ^ mixed >> 14) >> 8) / 16777216.0f;
        }

      private:
        u32 m_state;
    };

    class Neighbours {
      public:
        explicit Neighbours(const f32 spacing) : m_spacing(spacing) {}

        bool take(const Vector2& place) {
            if (m_spacing <= 0.0f)
                return true;
            const auto column = static_cast<i32>(std::floor(place.x / m_spacing));
            const auto row = static_cast<i32>(std::floor(place.y / m_spacing));
            for (i32 z = row - 1; z <= row + 1; ++z)
                for (i32 x = column - 1; x <= column + 1; ++x) {
                    const auto [begin, end] = m_taken.equal_range(key(x, z));
                    if (std::any_of(begin, end,
                                    [&](const auto& other) { return (other.second - place).length() < m_spacing; }))
                        return false;
                }
            m_taken.emplace(key(column, row), place);
            return true;
        }

      private:
        static u64 key(const i32 x, const i32 z) {
            return static_cast<u64>(static_cast<u32>(x)) << 32 | static_cast<u32>(z);
        }

        f32 m_spacing;
        std::unordered_multimap<u64, Vector2> m_taken;
    };

    static Quaternion leaning(const Vector3& normal, const f32 share) {
        const Vector3 up = Vector3::up();
        const Vector3 axis = up.cross(normal);
        const f32 sine = axis.length();
        if (sine < 1e-4f || share <= 0.0f)
            return Quaternion::identity();
        return {axis / sine, std::atan2(sine, up.dot(normal)) * share};
    }

    static std::vector<Matrix4> places_on(const resources::Terrain& terrain, const components::Terrain& land,
                                          const components::Scatter& scatter, const Vector3& offset) {
        const f32 wanted = scatter.amount / AREA * land.size * land.size;
        const auto count = static_cast<u32>(std::clamp(wanted, 0.0f, MOST_THINGS));
        const GroundGrowth growth{terrain, land, scatter.grows_on, scatter.steepest};
        const resources::TerrainPlace ground{terrain, {}, land.size, land.height};
        const f32 half = land.size * 0.5f;
        const f32 stir = land.size / std::sqrt(std::max(static_cast<f32>(count), 1.0f));
        Neighbours neighbours{scatter.spacing};
        std::vector<Matrix4> places;
        for (u32 i = 0; i < count; ++i) {
            Dice dice{scatter.seed, i};
            const auto number = static_cast<f64>(i) + scatter.seed * 101.0;
            const auto along = [&](const f64 step) {
                const auto share = static_cast<f32>(std::fmod(0.5 + number * step, 1.0));
                return share * land.size - half + (dice.roll() - 0.5f) * stir;
            };
            const f32 x = along(0.7548776662466927);
            const f32 z = along(0.5698402909980532);
            const f32 luck = dice.roll();
            const f32 turn = scatter.turns ? radians(dice.roll() * 360.0f) : 0.0f;
            const f32 size = std::lerp(scatter.sizes.x, scatter.sizes.y, dice.roll());

            const auto surface = ground.surface_under({x, 0.0f, z});
            if (!surface || surface->y < scatter.heights.x || surface->y > scatter.heights.y || size <= 0.0f)
                continue;
            const auto sample = ground.sample_under({x, 0.0f, z});
            if (growth.at(static_cast<u32>(std::lround(sample.x)), static_cast<u32>(std::lround(sample.y))) <= luck ||
                !neighbours.take({x, z}))
                continue;
            const auto lean = leaning(ground.normal_under(*surface), scatter.follows_slope);
            const auto rotation = lean * Quaternion{Vector3::up(), turn};
            const Vector3 place = *surface - offset - Vector3{0.0f, scatter.sinks * size, 0.0f};
            places.push_back(Matrix4::translate(place) * Matrix4::from_quaternion(rotation) *
                             Matrix4::scale({size, size, size}));
        }
        return places;
    }

    static void add_parts(const ecs::Entity& entity, const Matrix4& place, ScatteredThings& things) {
        const auto* renderer = entity.get<components::MeshRenderer>();
        if (renderer && renderer->visible && renderer->mesh.is_valid()) {
            const auto* instance = entity.get<components::MaterialInstance>();
            things.parts.push_back(
                {.mesh = renderer->mesh,
                 .material = instance && instance->material.is_valid() ? instance->material : renderer->material,
                 .place = place,
                 .cast_shadow = renderer->cast_shadow,
                 .receive_shadow = renderer->receive_shadow});
        }
        for (const auto& child : entity.children()) {
            const auto* transform = child.get<components::Transform>();
            add_parts(child, transform ? place * transform->to_matrix() : place, things);
        }
    }

    static void add_colliders(const ecs::Entity& entity, const ecs::Entity& root,
                              std::vector<physics::ColliderDesc>& found) {
        if (const auto* collider = entity.get<components::Collider>(); collider && !collider->is_trigger)
            physics::describe_collider(entity, root, &meshes_shown_by, found);
        for (const auto& child : entity.children())
            add_colliders(child, root, found);
    }

    static std::vector<physics::ColliderDesc> colliders_at(const std::vector<Matrix4>& places,
                                                           const std::vector<physics::ColliderDesc>& each) {
        std::vector<physics::ColliderDesc> all;
        all.reserve(places.size() * each.size());
        for (const auto& place : places) {
            const auto [position, rotation, scale] = place.decompose();
            for (auto collider : each) {
                collider.half_extents = collider.half_extents * scale.x;
                collider.radius *= scale.x;
                collider.half_height *= scale.x;
                collider.mesh_scale = collider.mesh_scale * scale.x;
                collider.position = place.transform_point(collider.position);
                collider.rotation = rotation * collider.rotation;
                all.push_back(collider);
            }
        }
        return all;
    }

    ecs::Entity terrain_of(const ecs::Entity& entity) {
        for (auto step = entity; step.is_valid(); step = step.parent())
            if (step.has<components::Terrain>())
                return step;
        const auto only = entity.native().world().query<const components::Terrain>().first();
        return only.is_valid() ? ecs::Entity{only} : ecs::Entity{};
    }

    std::shared_ptr<const ScatteredThings> Scattering::things_of(const ecs::Entity& entity,
                                                                 const resources::ResourceManager& resources,
                                                                 PrefabLibrary& prefabs) {
        const auto& scatter = *entity.get<components::Scatter>();
        const auto owner = terrain_of(entity);
        const auto* land = owner.is_valid() ? owner.get<components::Terrain>() : nullptr;
        const auto* terrain = land ? resources.get(land->terrain) : nullptr;
        if (!scatter.enabled || scatter.object.prefab.is_empty() || !terrain || terrain->side < 2)
            return nullptr;
        const auto prefab = prefabs.find(scatter.object.prefab);
        if (!prefab)
            return nullptr;

        const Origin origin{.scatter = scatter,
                            .prefab = *prefab,
                            .terrain = land->terrain,
                            .revision = terrain->revision,
                            .offset = ecs::world_position(entity) - ecs::world_position(owner),
                            .size = land->size,
                            .height = land->height,
                            .cliffs_from = land->cliffs_from};
        auto& known = m_known[entity.id()];
        ++known.age;
        if (known.things && (known.origin == origin || known.age < STROKE_CALLS))
            return known.things;

        auto things = std::make_shared<ScatteredThings>();
        things->places = places_on(*terrain, *land, scatter, origin.offset);
        const auto* root = prefab->get<components::Transform>();
        add_parts(*prefab,
                  root ? Matrix4::from_quaternion(root->rotation) * Matrix4::scale(root->scale) : Matrix4::identity(),
                  *things);
        if (scatter.collides) {
            std::vector<physics::ColliderDesc> each;
            add_colliders(*prefab, *prefab, each);
            things->colliders =
                std::make_shared<const std::vector<physics::ColliderDesc>>(colliders_at(things->places, each));
        }
        known = {.origin = origin, .things = std::move(things)};
        return known.things;
    }

    void Scattering::forget_dead(const ecs::World& world) {
        std::erase_if(m_known, [&world](const auto& entry) {
            return !world.is_alive(entry.first) || !world.entity(entry.first).template has<components::Scatter>();
        });
    }
} // namespace star::scene
