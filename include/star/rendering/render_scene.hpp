#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/math/math.hpp"
#include "star/physics/components/water.hpp"
#include "star/rendering/components/clouds.hpp"
#include "star/rendering/components/decal.hpp"
#include "star/rendering/components/image_zone.hpp"
#include "star/rendering/components/particles.hpp"
#include "star/rendering/material_property.hpp"
#include "star/rendering/render_settings.hpp"

namespace star::graphics {
    struct Texture;
} // namespace star::graphics

namespace star::resources {
    struct Mesh;
    struct Material;
} // namespace star::resources

namespace star::rendering {

    struct CameraSnapshot {
        f32 fov_y{45.0f};
        f32 near_plane{0.1f};
        f32 far_plane{1000.0f};
        f32 aspect_ratio{16.0f / 9.0f};
        Vector3 position{};
        Quaternion rotation{0.f, 0.f, 0.f, 1.f};
        Vector3 scale{1.f, 1.f, 1.f};
        bool has_depth_of_field{false};
        f32 focus_distance{4.0f};
        f32 aperture{1.4f};
        f32 motion_blur{0.0f};
    };

    struct LightSnapshot {
        enum class Type : u8 {
            Directional,
            Point,
            Spot,
            Area
        };

        Type type{Type::Directional};
        Vector3 position{0.f, 0.f, 0.f};
        Vector3 direction{0.f, -1.f, 0.f};
        Color4 color{1.f, 1.f, 1.f, 1.f};
        f32 intensity{1.0f};
        f32 ambient_intensity{0.0f};
        f32 range{10.0f};
        f32 inner_cone_angle_deg{30.0f};
        f32 outer_cone_angle_deg{45.0f};
        Vector3 right{1.0f, 0.0f, 0.0f};
        f32 width{1.0f};
        f32 height{1.0f};
        bool cast_shadows{false};
    };

    struct AtmosphereSnapshot {
        f32 turbidity{2.0f};
        Color3 ground_color{0.15f, 0.15f, 0.15f};
        f32 sun_size{0.53f};
        f32 stars{1.0f};
        Vector3 sun_direction{0.0f, 1.0f, 0.0f};
        Color3 sun_light{1.0f, 1.0f, 1.0f};
        Color3 moon_light{};
        f32 night{0.0f};
    };

    struct FogSnapshot {
        f32 density{0.02f};
        Color3 color{1.0f, 1.0f, 1.0f};
        f32 scattering{0.6f};
        f32 base_height{0.0f};
        f32 thinning{0.08f};
        f32 ambient{1.0f};
        f32 distance{120.0f};
    };

    struct ReflectionProbeSnapshot {
        Vector3 eye;
        Vector3 low;
        Vector3 high;
        f32 fade{0.5f};
        f32 brightness{1.0f};
    };

    struct LightVolumeSnapshot {
        Vector3 center{0.0f, 0.0f, 0.0f};
        Vector3 size{12.0f, 6.0f, 12.0f};
        f32 spacing{1.5f};
        f32 brightness{1.0f};
    };

    struct RenderableSnapshot {
        Matrix4 model_matrix{Matrix4::identity()};
        Vector3 world_position{};
        Handle<resources::Mesh> mesh{};
        Handle<resources::Material> material{};
        std::vector<MaterialProperty> parameters{};
        u64 entity_id{0};
        u32 layer{0};
        bool is_transparent{false};
        bool cast_shadow{true};
        bool receive_shadow{true};
        bool receives_decals{true};
        bool has_bounds{false};
        AABB bounds{};
        u32 first_joint{0};
        u32 joint_count{0};
        u32 first_offset{0};
        u32 offset_count{0};
        bool can_deform{false};

        [[nodiscard]] bool is_deformed() const noexcept {
            return joint_count > 0 || offset_count > 0;
        }
    };

    struct GrassCell {
        f32 low{0.0f};
        f32 high{0.0f};
        bool is_bare{true};
    };

    struct GrassSnapshot {
        u64 entity_id{0};
        Vector3 corner;
        f32 cell{8.0f};
        u32 across{0};
        std::shared_ptr<const std::vector<GrassCell>> cells;
        Handle<resources::Mesh> mesh{};
        Handle<resources::Material> material{};
        f32 blade{0.5f};
        f32 reach{70.0f};
        bool cast_shadow{false};
    };

    struct GrassPusher {
        Vector3 foot;
        f32 radius{0.5f};
    };

    struct ScatterSnapshot {
        u64 entity_id{0};
        Vector3 origin;
        std::shared_ptr<const std::vector<Matrix4>> places;
        Handle<resources::Mesh> mesh{};
        Handle<resources::Material> material{};
        Matrix4 part{Matrix4::identity()};
        f32 reach{200.0f};
        bool cast_shadow{true};
        bool receive_shadow{true};
    };

    struct WaterSnapshot {
        u64 entity_id{0};
        Vector3 center;
        components::Water look;
        Handle<resources::Mesh> mesh{};
        Handle<resources::Material> material{};
    };

    struct ParticleSnapshot {
        u64 entity_id{0};
        Matrix4 place{Matrix4::identity()};
        Handle<graphics::Texture> texture{};
        components::Particles look;
    };

    struct DecalSnapshot {
        Vector3 position;
        Quaternion rotation;
        Handle<resources::Material> material{};
        components::Decal look;
    };

    struct ImageZoneSnapshot {
        Vector3 center;
        components::ImageZone look;
    };

    struct RenderScene {
        std::optional<CameraSnapshot> primary_camera;
        std::vector<ImageZoneSnapshot> image_zones;
        std::vector<LightSnapshot> lights;
        std::optional<AtmosphereSnapshot> atmosphere;
        std::optional<FogSnapshot> fog;
        std::optional<components::Clouds> clouds;
        std::vector<LightVolumeSnapshot> light_volumes;
        std::vector<ReflectionProbeSnapshot> reflection_probes;
        std::vector<RenderableSnapshot> renderables;
        std::vector<GrassSnapshot> grass;
        std::vector<GrassPusher> grass_pushers;
        std::vector<ScatterSnapshot> scattered;
        std::vector<WaterSnapshot> waters;
        std::vector<ParticleSnapshot> particles;
        std::vector<DecalSnapshot> decals;
        std::vector<Matrix4> joints;
        std::vector<Vector4> offsets;
        RenderSettings settings;
        f32 time_scale{1.0f};
        std::string name;
        bool active{false};

        void clear() noexcept {
            primary_camera.reset();
            image_zones.clear();
            lights.clear();
            atmosphere.reset();
            fog.reset();
            clouds.reset();
            light_volumes.clear();
            reflection_probes.clear();
            renderables.clear();
            grass.clear();
            grass_pushers.clear();
            scattered.clear();
            waters.clear();
            particles.clear();
            decals.clear();
            joints.clear();
            offsets.clear();
            settings = {};
            active = false;
            name.clear();
        }
    };
} // namespace star::rendering
