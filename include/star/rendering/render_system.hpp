#pragma once

#include <array>
#include <span>
#include <vector>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/math/math.hpp"
#include "star/rendering/draw_list.hpp"
#include "star/rendering/light_grid.hpp"
#include "star/rendering/occlusion_buffer.hpp"
#include "star/rendering/render_quality.hpp"
#include "star/rendering/shadow_atlas.hpp"
#include "star/rendering/shadow_settings.hpp"
#include "star/rendering/sky/cloud_layer.hpp"
#include "star/rendering/view_uniforms.hpp"

namespace star {
    class JobSystem;
} // namespace star

namespace star::graphics {
    class Device;
    class DeviceContext;
    struct PipelineState;
    struct Texture;
} // namespace star::graphics

namespace star::resources {
    class ResourceManager;
    enum class ShaderPass : u8;
    struct Texture;
} // namespace star::resources

namespace star::rendering {
    class IndirectLight;
    class Viewport;
    struct Frustum;
    struct LightSnapshot;
    struct RenderScene;

    struct SunLight {
        Vector3 direction{0.0f, 1.0f, 0.0f};
        Color3 color{0.0f, 0.0f, 0.0f};
        bool casts_shadow{false};
    };

    class RenderSystem {
      public:
        RenderSystem(graphics::Device& device, resources::ResourceManager& resource_manager, JobSystem* jobs = nullptr);
        ~RenderSystem();

        void begin_frame(const RenderScene& scene, const Vector3& eye, f32 delta_time = 0.0f);
        void begin_view(Viewport& viewport);

        void describe_view(graphics::DeviceContext& gpu, u32 view_id, const Viewport& viewport);
        void describe_output(graphics::DeviceContext& gpu, u32 view_id, const Viewport& viewport);
        void bind_lighting(graphics::DeviceContext& gpu, const Viewport& viewport, bool is_transparent = false);

        [[nodiscard]] bool has_glass() const noexcept {
            return m_has_glass;
        }

        [[nodiscard]] bool has_water() const noexcept {
            return !m_waters.empty();
        }

        void bind_decals(graphics::DeviceContext& gpu, const Viewport& viewport);
        void draw_geometry(graphics::DeviceContext& gpu, u32 view_id, const Viewport& viewport);
        void draw_opaque(graphics::DeviceContext& gpu, u32 view_id, const Viewport& viewport);
        void draw_transparent(graphics::DeviceContext& gpu, u32 view_id, const Viewport& viewport);
        void draw_edges(graphics::DeviceContext& gpu, u32 view_id, const Viewport& viewport);

        struct CasterView {
            Matrix4 view_proj{Matrix4::identity()};
            Vector3 light;
            f32 texel{0.0f};
            bool from_the_sun{false};
        };

        void draw_casters(graphics::DeviceContext& gpu, u32 view_id, const CasterView& view);
        void draw_ids(graphics::DeviceContext& gpu, u32 view_id, const Matrix4& view_proj);

        [[nodiscard]] const std::vector<u64>& entities() const noexcept {
            return m_draws.entities();
        }

        struct CascadeState {
            Matrix4 view_proj{Matrix4::identity()};
            f32 split_far{0.0f};
            f32 texel_world_size{0.0f};
            f32 depth_range{1.0f};
        };

        struct ShadowState {
            Handle<graphics::Texture> map{};
            std::array<CascadeState, MAX_SHADOW_CASCADES> cascades{};
            u32 cascade_count{0};
            f32 bias{0.05f};
            f32 normal_bias{1.5f};
            f32 sun_spread{0.0046f};
            bool visualize{false};
        };

        void set_shadow(const ShadowState& shadow) {
            m_shadow = shadow;
        }

        void set_quality(const RenderQuality& quality);

        struct FogState {
            f32 distance{0.0f};
            u32 columns{0};
            u32 rows{0};
            u32 slices{0};
        };

        void set_fog(const FogState& fog) noexcept {
            m_fog = fog;
        }

        struct EnvironmentState {
            Handle<graphics::Texture> map{};
            u32 width{0};
            u32 height{0};
            f32 max_mip{0.0f};
            f32 intensity{1.0f};
            u32 revision{0};
        };

        struct IblState {
            Handle<graphics::Texture> environment{};
            Handle<graphics::Texture> dfg{};
            u32 levels{0};
            u32 strips{1};
            f32 strip_pad{0.0f};
            u32 width{0};

            [[nodiscard]] bool is_valid() const noexcept {
                return environment.is_valid() && dfg.is_valid();
            }
        };

        void set_environment(Handle<resources::Texture> texture, f32 intensity);

        void set_environment(const EnvironmentState& environment) {
            m_environment = environment;
        }

        [[nodiscard]] const EnvironmentState& environment() const {
            return m_environment;
        }

