#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "core/light_aim.hpp"
#include "star/ecs/world.hpp"
#include "star/ecs/world_transform.hpp"

using namespace star;

static void check_same(const Vector3& a, const Vector3& b) {
    CHECK(a.x == Catch::Approx(b.x).margin(1e-3));
    CHECK(a.y == Catch::Approx(b.y).margin(1e-3));
    CHECK(a.z == Catch::Approx(b.z).margin(1e-3));
}

TEST_CASE("The sun is found and moved where the mouse sees it", "[editor][light]") {
    const auto view = Matrix4::look_at({3.0f, 2.0f, 5.0f}, {0.0f, 3.0f, 0.0f}, Vector3::up());
    const auto view_projection = Matrix4::perspective(radians(60.0f), 1.5f, 0.1f, 1000.0f) * view;
    for (const Vector2 place : {Vector2{0.5f, 0.5f}, Vector2{0.1f, 0.2f}, Vector2{0.9f, 0.7f}}) {
        const auto direction = editor::sky_direction_at(view_projection, place);
        const auto back = editor::place_in_view(view_projection, direction);
        REQUIRE(back);
        CHECK(back->x == Catch::Approx(place.x).margin(1e-3));
        CHECK(back->y == Catch::Approx(place.y).margin(1e-3));
        CHECK_FALSE(editor::place_in_view(view_projection, -direction));
    }
    check_same(editor::sky_direction_at(view_projection, {0.5f, 0.5f}), Vector3{-3.0f, 1.0f, -5.0f}.normalized());
}

TEST_CASE("Aiming an entity turns it, also inside a turned parent", "[editor][light]") {
    ecs::World world;
    const auto parent = world.create("Parent");
    parent.set(components::Transform{.rotation = Quaternion::from_euler(0.4f, 1.1f, 0.0f)});
    const auto lamp = world.create("Lamp");
    lamp.set(components::Transform{.position = {1.0f, 2.0f, 3.0f}});
    lamp.child_of(parent);

    const auto wanted = Vector3{0.3f, -0.8f, 0.2f}.normalized();
    editor::aim(lamp, wanted);
    check_same(ecs::world_forward(lamp), wanted);
    CHECK(lamp.get<components::Transform>()->position.y == 2.0f);
}
