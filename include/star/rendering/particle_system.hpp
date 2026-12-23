#pragma once

#include <array>
#include <span>
#include <unordered_map>
#include <vector>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/graphics/device_context.hpp"
#include "star/math/math.hpp"
#include "star/rendering/data_texture.hpp"
#include "star/rendering/render_pass.hpp"
#include "star/rendering/render_quality.hpp"
#include "star/rendering/slot_pool.hpp"

namespace star::graphics {
    struct Buffer;
    class Device;
} // namespace star::graphics

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::rendering {
    class RenderSystem;
    struct ParticleSnapshot;

    class ParticleSystem {
      public:
        ParticleSystem(graphics::Device& device, resources::ResourceManager& resources, RenderSystem& render_system);
        ~ParticleSystem();

        ParticleSystem(const ParticleSystem&) = delete;
        ParticleSystem& operator=(const ParticleSystem&) = delete;

        void restart();
        void step(const RenderContext& ctx);
        void draw(const RenderContext& ctx);

      private:
        struct Emitter {
            u32 first{0};
            u32 capacity{0};
            u32 before_first{0};
            u32 before_count{0};
            u32 table{0};
            u32 seed{0};
            u32 spawned{0};
            u32 spawning{0};
            u32 emitted{0};
            u32 restarts{0};
            f32 clock{0.0f};
            f32 owed{0.0f};
            f32 alive_for{0.0f};
            Matrix4 earlier{Matrix4::identity()};
            Matrix4 now{Matrix4::identity()};
            Vector3 velocity{};
            const ParticleSnapshot* source{nullptr};
            bool is_new{true};
            bool is_sorted{false};
            bool fills{false};
            bool has_stepped{false};
            u64 seen_in{0};
        };

        struct Uniforms {
            graphics::UniformId set;
            graphics::UniformId spawn;
            graphics::UniformId before;
            graphics::UniformId carried;
            graphics::UniformId now;
            graphics::UniformId earlier;
            graphics::UniformId draw;
            graphics::UniformId sort;
            graphics::UniformId sheet;
            graphics::UniformId places;
            graphics::UniformId moves;
            graphics::UniformId table;
            graphics::UniformId order;
            graphics::UniformId sprite;
            graphics::UniformId half_depth;
        };

        [[nodiscard]] bool prepare(graphics::DeviceContext& gpu, Detail detail);
        void create_storage(u32 slots);
        void destroy_storage();
        void create_quads();
        void find_uniforms(graphics::DeviceContext& gpu);

        void follow_scene(const FrameContext& frame, f32 dt);
        void advance(Emitter& emitter, const ParticleSnapshot& source, f32 dt, f32 share);
        [[nodiscard]] bool make_room(Emitter& emitter, u32 wanted);
        void write_table(Emitter& emitter);
        void set_place(graphics::DeviceContext& gpu, const Emitter& emitter, f32 dt) const;
        void sort(const RenderContext& ctx, std::span<const Emitter* const> emitters);

        graphics::Device& m_device;
        resources::ResourceManager& m_resources;
        RenderSystem& m_render_system;

        std::array<Handle<graphics::Texture>, 2> m_places{};
        std::array<Handle<graphics::Texture>, 2> m_moves{};
        Handle<graphics::Texture> m_order{};
        Handle<graphics::Buffer> m_corners{};
        Handle<graphics::Buffer> m_indices{};
        SlotPool m_slots;
        DataTexture m_table;
        std::vector<Vector4> m_table_data;
        std::unordered_map<u64, Emitter> m_emitters;
        Uniforms m_uniforms;
        Detail m_detail{Detail::Off};
        u32 m_slot_count{0};
        u32 m_current{0};
        u32 m_next_seed{1};
        u64 m_stepped_frame{0};
        bool m_was_full{false};
    };

    class ParticleStepPass final : public IRenderPass {
      public:
        explicit ParticleStepPass(ParticleSystem& particles) : m_particles(particles) {}

        [[nodiscard]] std::string_view name() const override {
            return "Particle movement";
        }

        [[nodiscard]] u8 priority() const override {
            return 66;
        }

        void render(const RenderContext& ctx) override {
            m_particles.step(ctx);
        }

      private:
        ParticleSystem& m_particles;
    };

    class ParticlePass final : public IRenderPass {
      public:
        explicit ParticlePass(ParticleSystem& particles) : m_particles(particles) {}

        [[nodiscard]] std::string_view name() const override {
            return "Particles";
        }

        [[nodiscard]] u8 priority() const override {
            return LAST_SCENE_PRIORITY + 5;
        }

        void render(const RenderContext& ctx) override {
            m_particles.draw(ctx);
        }

      private:
        ParticleSystem& m_particles;
    };
} // namespace star::rendering
