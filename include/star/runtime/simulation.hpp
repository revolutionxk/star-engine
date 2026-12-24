#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>

#include "star/animation/animation_system.hpp"
#include "star/audio/audio_system.hpp"
#include "star/core/stage_times.hpp"
#include "star/core/types.hpp"
#include "star/navigation/navigation_system.hpp"
#include "star/network/transport.hpp"
#include "star/physics/physics_system.hpp"
#include "star/platform/input/input_map.hpp"
#include "star/project/game_settings.hpp"
#include "star/rendering/debug_overlay.hpp"
#include "star/runtime/loading_screen.hpp"
#include "star/scene/scene_loading.hpp"
#include "star/scripting/script_host.hpp"

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::rendering {
    class Renderer;
} // namespace star::rendering

namespace star::scene {
    class Scene;
} // namespace star::scene

namespace star::runtime {
    class Simulation {
      public:
        void use(const project::GameSettings& settings);
        void keep_files_in(const std::filesystem::path& folder);

        void set_scene_file(std::string file) {
            m_scene_file = std::move(file);
        }

        void play_as(const scripting::NetworkPart part) noexcept {
            m_network_part = part;
        }

        void start(scene::Scene& scene, resources::ResourceManager& resources, scripting::ScriptHost* scripts,
                   const std::string& first_scene = {});
        void stop();

        void fixed_update(f32 fixed_dt);
        void update(f32 delta_time, f32 alpha);
        void set_paused(bool is_paused);
        void listen_to(const scripting::GameInput& input);

        [[nodiscard]] rendering::DebugOverlay gizmos_of(std::span<const ecs::Entity> entities, scene::Scene& scene,
                                                        resources::ResourceManager& resources,
                                                        scripting::ScriptHost& scripts);

        void show_screens_on(ui::Canvas& canvas) noexcept {
            m_screens = &canvas;
        }

        void draw_with(rendering::Renderer& renderer) noexcept {
            m_renderer = &renderer;
        }

        void set_title(std::string title) {
            m_loading_screen.set_title(std::move(title));
        }

        [[nodiscard]] bool has_failed() const noexcept {
            return !m_has_scene && !m_next;
        }

        [[nodiscard]] bool is_waiting_for_host() const noexcept {
            return m_scene && m_network_part == scripting::NetworkPart::Guest && m_scene_file.empty();
        }

        [[nodiscard]] bool is_running() const noexcept {
            return m_scene != nullptr;
        }

        [[nodiscard]] animation::AnimationSystem& animation() noexcept {
            return m_animation;
        }

        [[nodiscard]] const rendering::DebugOverlay& overlay() const noexcept {
            return m_overlay;
        }

        [[nodiscard]] const navigation::NavigationSystem& navigation() const noexcept {
            return m_navigation;
        }

        [[nodiscard]] audio::AudioSystem& audio() noexcept {
            return m_audio;
        }

        [[nodiscard]] StageTimes& times() noexcept {
            return m_times;
        }

        [[nodiscard]] bool wants_to_quit() const noexcept;
        [[nodiscard]] bool locks_mouse() const noexcept;

      private:
        void begin();
        void settle();
        [[nodiscard]] bool is_held() const noexcept;
        [[nodiscard]] bool is_loading() const noexcept;
        [[nodiscard]] scripting::ScriptServices services(scene::Scene& scene, resources::ResourceManager& resources,
                                                         rendering::DebugOverlay& overlay);
        void ask_for(const scripting::SceneRequest& request);
        void read_ahead();
        void continue_loading(f32 delta_time);
        void enter(const std::string& file, scene::SceneLoading::Document document);
        [[nodiscard]] bool prepare_scene(const std::string& name);
        void play_screen_sounds();
        [[nodiscard]] bool is_sound_blocked(const Vector3& from, const Vector3& to, const ecs::Entity& ear,
                                            u64 emitter) const;
        void age_particles(f32 delta_time) const;
        void age_decals(f32 delta_time) const;

        project::GameSettings m_settings;
        platform::InputMap m_controls;
        network::Transport m_network;
        scripting::NetworkPart m_network_part{scripting::NetworkPart::Own};
        std::string m_scene_file;
        physics::PhysicsSystem m_physics;
        navigation::NavigationSystem m_navigation;
        animation::AnimationSystem m_animation;
        audio::AudioSystem m_audio;
        rendering::DebugOverlay m_overlay;
        StageTimes m_times;
        scene::Scene* m_scene{nullptr};
        resources::ResourceManager* m_resources{nullptr};
        scripting::ScriptHost* m_scripts{nullptr};
        scripting::GameInput m_input;
        ui::Canvas* m_screens{nullptr};
        std::filesystem::path m_saves;

        struct NextScene {
            scripting::SceneRequest request;
            std::string file;
            std::unique_ptr<scene::SceneLoading> loading;
        };

        std::optional<NextScene> m_next;
        LoadingScreen m_loading_screen;
        rendering::Renderer* m_renderer{nullptr};
        f32 m_read_share{0.0f};
        bool m_is_settling{false};
        bool m_has_scene{true};
        std::map<std::string, std::unique_ptr<scene::SceneLoading>> m_ahead;
    };
} // namespace star::runtime
