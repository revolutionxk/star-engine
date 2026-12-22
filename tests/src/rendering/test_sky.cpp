#include <algorithm>

#include <catch2/catch_test_macros.hpp>

#include "helpers/approx.hpp"
#include "helpers/scene_builder.hpp"
#include "star/rendering/sky/air.hpp"
#include "star/rendering/sky/sun.hpp"

using namespace star;
using rendering::Air;

static rendering::RenderScene sky_with_sun_at(const f32 elevation_deg) {
    auto scene = test::empty_scene();
    scene.atmosphere = rendering::AtmosphereSnapshot{};
    const f32 angle = radians(elevation_deg);
    scene.lights.push_back({.type = rendering::LightSnapshot::Type::Directional,
                            .direction = -Vector3{0.0f, std::sin(angle), std::cos(angle)},
                            .intensity = 2.0f,
                            .cast_shadows = true});
    rendering::light_from_sky(scene);
    return scene;
}

TEST_CASE("Sunlight loses more blue than red, and more of both near the horizon", "[rendering][sky]") {
    const auto air = Air::with_turbidity(2.0f);
    const auto noon = air.light_reaching_ground(1.0f);
    const auto evening = air.light_reaching_ground(0.05f);

    CHECK(noon.x > 0.9f);
    CHECK(noon.x > noon.y);
    CHECK(noon.y > noon.z);
    CHECK(evening.x < noon.x);
    CHECK(evening.z < 0.05f);
    CHECK(evening.x > 5.0f * evening.z);
}

TEST_CASE("Haze takes light away and the horizon hides the sun", "[rendering][sky]") {
    CHECK(Air::with_turbidity(6.0f).light_reaching_ground(0.5f).x <
          Air::with_turbidity(1.0f).light_reaching_ground(0.5f).x);

    const auto air = Air::with_turbidity(2.0f);
    CHECK(air.light_reaching_ground(-0.01f) == Vector3{});
    CHECK(air.light_reaching_ground(0.0f).x < air.light_reaching_ground(0.01f).x);
    CHECK(air.light_reaching_ground(0.0f).x > 0.0f);
}

TEST_CASE("The first directional light is the sun of the sky", "[rendering][sky]") {
    const auto scene = sky_with_sun_at(40.0f);
    const auto& sky = *scene.atmosphere;
    const auto& sun = scene.lights.front();

    CHECK(sky.sun_direction.y == test::approx(std::sin(radians(40.0f))));
    CHECK(sky.sun_light == Vector3{2.0f, 2.0f, 2.0f});
    CHECK(sky.night == 0.0f);
    CHECK(sun.direction == -sky.sun_direction);
    CHECK(sun.color.x * sun.intensity < 2.0f);
    CHECK(sun.color.x > sun.color.z);
    CHECK(sun.cast_shadows);
}

TEST_CASE("At night the moon lights the scene from the other side", "[rendering][sky]") {
    const auto scene = sky_with_sun_at(-40.0f);
    const auto& moon = scene.lights.front();

    CHECK(scene.atmosphere->night == 1.0f);
    CHECK(moon.direction.y < 0.0f);
    CHECK(moon.direction == scene.atmosphere->sun_direction);
    CHECK(moon.color.z > moon.color.x);
    CHECK(moon.color.z > 0.0f);
    CHECK(moon.color.z < 0.1f);
}

TEST_CASE("The light fades through sunset without a jump", "[rendering][sky]") {
    f32 previous = sky_with_sun_at(1.0f).lights.front().color.x;
    for (f32 elevation = 0.98f; elevation > -1.0f; elevation -= 0.02f) {
        const f32 current = sky_with_sun_at(elevation).lights.front().color.x;
        INFO("sun at " << elevation << " degrees");
        CHECK(std::abs(current - previous) < 0.05f);
        previous = current;
    }
}

TEST_CASE("A sky without a directional light still gets a sun", "[rendering][sky]") {
    auto scene = test::empty_scene();
    scene.atmosphere = rendering::AtmosphereSnapshot{};
    scene.lights.push_back({.type = rendering::LightSnapshot::Type::Point});
    rendering::light_from_sky(scene);

    REQUIRE(scene.lights.size() == 2);
    CHECK(scene.lights.back().type == rendering::LightSnapshot::Type::Directional);
    CHECK(scene.lights.back().direction.y < 0.0f);
    CHECK(scene.atmosphere->sun_direction.y > 0.0f);
}

TEST_CASE("Without a sky the lights stay as they are", "[rendering][sky]") {
    auto scene = test::empty_scene();
    test::add_sun(scene);
    const auto before = scene.lights.front();
    rendering::light_from_sky(scene);

    REQUIRE(scene.lights.size() == 1);
    CHECK(scene.lights.front().direction == before.direction);
    CHECK(scene.lights.front().color == before.color);
}
