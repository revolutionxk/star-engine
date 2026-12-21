#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "star/ecs/components/transform.hpp"
#include "star/ecs/world.hpp"
#include "star/physics/components/collider.hpp"
#include "star/physics/components/rigid_body.hpp"
#include "star/physics/physics_system.hpp"

using namespace star;

TEST_CASE("A dynamic body falls under gravity and syncs back to its Transform", "[physics][system]") {
    ecs::World world;
    physics::PhysicsSystem physics;

    const auto entity = world.native()
                            .entity()
                            .set<components::Transform>({.position = {0.0f, 10.0f, 0.0f}})
                            .set<components::RigidBody>({.motion = physics::MotionType::Dynamic})
                            .set<components::Collider>({.shape = physics::ColliderShape::Box});

    const f32 start_y = entity.try_get<components::Transform>()->position.y;

    for (int i = 0; i < 60; ++i) {
        physics.update(world, 1.0f / 60.0f);
    }

    const f32 end_y = entity.try_get<components::Transform>()->position.y;
    REQUIRE(end_y < start_y - 1.0f);
}

TEST_CASE("A static body stays put", "[physics][system]") {
    ecs::World world;
    physics::PhysicsSystem physics;

    const auto entity = world.native()
                            .entity()
                            .set<components::Transform>({.position = {0.0f, 3.0f, 0.0f}})
                            .set<components::RigidBody>({.motion = physics::MotionType::Static})
                            .set<components::Collider>({.shape = physics::ColliderShape::Box});

    for (int i = 0; i < 30; ++i) {
        physics.update(world, 1.0f / 60.0f);
    }

    REQUIRE(entity.try_get<components::Transform>()->position.y == 3.0f);
}

static void simulate(physics::PhysicsSystem& physics, ecs::World& world, const int steps) {
    for (int i = 0; i < steps; ++i)
        physics.update(world, 1.0f / 60.0f);
}

static flecs::entity spawn_platform(ecs::World& world, const Vector3& position) {
    return world.native()
        .entity()
        .set<components::Transform>({.position = position})
        .set<components::RigidBody>({.motion = physics::MotionType::Static})
        .set<components::Collider>({.shape = physics::ColliderShape::Box, .half_extents = {5.0f, 0.5f, 5.0f}});
}

static flecs::entity spawn_crate(ecs::World& world, const Vector3& position) {
    return world.native()
        .entity()
        .set<components::Transform>({.position = position})
        .set<components::RigidBody>({.motion = physics::MotionType::Dynamic})
        .set<components::Collider>({.shape = physics::ColliderShape::Box});
}

static f32 height(const flecs::entity entity) {
    return entity.try_get<components::Transform>()->position.y;
}

TEST_CASE("Destroying an entity takes its body out of the simulation", "[physics][system]") {
    ecs::World world;
    physics::PhysicsSystem physics;
    const auto platform = spawn_platform(world, {0.0f, 0.0f, 0.0f});
    const auto crate = spawn_crate(world, {0.0f, 1.0f, 0.0f});

    simulate(physics, world, 30);
    REQUIRE(height(crate) == Catch::Approx(1.0f).margin(0.05));

    platform.destruct();
    simulate(physics, world, 60);
    CHECK(height(crate) < -1.0f);
}

TEST_CASE("Removing a Collider takes the body out of the simulation", "[physics][system]") {
    ecs::World world;
    physics::PhysicsSystem physics;
    const auto platform = spawn_platform(world, {0.0f, 0.0f, 0.0f});
    const auto crate = spawn_crate(world, {0.0f, 1.0f, 0.0f});

    simulate(physics, world, 30);
    platform.remove<components::Collider>();
    simulate(physics, world, 60);
    CHECK(height(crate) < -1.0f);
}

