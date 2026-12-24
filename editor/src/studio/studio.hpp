#pragma once

#include <atomic>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "star/animation/animation_system.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/math/aabb.hpp"
#include "star/rendering/frame_context.hpp"
#include "star/rendering/post_process_settings.hpp"
#include "star/rendering/render_graph.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/rendering/render_system.hpp"
#include "star/resources/raw_assets.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/scene_loading.hpp"
#include "star/scene/scene_render_extractor.hpp"

namespace star::editor {
    struct StudioFacts {
        Vector3 size;
        u32 triangles{0};
        u32 vertices{0};
        u32 meshes{0};
        u32 materials{0};
        u32 textures{0};
        u32 joints{0};
        std::vector<std::string> clips;
    };

    struct StudioCamera {
        f32 yaw{0.6f};
        f32 pitch{0.35f};
        f32 distance{1.0f};
    };

    class Studio {
      public:
        enum class State : u8 {
            Empty,
            Loading,
            Ready,
            Failed
        };

        struct Settings {
            std::filesystem::path project;
            u32 largest_texture{1024};
            bool is_moving{false};
        };

        Studio(graphics::Device& device, JobSystem& jobs, rendering::Viewport& viewport, Settings settings);
        ~Studio();

        Studio(const Studio&) = delete;
        Studio& operator=(const Studio&) = delete;

        void show(const std::filesystem::path& file);
        void wear(const nlohmann::json& material);
        void play(const std::string& clip);
        void update(f32 delta_time);
        void draw(const rendering::FrameContext& frame, graphics::DeviceContext& gpu, const StudioCamera& camera);

        [[nodiscard]] static bool can_show(const std::filesystem::path& file);

        [[nodiscard]] State state() const noexcept {
            return m_state;
        }

        [[nodiscard]] const std::string& problem() const noexcept {
            return m_problem;
        }

        [[nodiscard]] const StudioFacts& facts() const noexcept {
            return m_facts;
        }

        [[nodiscard]] bool is_animated() const noexcept {
            return !m_clip.empty();
        }

      private:
        struct Parsing {
            std::atomic<bool> is_done{false};
            Result<resources::RawModel, resources::AssetError> model;
        };

        void collect_model();
        void collect_document();
        void place_material(const std::string& name);
        void place(const ecs::Entity& entity);
        void fit(const AABB& around);
        void fail_with(std::string problem);
        void count(const resources::RawModel& model);
        [[nodiscard]] AABB bounds();
        [[nodiscard]] f32 distance_to_fit(const AABB& box) const;
        [[nodiscard]] bool has_all_shaders();
        void aim(const StudioCamera& camera);

        graphics::Device& m_device;
        JobSystem& m_jobs;
        rendering::Viewport& m_viewport;
        Settings m_settings;

        resources::ResourceManager m_resources;
        rendering::RenderSystem m_system;
        rendering::PostProcessSettings m_look;
        rendering::RenderGraph m_graph;
        scene::Scene m_scene;
        scene::SceneRenderExtractor m_extractor;
        rendering::RenderScene m_drawn;
        animation::AnimationSystem m_animations;
        Handle<resources::Texture> m_light;
        bool m_has_project_assets{false};

        State m_state{State::Empty};
        std::string m_problem;
        std::string m_asset;
        std::shared_ptr<Parsing> m_parsing;
        std::unique_ptr<scene::SceneLoading> m_loading;
        ecs::Entity m_shown;
        ecs::Entity m_animated;
        std::string m_clip;
        StudioFacts m_facts;
        f32 m_passed{0.0f};
        f32 m_distance{1.0f};

        components::Camera m_lens;
        components::Transform m_eye;
    };
} // namespace star::editor
