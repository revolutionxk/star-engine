#include <memory>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include "core/commands/command_stack.hpp"
#include "core/commands/entity_commands.hpp"
#include "core/scene_snapshot.hpp"
#include "helpers/approx.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/physics/components/collider.hpp"
#include "star/physics/components/rigid_body.hpp"
#include "star/physics/physics_system.hpp"
#include "star/scene/scene.hpp"

using namespace star;
using namespace star::editor;
using components::Transform;

static int child_count(const flecs::entity parent) {
    int count = 0;
    parent.children([&count](const flecs::entity) { ++count; });
    return count;
}

TEST_CASE("SceneSnapshot brings every entity back under its own id", "[editor][snapshot]") {
    scene::Scene scene("Snapshot");
    const auto parent = scene.create_entity("Parent").raw();
    const auto child = scene.create_entity("Child", scene::Entity{parent}).raw();
    const auto moved = scene.create_entity("Moved").raw();
    parent.set<Transform>({.position = {1.0f, 0.0f, 0.0f}});
    child.set<Transform>({.position = {2.0f, 0.0f, 0.0f}}).set<components::Camera>({.fov_y = 70.0f});
    moved.set<Transform>({.position = {3.0f, 0.0f, 0.0f}});

    const SceneSnapshot snapshot{scene.root()};

    parent.destruct();
    moved.set<Transform>({.position = {99.0f, 0.0f, 0.0f}}).add<components::Camera>();
    for (int i = 0; i < 50; ++i)
        (void)scene.create_entity("Bullet");

    snapshot.restore();

    REQUIRE(child_count(scene.root()) == 2);
    REQUIRE(parent.is_alive());
    REQUIRE(child.is_alive());
    REQUIRE(moved.is_alive());
    CHECK(std::string{child.name().c_str()} == "Child");
    CHECK(child.parent() == parent);
    CHECK(child.get<Transform>().position.x == 2.0f);
    CHECK(child.get<components::Camera>().fov_y == 70.0f);
    CHECK(moved.get<Transform>().position.x == 3.0f);
    CHECK_FALSE(moved.has<components::Camera>());
}

TEST_CASE("SceneSnapshot recovers an entity that left the scene root", "[editor][snapshot]") {
    scene::Scene scene("Snapshot");
    const auto entity = scene.create_entity("Loose").raw();
    entity.set<Transform>({.position = {1.0f, 0.0f, 0.0f}});

    const SceneSnapshot snapshot{scene.root()};
    entity.remove(flecs::ChildOf, scene.root());
    entity.add<components::Camera>();
    snapshot.restore();

    REQUIRE(entity.is_alive());
    CHECK(entity.parent() == scene.root());
    CHECK_FALSE(entity.has<components::Camera>());
}

TEST_CASE("SceneSnapshot uses a new id when the old index was taken", "[editor][snapshot]") {
    scene::Scene scene("Snapshot");
    const auto parent = scene.create_entity("Parent").raw();
    parent.set<Transform>({.position = {1.0f, 0.0f, 0.0f}});
    const auto child = scene.create_entity("Child", scene::Entity{parent}).raw();
    child.set<Transform>({.position = {2.0f, 0.0f, 0.0f}});

    const SceneSnapshot snapshot{scene.root()};
    child.destruct();
    parent.destruct();
    const auto squatter = scene.world().native().entity("Squatter");
    REQUIRE(ecs_strip_generation(squatter.id()) == ecs_strip_generation(parent.id()));

    snapshot.restore();

    REQUIRE(squatter.is_alive());
    const auto restored = scene.find_entity("Parent").raw();
    REQUIRE(restored.is_valid());
    CHECK(restored.id() != parent.id());
    CHECK(restored.get<Transform>().position.x == 1.0f);
    REQUIRE(child_count(restored) == 1);
    CHECK(child.parent() == restored);
}

TEST_CASE("Undo still works after a play session", "[editor][snapshot]") {
    scene::Scene scene("Snapshot");
    auto& world = scene.world();
    physics::PhysicsSystem physics;
    CommandStack stack;

    auto create = std::make_unique<CreateEntityCommand>(world.native(), "Crate", scene.root(), "Create");
    const auto* created = create.get();
    stack.push(std::move(create));
    const auto crate = world.native().entity(created->created_id());
    crate.set<Transform>({.position = {0.0f, 10.0f, 0.0f}})
        .set<components::RigidBody>({.motion = physics::MotionType::Dynamic})
        .set<components::Collider>({.shape = physics::ColliderShape::Box});
    stack.push(std::make_unique<SetComponentCommand>(crate, typeid(Transform),
                                                     Transform{.position = {0.0f, 10.0f, 0.0f}},
                                                     Transform{.position = {0.0f, 20.0f, 0.0f}}, "Move"));

    for (int session = 0; session < 2; ++session) {
        const SceneSnapshot snapshot{scene.root()};
        stack.suspend();

        for (int i = 0; i < 30; ++i)
            physics.update(world, 1.0f / 60.0f);
        REQUIRE(crate.get<Transform>().position.y < 19.5f);
        stack.push(std::make_unique<DestroyEntityCommand>(crate, "Delete"));
        (void)scene.create_entity("Debris");

        physics.reset(world);
        snapshot.restore();
        stack.resume();

        REQUIRE(crate.is_alive());
        REQUIRE(crate.get<Transform>().position.y == 20.0f);
    }

    stack.undo();
    REQUIRE(crate.get<Transform>().position.y == 10.0f);
    stack.redo();
    REQUIRE(crate.get<Transform>().position.y == 20.0f);
    stack.undo();
    stack.undo();
    REQUIRE_FALSE(crate.is_alive());
    REQUIRE(child_count(scene.root()) == 0);
}
