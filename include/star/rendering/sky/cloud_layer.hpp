#pragma once

#include <optional>
#include <vector>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/graphics/device_context.hpp"
#include "star/math/math.hpp"
#include "star/rendering/components/clouds.hpp"

namespace star::graphics {
    class Device;
    struct Texture;
} // namespace star::graphics

namespace star::rendering {
    struct RenderContext;
    struct SunLight;

    struct CloudSteps {
        f32 along{16.0f};
        f32 to_sun{3.0f};
    };

    class CloudLayer {
      public:
        static constexpr u32 SHADOW_CELLS = 64;

        explicit CloudLayer(graphics::Device& device) : m_device(device) {}

        ~CloudLayer();

        CloudLayer(const CloudLayer&) = delete;
        CloudLayer& operator=(const CloudLayer&) = delete;

        void update(const std::optional<components::Clouds>& clouds, f32 delta_time);
        [[nodiscard]] bool prepare(const RenderContext& ctx);
        void bind(graphics::DeviceContext& gpu, const SunLight& sun, const CloudSteps& steps, bool is_among) const;
        void add_shadows(std::vector<Vector4>& table, const Vector3& eye, const Vector3& towards_sun);

        [[nodiscard]] const std::optional<components::Clouds>& look() const noexcept {
            return m_look;
        }

        [[nodiscard]] bool is_ready() const noexcept {
            return m_look && m_noise.is_valid();
        }

        [[nodiscard]] const Vector2& drift() const noexcept {
            return m_drift;
        }

        [[nodiscard]] const Vector4& shadow_place() const noexcept {
            return m_shadow_place;
        }

        [[nodiscard]] const Vector4& shadow_table() const noexcept {
            return m_shadow_table;
        }

      private:
        struct Uniforms {
            graphics::UniformId shape;
            graphics::UniformId scale;
            graphics::UniformId drift;
            graphics::UniformId color;
            graphics::UniformId sun;
            graphics::UniformId sun_color;
            graphics::UniformId weather;
            graphics::UniformId noise;
        };

        void create_weather();
        [[nodiscard]] f32 weather_scale() const noexcept;
        [[nodiscard]] f32 cover_at(f32 x, f32 z) const;

        graphics::Device& m_device;
        std::optional<components::Clouds> m_look;
        std::vector<f32> m_cover;
        Handle<graphics::Texture> m_weather;
        Handle<graphics::Texture> m_noise;
        Uniforms m_uniforms;
        Vector2 m_drift{0.0f, 0.0f};
        Vector4 m_shadow_place{};
        Vector4 m_shadow_table{};
    };
} // namespace star::rendering