        void set_ibl(const IblState& ibl) {
            m_ibl = ibl;
        }

        [[nodiscard]] const IblState& ibl() const noexcept {
            return m_ibl;
        }

        static constexpr f32 GROUND_SHARE = 0.4f;

        [[nodiscard]] const Color3& ambient() const noexcept {
            return m_ambient;
        }

        struct ReflectionProbe {
            Vector3 eye;
            Vector3 low;
            Vector3 high;
            f32 fade{0.5f};
            f32 brightness{1.0f};
            u32 first_strip{0};
        };

        void set_reflection_probes(std::vector<ReflectionProbe> probes) noexcept {
            m_reflection_probes = std::move(probes);
        }

        [[nodiscard]] bool has_settled_light() const noexcept;

        void set_indirect_light(const IndirectLight* indirect) noexcept {
            m_indirect = indirect;
        }

        [[nodiscard]] CloudLayer& clouds() noexcept {
            return m_clouds;
        }

        [[nodiscard]] const SunLight& sun() const noexcept {
            return m_sun;
        }

        [[nodiscard]] const ShadowAtlas& shadow_atlas() const noexcept {
            return m_shadow_atlas;
        }

      private:
        struct Samplers {
            graphics::UniformId albedo;
            graphics::UniformId normal;
            graphics::UniformId metal_rough;
            graphics::UniformId emissive;
            graphics::UniformId occlusion;
            graphics::UniformId shadows;
            graphics::UniformId shadow_depth;
            graphics::UniformId environment;
            graphics::UniformId dfg;
            graphics::UniformId ambient_occlusion;
            graphics::UniformId reflections;
            graphics::UniformId fog;
            graphics::UniformId objects;
            graphics::UniformId lights;
            graphics::UniformId probes;
            graphics::UniformId decals;
        };

        struct Look {
            resources::ShaderPass pass;
            resources::ShaderPass masked_pass;
            bool is_shadow{false};
            bool flattens_near{false};
            bool is_wire{false};
            bool is_transparent{false};
            Handle<graphics::Shader> program{};
            std::span<const u8> levels;
        };

        void resolve_samplers(graphics::DeviceContext& gpu);
        void collect_lights(const RenderScene& scene);
        void add_light(const LightSnapshot& light, u32 index);
        void draw_wires(graphics::DeviceContext& gpu, u32 view_id, const graphics::PipelineState& state,
                        const Viewport& viewport);
        [[nodiscard]] ViewValues values_of(const Viewport& viewport, bool is_transparent) const;
        void describe_water(const Vector3& eye, ViewValues& values) const;

        [[nodiscard]] Handle<graphics::Shader> program_for(const DrawItem& item, const Look& look) const;

        struct Sight {
            Vector3 eye;
            f32 error{0.0f};
            f32 error_per_meter{0.0f};
        };

        [[nodiscard]] bool same_batch(u32 a, u32 b, const Look& look) const;
        void hide_what_is_behind(Viewport& viewport);
        void choose_levels(std::vector<u32>& items, const Sight& sight, const Look& look,
                           std::vector<u8>& levels) const;
        void submit(graphics::DeviceContext& gpu, u32 view_id, std::span<const u32> items, const Look& look,
                    graphics::PipelineState state, const Viewport* viewport);
        void bind_material(graphics::DeviceContext& gpu, const DrawItem& item, const Look& look);

        graphics::Device& m_device;
        resources::ResourceManager& m_resources;
        JobSystem* m_jobs;

        DrawList m_draws;
        Handle<graphics::Texture> m_no_decals;
        ShadowAtlas m_shadow_atlas;
        ViewUniforms m_view_uniforms;
        Samplers m_samplers;

        Vector4 m_time{0.0f, 0.0f, 0.0f, 0.0f};
        SunLight m_sun;
        Color3 m_ambient{0.0f, 0.0f, 0.0f};
        CloudLayer m_clouds;
        std::vector<WaterSnapshot> m_waters;
        std::vector<Vector4> m_light_data;
        std::vector<LightBounds> m_light_bounds;
        u32 m_directional_count{0};

        std::vector<u32> m_visible;
        std::vector<u32> m_opaque;
        std::vector<u32> m_transparent;
        bool m_has_glass{false};
        std::vector<u32> m_casters;
        std::vector<u8> m_levels;
        std::vector<u8> m_caster_levels;
        std::vector<u32> m_hiders;
        OcclusionBuffer m_occlusion;
        std::vector<Vector4> m_instances;

        RenderQuality m_quality;
        ShadowState m_shadow;
        FogState m_fog;
        EnvironmentState m_environment;
        IblState m_ibl;
        const IndirectLight* m_indirect{nullptr};
        std::vector<ReflectionProbe> m_reflection_probes;
    };
} // namespace star::rendering
