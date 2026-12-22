#pragma once
#include <array>

#include "star/core/handle.hpp"
#include "star/core/job_system.hpp"
#include "star/core/types.hpp"
#include "star/math/matrix.hpp"
#include "star/rendering/light_environment.hpp"
#include "star/rendering/render_queue.hpp"
#include "star/rendering/shader_uniforms.hpp"
#include "star/rendering/shadow_settings.hpp"
#include "star/rendering/sky/atmosphere_solver.hpp"

namespace star::graphics {
    class Device;
    class DeviceContext;
    struct Texture;
} // namespace star::graphics

namespace star::resources {
    class ResourceManager;
    struct Texture;
} // namespace star::resources

namespace star::rendering {
    class Viewport;
    struct RenderScene;
    struct CameraSnapshot;
} // namespace star::rendering

namespace star::rendering {
    class RenderSystem {
      public:
        RenderSystem(graphics::Device& device, resources::ResourceManager& resource_manager, JobSystem* jobs = nullptr);

        void render(const RenderScene& scene, graphics::DeviceContext& context, u32 view_id,
                    Viewport* viewport = nullptr);

        void apply_atmospheric_lighting(const AtmosphericLighting& lighting) {
            m_atmospheric = lighting;
        }

        void clear_atmospheric_lighting() {
            m_atmospheric.valid = false;
        }

        struct CascadeState {
            Matrix4 view_proj{Matrix4::identity()};
            Vector2 atlas_offset{0.0f, 0.0f};
            f32 split_far{0.0f};
            f32 texel_world_size{0.0f};
            f32 depth_range{1.0f};
        };

        struct ShadowState {
            Handle<graphics::Texture> map{};
            std::array<CascadeState, MAX_SHADOW_CASCADES> cascades{};
            u32 cascade_count{0};
            bool enabled{false};
            f32 bias{0.0025f};
            f32 normal_bias{0.02f};
            f32 atlas_scale{0.5f};
            f32 texel_size{1.0f / 4096.0f};
            bool origin_bottom_left{false};
            bool visualize{false};
        };

        void set_shadow(const ShadowState& shadow) {
            m_shadow = shadow;
        }

        struct EnvironmentState {
            Handle<graphics::Texture> map{};
            u32 width{0};
            u32 height{0};
            f32 max_mip{0.0f};
            f32 intensity{1.0f};
        };

        struct IblState {
            Handle<graphics::Texture> irradiance{};
            Handle<graphics::Texture> specular{};
            Handle<graphics::Texture> brdf_lut{};
            f32 specular_levels{0.0f};
            f32 specular_strip_pad{0.0f};

            [[nodiscard]] bool is_valid() const noexcept {
                return irradiance.is_valid() && specular.is_valid() && brdf_lut.is_valid();
            }
        };

        void set_environment(Handle<resources::Texture> texture, f32 intensity);

        [[nodiscard]] const EnvironmentState& environment() const {
            return m_environment;
        }

        void set_ibl(const IblState& ibl) {
            m_ibl = ibl;
        }

        [[nodiscard]] const IblState& ibl() const {
            return m_ibl;
        }

        [[nodiscard]] const RenderQueue& render_queue() const {
            return m_render_queue;
        }

      private:
        void collect_renderables(const RenderScene& scene, const Viewport* viewport);
        void collect_lights(const RenderScene& scene);
        void submit_lighting(graphics::DeviceContext& context, bool receive_shadow) const;
        void execute_render_queue(graphics::DeviceContext& context, u32 view_id, Viewport& viewport) const;
        void submit_draw_calls(graphics::DeviceContext& context, u32 view_id, Viewport& viewport,
                               const Vector4& cam_pos, const std::vector<DrawCall>& commands, bool transparent) const;

        graphics::Device& m_device;
        resources::ResourceManager& m_resource_manager;
        RenderQueue m_render_queue;
        LightEnvironment m_light_env;
        AtmosphericLighting m_atmospheric;
        ShadowState m_shadow;
        EnvironmentState m_environment;
        IblState m_ibl;
        static constexpr u32 PARALLEL_CULL_THRESHOLD = 256;
        static constexpr u32 CULL_GRAIN = 128;

        JobSystem* m_jobs{nullptr};
        uniforms::SceneUniforms m_uniforms;
        std::vector<u8> m_visible;
    };
} // namespace star::rendering
