#pragma once

#include "star/core/types.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/math/math.hpp"

namespace star::resources {
    struct Texture;
} // namespace star::resources

namespace star::components {
    struct Particles {
        enum class Shape : u8 {
            Point,
            Sphere,
            Dome,
            Cone,
            Box,
            Ring
        };

        enum class Sprite : u8 {
            Soft,
            Smoke,
            Spark,
            Ring,
            Flake,
            Star
        };

        enum class Facing : u8 {
            Camera,
            Movement,
            Ground
        };

        bool enabled{true};
        f32 rate{40.0f};
        u32 burst{0};
        f32 duration{5.0f};
        f32 delay{0.0f};
        bool loops{true};
        bool prewarms{false};
        bool removes_itself{false};

        Shape shape{Shape::Cone};
        f32 radius{0.2f};
        f32 angle{15.0f};
        Vector3 box{1.0f, 1.0f, 1.0f};
        bool from_surface{false};
        f32 scatter{0.0f};

        Vector2 life{1.0f, 2.0f};
        Vector2 speed{1.0f, 2.0f};
        Vector2 size{0.1f, 0.2f};
        Vector2 rotation{0.0f, 360.0f};
        Vector2 spin{0.0f, 0.0f};
        Vector4 first_color{1.0f, 1.0f, 1.0f, 1.0f};
        Vector4 second_color{1.0f, 1.0f, 1.0f, 1.0f};

        Curve size_over_life{};
        Curve speed_over_life{};
        Gradient color_over_life{
            {{0.0f, {1.0f, 1.0f, 1.0f, 0.0f}}, {0.15f, {1.0f, 1.0f, 1.0f, 1.0f}}, {1.0f, {1.0f, 1.0f, 1.0f, 0.0f}}}};

        f32 gravity{0.0f};
        f32 drag{0.0f};
        Vector3 wind{};
        f32 turbulence{0.0f};
        f32 turbulence_size{1.0f};
        f32 swirl{0.0f};
        f32 pull{0.0f};
        f32 inherited{0.0f};
        bool is_local{false};
        bool collides{false};
        f32 bounce{0.3f};

        Sprite sprite{Sprite::Soft};
        Handle<resources::Texture> texture{};
        u32 columns{1};
        u32 rows{1};
        f32 frames_per_second{0.0f};
        Facing facing{Facing::Camera};
        f32 stretch{0.0f};
        f32 brightness{1.0f};
        f32 glow{0.0f};
        f32 breakup{0.0f};
        f32 softness{0.3f};
        bool is_lit{false};

        u32 emitted{0};
        u32 restarts{0};
        f32 elapsed{0.0f};