TEST_CASE("Removing a Transform takes the body out of the simulation", "[physics][system]") {
    ecs::World world;
    physics::PhysicsSystem physics;
    const auto platform = spawn_platform(world, {0.0f, 0.0f, 0.0f});
    const auto crate = spawn_crate(world, {0.0f, 1.0f, 0.0f});

    simulate(physics, world, 30);
    platform.remove<components::Transform>();
    simulate(physics, world, 60);
    CHECK(height(crate) < -1.0f);
}

TEST_CASE("reset clears bodies whose entities are already gone", "[physics][system]") {
    ecs::World world;
    physics::PhysicsSystem physics;
    const auto platform = spawn_platform(world, {0.0f, 0.0f, 0.0f});
    simulate(physics, world, 1);

    platform.destruct();
    physics.reset(world);

    const auto crate = spawn_crate(world, {0.0f, 1.0f, 0.0f});
    simulate(physics, world, 60);
    CHECK(height(crate) < -1.0f);
}

TEST_CASE("A RigidBody restored with an old body handle is simulated again", "[physics][system]") {
    ecs::World world;
    physics::PhysicsSystem physics;
    const auto original = spawn_crate(world, {0.0f, 10.0f, 0.0f});
    simulate(physics, world, 1);

    const auto saved = *original.try_get<components::RigidBody>();
    const auto copy = spawn_crate(world, {20.0f, 10.0f, 0.0f});
    copy.set<components::RigidBody>(saved);

    simulate(physics, world, 60);
    CHECK(height(copy) < 9.0f);
    CHECK(copy.try_get<components::Transform>()->position.x == Catch::Approx(20.0f));
}

TEST_CASE("A parented body is simulated in world space", "[physics][system]") {
    ecs::World world;
    physics::PhysicsSystem physics;

    const auto parent = world.native().entity().set<components::Transform>({
        .position = {100.0f, 10.0f, 0.0f},
        .rotation = Quaternion::from_euler(0.0f, radians(90.0f), 0.0f),
        .scale = {2.0f, 2.0f, 2.0f},
    });
    const auto child = spawn_crate(world, {3.0f, 1.0f, 0.0f}).child_of(parent);
    const auto twin = spawn_crate(world, {-100.0f, 12.0f, 0.0f});
    spawn_platform(world, {100.0f, 8.0f, -6.0f});

    simulate(physics, world, 20);
    CHECK(10.0f + 2.0f * height(child) == Catch::Approx(height(twin)).margin(0.01));
    CHECK(child.try_get<components::Transform>()->position.x == Catch::Approx(3.0f).margin(0.01));

    simulate(physics, world, 100);
    CHECK(10.0f + 2.0f * height(child) == Catch::Approx(9.0f).margin(0.05));
}

TEST_CASE("A chain of parented dynamic bodies falls together", "[physics][system]") {
    ecs::World world;
    physics::PhysicsSystem physics;

    const auto twin = spawn_crate(world, {-50.0f, 100.0f, 0.0f});
    const auto top = spawn_crate(world, {0.0f, 100.0f, 0.0f});
    const auto middle = spawn_crate(world, {5.0f, 0.0f, 0.0f}).child_of(top);
    const auto bottom = spawn_crate(world, {5.0f, 0.0f, 0.0f}).child_of(middle);

    simulate(physics, world, 60);
    CHECK(height(top) == Catch::Approx(height(twin)).margin(0.01));
    CHECK(height(middle) == Catch::Approx(0.0f).margin(0.01));
    CHECK(height(bottom) == Catch::Approx(0.0f).margin(0.01));
}

TEST_CASE("A static body follows its parent", "[physics][system]") {
    ecs::World world;
    physics::PhysicsSystem physics;

    const auto lift = world.native().entity().set<components::Transform>({});
    spawn_platform(world, {0.0f, 0.0f, 0.0f}).child_of(lift);
    const auto crate = spawn_crate(world, {0.0f, 1.0f, 0.0f});
    simulate(physics, world, 30);

    lift.set<components::Transform>({.position = {0.0f, -5.0f, 0.0f}});
    simulate(physics, world, 120);
    CHECK(height(crate) == Catch::Approx(-4.0f).margin(0.05));
}
