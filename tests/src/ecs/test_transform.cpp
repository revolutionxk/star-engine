#include <catch2/catch_test_macros.hpp>

#include "helpers/approx.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/ecs/world.hpp"
#include "star/ecs/world_transform.hpp"

using namespace star;
using components::Transform;

static void check_same_matrix(const Matrix4& actual, const Matrix4& expected) {
    for (int i = 0; i < 16; ++i) {
        INFO("element " << i);
        CHECK(actual.m[i] == test::approx(expected.m[i], 1e-3f));
    }
}

TEST_CASE("Transform::from_matrix recovers position, rotation and scale", "[ecs][transform]") {
    const Transform original{.position = {1.0f, -2.0f, 3.0f},
                             .rotation = Quaternion::from_euler(0.3f, 0.5f, 0.7f).normalized(),
                             .scale = {2.0f, 0.5f, 3.0f}};

    const Transform recovered = Transform::from_matrix(original.to_matrix());

    CHECK(recovered.position.x == test::approx(1.0f));
    CHECK(recovered.scale.x == test::approx(2.0f));
    CHECK(recovered.scale.y == test::approx(0.5f));
    CHECK(recovered.scale.z == test::approx(3.0f));
    check_same_matrix(recovered.to_matrix(), original.to_matrix());
}

TEST_CASE("Transform::from_matrix keeps a mirrored matrix mirrored", "[ecs][transform]") {
    const Transform original{.position = {4.0f, 0.0f, 0.0f},
                             .rotation = Quaternion::from_euler(0.2f, 0.9f, 0.1f).normalized(),
                             .scale = {1.0f, -2.0f, 1.5f}};

    check_same_matrix(Transform::from_matrix(original.to_matrix()).to_matrix(), original.to_matrix());
}

TEST_CASE("local_transform places a parented entity at a world matrix", "[ecs][transform]") {
    ecs::World world;
    const auto grandparent =
        world.create().set<Transform>({.position = {10.0f, 0.0f, 0.0f},
                                       .rotation = Quaternion::from_euler(0.0f, math::Constantsf::half_pi, 0.0f),
                                       .scale = {2.0f, 2.0f, 2.0f}});
    const auto folder = world.create().child_of(grandparent);
    const auto child = world.create().child_of(folder).set<Transform>({.position = {1.0f, 0.0f, 0.0f}});

    const Transform target{.position = {5.0f, 6.0f, 7.0f},
                           .rotation = Quaternion::from_euler(0.4f, 0.0f, 0.0f),
                           .scale = {3.0f, 3.0f, 3.0f}};
    child.set<Transform>(ecs::local_transform(child, target.to_matrix()));

    check_same_matrix(ecs::world_matrix(child), target.to_matrix());
}

TEST_CASE("local_transform leaves an untouched child where it was", "[ecs][transform]") {
    ecs::World world;
    const auto parent =
        world.create().set<Transform>({.position = {0.0f, 8.0f, 0.0f}, .scale = {0.001f, 0.001f, 0.001f}});
    const auto child = world.create().child_of(parent).set<Transform>({.position = {250.0f, 0.0f, -40.0f}});

    const Transform local = ecs::local_transform(child, ecs::world_matrix(child));

    CHECK(local.position.x == test::approx(250.0f, 0.05f));
    CHECK(local.position.y == test::approx(0.0f, 0.05f));
    CHECK(local.position.z == test::approx(-40.0f, 0.05f));
    CHECK(local.scale.x == test::approx(1.0f, 1e-3f));
}