        [[nodiscard]] bool is_finished() const noexcept {
            return !loops && elapsed > delay + duration + std::max(life.x, life.y);
        }
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::Particles> {
        using Particles = components::Particles;
        static constexpr std::string_view name = "Particles";
        static constexpr bool is_component = true;
        static constexpr auto fields = std::make_tuple(
            field("enabled", "Enabled", &Particles::enabled),
            field("rate", "Rate", &Particles::rate) | attr::Group{"Emission"} | attr::Speed{0.5f} |
                attr::Range{0.0f, 20000.0f} | attr::Tooltip{"Particles in each second"},
            field("burst", "Burst", &Particles::burst) | attr::Speed{0.5f} |
                attr::Tooltip{"Particles that come out together at the start of each turn"},
            field("duration", "Duration", &Particles::duration) | attr::Speed{0.05f} | attr::Range{0.05f, 600.0f} |
                attr::Tooltip{"Seconds of each turn"},
            field("delay", "Delay", &Particles::delay) | attr::Speed{0.02f} | attr::Range{0.0f, 60.0f} |
                attr::Tooltip{"Seconds before the first particle"},
            field("loops", "Loops", &Particles::loops),
            field("prewarms", "Starts full", &Particles::prewarms) |
                attr::Tooltip{"As if it had been going for a while, such as rain"},
            field("removes_itself", "Removes itself", &Particles::removes_itself) |
                attr::Tooltip{"The entity goes away in the game after the last particle of it and of what is inside"},

            field("shape", "Shape", &Particles::shape) | attr::Group{"Shape"} |
                attr::EnumOptions("Point", "Sphere", "Dome", "Cone", "Box", "Ring") |
                attr::Tooltip{"Where particles are born. They leave upwards, or outwards from a sphere and a ring"},
            field("radius", "Radius", &Particles::radius) | attr::Speed{0.01f} | attr::Range{0.0f, 1000.0f},
            field("angle", "Angle", &Particles::angle) | attr::Speed{0.25f} | attr::Range{0.0f, 89.0f},
            field("box", "Box size", &Particles::box) | attr::Speed{0.02f},
            field("from_surface", "From the surface", &Particles::from_surface) |
                attr::Tooltip{"Only from the outside of the shape"},
            field("scatter", "Scatter", &Particles::scatter) | attr::Speed{0.01f} | attr::Range{0.0f, 1.0f} |
                attr::Tooltip{"How much of the direction is by chance"},

            field("life", "Life", &Particles::life) | attr::Group{"At birth"} | attr::Between{} | attr::Speed{0.02f} |
                attr::Tooltip{"Seconds. Each particle takes a value between the two"},
            field("speed", "Speed", &Particles::speed) | attr::Between{} | attr::Speed{0.05f},
            field("size", "Size", &Particles::size) | attr::Between{} | attr::Speed{0.005f} |
                attr::Tooltip{"In meters"},
            field("rotation", "Rotation", &Particles::rotation) | attr::Between{} | attr::Speed{1.0f} |
                attr::Tooltip{"In degrees"},
            field("spin", "Spin", &Particles::spin) | attr::Between{} | attr::Speed{1.0f} |
                attr::Tooltip{"Degrees per second"},
            field("first_color", "Color", &Particles::first_color) | attr::Color{},
            field("second_color", "Other color", &Particles::second_color) | attr::Color{} |
                attr::Tooltip{"Each particle takes a color between the two"},

            field("size_over_life", "Size", &Particles::size_over_life) | attr::Group{"Over life"},
            field("speed_over_life", "Speed", &Particles::speed_over_life),
            field("color_over_life", "Color", &Particles::color_over_life),

            field("gravity", "Gravity", &Particles::gravity) | attr::Group{"Movement"} | attr::Speed{0.01f} |
                attr::Range{-5.0f, 5.0f} | attr::Tooltip{"1 falls like everything else. Below 0 it rises"},
            field("drag", "Drag", &Particles::drag) | attr::Speed{0.01f} | attr::Range{0.0f, 20.0f} |
                attr::Tooltip{"How fast the air stops it, or takes it along with the wind"},
            field("wind", "Wind", &Particles::wind) | attr::Speed{0.05f} |
                attr::Tooltip{"Meters per second. It needs some drag"},
            field("turbulence", "Turbulence", &Particles::turbulence) | attr::Speed{0.02f} | attr::Range{0.0f, 50.0f},
            field("turbulence_size", "Turbulence size", &Particles::turbulence_size) | attr::Speed{0.01f} |
                attr::Range{0.05f, 100.0f} | attr::Tooltip{"Meters of each whirl"},
            field("swirl", "Swirl", &Particles::swirl) | attr::Speed{0.02f} | attr::Range{-50.0f, 50.0f} |
                attr::Tooltip{"Turns around the vertical of the entity"},
            field("pull", "Pull", &Particles::pull) | attr::Speed{0.02f} | attr::Range{-50.0f, 50.0f} |
                attr::Tooltip{"Towards the center of the entity. Below 0 it pushes away"},
            field("inherited", "Carried speed", &Particles::inherited) | attr::Speed{0.01f} | attr::Range{-1.0f, 1.0f} |
                attr::Tooltip{"Share of the speed of the entity that particles keep"},
            field("is_local", "Moves along", &Particles::is_local) |
                attr::Tooltip{"Particles follow the entity after they are born"},
            field("collides", "Collides", &Particles::collides) |
                attr::Tooltip{"With what the camera sees. It costs little, even with thousands"},
            field("bounce", "Bounce", &Particles::bounce) | attr::EnabledBy{"collides"} | attr::Speed{0.01f} |
                attr::Range{0.0f, 1.0f},

            field("sprite", "Sprite", &Particles::sprite) | attr::Group{"Look"} |
                attr::EnumOptions("Soft", "Smoke", "Spark", "Ring", "Flake", "Star") |
                attr::Tooltip{"Drawn by the engine. A texture takes its place"},
            field("columns", "Columns", &Particles::columns) | attr::Speed{0.05f} |
                attr::Tooltip{"Of the pictures in the texture"},
            field("rows", "Rows", &Particles::rows) | attr::Speed{0.05f},
            field("frames_per_second", "Frames per second", &Particles::frames_per_second) | attr::Speed{0.1f} |
                attr::Range{0.0f, 120.0f} | attr::Tooltip{"0 shows all the pictures once during the life"},
            field("facing", "Faces", &Particles::facing) | attr::EnumOptions("Camera", "Movement", "Ground"),
            field("stretch", "Stretch", &Particles::stretch) | attr::Speed{0.005f} | attr::Range{0.0f, 5.0f} |
                attr::Tooltip{"Longer when faster, in seconds of movement"},
            field("brightness", "Brightness", &Particles::brightness) | attr::Speed{0.05f} |
                attr::Range{0.0f, 1000.0f} | attr::Tooltip{"Above 1 it glows through bloom"},
            field("glow", "Adds light", &Particles::glow) | attr::Speed{0.01f} | attr::Range{0.0f, 1.0f} |
                attr::Tooltip{"0 covers what is behind, like smoke. 1 only adds light, like fire"},
            field("breakup", "Breaks up", &Particles::breakup) | attr::Speed{0.01f} | attr::Range{0.0f, 1.0f} |
                attr::Tooltip{"Holes open in the particle as it ages"},
            field("softness", "Softness", &Particles::softness) | attr::Speed{0.01f} | attr::Range{0.0f, 10.0f} |
                attr::Tooltip{"Meters where it fades before touching a surface"},
            field("is_lit", "Lit", &Particles::is_lit) | attr::Tooltip{"The lights of the scene reach it"},

            field("emitted", "Emitted", &Particles::emitted) | attr::GameOnly{} | attr::Transient{},
            field("restarts", "Restarts", &Particles::restarts) | attr::GameOnly{} | attr::Transient{},
            field("elapsed", "Elapsed", &Particles::elapsed) | attr::GameOnly{} | attr::Transient{} |
                attr::Tooltip{"Seconds since it started"});
    };
} // namespace star

namespace star::components {
    [[nodiscard]] nlohmann::json to_json(const Particles& value, const ecs::WriteContext& context);
    void from_json(const nlohmann::json& j, Particles& value, ecs::ReadContext& context);
} // namespace star::components

STAR_REGISTER_COMPONENT(star::components::Particles);
