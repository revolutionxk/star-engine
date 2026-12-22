#pragma once

#include <atomic>
#include <chrono>
#include <memory>
#include <unordered_map>
#include <vector>

#include "star/core/handle.hpp"
#include "star/rendering/indirect/light_probes.hpp"
#include "star/rendering/render_quality.hpp"

namespace star {
    class JobSystem;
} // namespace star

namespace star::graphics {
    class Device;
    struct Texture;
} // namespace star::graphics

namespace star::resources {
    class MeshBvh;
    class ResourceManager;
    struct Mesh;
} // namespace star::resources

namespace star::rendering {
    struct RenderScene;

    class IndirectLight {
      public:
        static constexpr u32 MOST_VOLUMES = 4;

        IndirectLight(graphics::Device& device, const resources::ResourceManager& resources, JobSystem* jobs);
        ~IndirectLight();

        IndirectLight(const IndirectLight&) = delete;
        IndirectLight& operator=(const IndirectLight&) = delete;

        void update(const RenderScene& scene, const std::shared_ptr<const SkyMap>& sky, Detail detail = Detail::High);

        [[nodiscard]] Handle<graphics::Texture> atlas() const noexcept {
            return m_atlas;
        }

        [[nodiscard]] const LightProbes& probes() const noexcept {
            return m_probes;
        }

        [[nodiscard]] u32 atlas_height() const noexcept {
            return m_state_row + (m_capacity + ATLAS_WIDTH - 1) / ATLAS_WIDTH;
        }

        [[nodiscard]] u32 distance_row() const noexcept {
            return m_distance_row;
        }

        [[nodiscard]] u32 state_row() const noexcept {
            return m_state_row;
        }

      private:
        static constexpr u32 ATLAS_WIDTH = 1024;
        static constexpr u32 BLOCK = 128;

        using Clock = std::chrono::steady_clock;

        struct MeshSlot {
            std::atomic<bool> is_ready{false};
            std::shared_ptr<const resources::MeshBvh> tree;
        };

        struct Batch {
            u32 first{0};
            std::vector<LightProbes::Update> updates;
            std::atomic<u32> remaining{0};
            Clock::time_point started;
            std::atomic<Clock::rep> finished{0};
            std::shared_ptr<const TraceScene> scene;
            std::shared_ptr<const SkyMap> sky;
        };

        struct Fingerprint {
            u64 shapes{0};
            u64 light{0};

            bool operator==(const Fingerprint&) const = default;
        };

        struct Upcoming {
            std::atomic<bool> is_ready{false};
            std::shared_ptr<const TraceScene> scene;
            Fingerprint fingerprint;
        };

        void start(std::vector<ProbeVolume> volumes);
        void stop();
        [[nodiscard]] Fingerprint fingerprint_of(const RenderScene& scene, const SkyMap* sky) const;
        [[nodiscard]] bool prepare_meshes(const RenderScene& scene);
        void follow_scene(const RenderScene& scene, const SkyMap& sky);
        void prepare_scene(const RenderScene& scene, const Fingerprint& fingerprint);

        void launch(const std::shared_ptr<const SkyMap>& sky);
        void finish_batch();
        void wait_for_batch() const;

        void write_tiles(u32 probe, const LightProbes::Update& update);
        void upload(u32 first_row, u32 rows) const;

        graphics::Device& m_device;
        const resources::ResourceManager& m_resources;
        JobSystem* m_jobs;

        LightProbes m_probes;
        std::unordered_map<Handle<resources::Mesh>, std::shared_ptr<MeshSlot>> m_meshes;
        std::shared_ptr<Upcoming> m_upcoming;
        std::shared_ptr<const TraceScene> m_scene;
        Fingerprint m_fingerprint;
        Batch m_batch;
        u32 m_next_block{0};
        u32 m_blocks_per_batch{1};
        u32 m_sweep{0};

        Handle<graphics::Texture> m_atlas;
        std::vector<u16> m_texels;
        u32 m_capacity{0};
        u32 m_distance_row{0};
        u32 m_state_row{0};
    };
} // namespace star::rendering
