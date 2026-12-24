#pragma once

#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "star/core/reflection/type_id.hpp"
#include "star/ecs/entity.hpp"
#include "star/ecs/world.hpp"
#include "star/physics/physics_world.hpp"
#include "star/platform/insets.hpp"
#include "star/scripting/script_error.hpp"

namespace star::animation {
    class AnimationSystem;
    struct AnimationEvent;
} // namespace star::animation

namespace star::audio {
    class AudioSystem;
} // namespace star::audio

namespace star::navigation {
    class NavigationSystem;
} // namespace star::navigation

namespace star::network {
    class Transport;
} // namespace star::network

namespace star::physics {
    class PhysicsSystem;
} // namespace star::physics

namespace star::platform {
    class Input;
    class InputMap;
} // namespace star::platform

namespace star::project {
    struct GameSettings;
} // namespace star::project

namespace star::rendering {
    class DebugOverlay;
} // namespace star::rendering

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::scene {
    class Scene;
} // namespace star::scene

namespace star::ui {
    class Canvas;
} // namespace star::ui

namespace star::scripting {
    struct GameInput {
        platform::Input* source{nullptr};
        Vector2 origin;
        Vector2 size;
        platform::Insets insets;
    };

    struct SceneRequest {
        std::string name;
        bool is_save{false};
        bool shows_screen{true};

        [[nodiscard]] bool operator==(const SceneRequest&) const = default;
    };

    struct LoadingNews {
        std::string title;
        f32 read{1.0f};
        f32 read_share{0.0f};
        f32 seconds{0.0f};
        f32 delta{0.0f};
        bool is_settling{false};
        bool is_ready{false};
        bool is_open{false};
        bool is_leaving{false};
    };

    struct LoadingLook {
        std::string title;
        std::string subtitle;
        std::string background;
        f32 progress{0.0f};
        f32 seconds_to_leave{0.0f};
        u32 steps_left{0};
        bool is_own_screen{false};
        bool can_leave{true};
    };

    enum class NetworkPart : u8 {
        Own,
        Host,
        Guest,
        Server
    };

    struct ScriptServices {
        scene::Scene* scene{nullptr};
        physics::PhysicsSystem* physics{nullptr};
        const navigation::NavigationSystem* navigation{nullptr};
        animation::AnimationSystem* animation{nullptr};
        audio::AudioSystem* audio{nullptr};
        rendering::DebugOverlay* overlay{nullptr};
        resources::ResourceManager* resources{nullptr};
        GameInput input;
        ui::Canvas* screens{nullptr};
        const project::GameSettings* settings{nullptr};
        platform::InputMap* controls{nullptr};
        network::Transport* network{nullptr};
        NetworkPart network_part{NetworkPart::Own};
        std::string scene_file;
        std::string saves;
        std::function<bool(const std::string& scene)> prepare_scene;
        std::function<bool()> is_loading;
    };

    struct ScriptFolders {
        std::filesystem::path managed;
        std::filesystem::path dotnet;

        [[nodiscard]] static ScriptFolders in(const std::filesystem::path& folder) {
            return {.managed = folder / "managed", .dotnet = folder / "dotnet"};
        }
    };

    struct CodeSources {
        std::string name;
        std::filesystem::path root;
        std::vector<std::filesystem::path> files;
        std::vector<std::filesystem::path> generators;
        std::vector<std::filesystem::path> razor;
        bool is_release{false};

        [[nodiscard]] bool is_empty() const noexcept {
            return files.empty() && razor.empty();
        }
    };

    struct CodeProblem {
        std::string file;
        i32 line{0};
        i32 column{0};
        std::string code;
        std::string message;
        bool is_error{false};
    };

    struct CompiledCode {
        std::vector<u8> code;
        std::vector<u8> symbols;
        std::vector<CodeProblem> problems;

        [[nodiscard]] bool is_usable() const noexcept {
            return !code.empty();
        }
    };

    class ScriptHost {
      public:
        [[nodiscard]] static Result<std::unique_ptr<ScriptHost>, ScriptError> start(const ScriptFolders& folders);
        ~ScriptHost();

        ScriptHost(const ScriptHost&) = delete;
        ScriptHost& operator=(const ScriptHost&) = delete;

        [[nodiscard]] CompiledCode compile(const CodeSources& sources) const;
        [[nodiscard]] Result<void, ScriptError> load(const CompiledCode& game, std::span<ecs::World* const> worlds,
                                                     resources::ResourceManager& resources);

        void read_styles_again();

        void begin(const ScriptServices& services);
        void leave_scene();
        void end();

        [[nodiscard]] LoadingLook continue_loading(const LoadingNews& news);
        void end_loading();

        void update(f32 delta_time);
        void fixed_update(f32 fixed_dt);
        void send(std::span<const physics::Contact> contacts);
        void send(std::span<const animation::AnimationEvent> events);
        void send_broken_joints(const std::vector<ecs::Entity>& joints);

        void draw_gizmos(std::span<const ecs::Entity> entities, const ScriptServices& services);
        void listen_to(const GameInput& input);

        void mirror(const ecs::Entity& entity);

        [[nodiscard]] const std::vector<reflection::TypeId>& types() const noexcept;
        [[nodiscard]] bool is_running() const noexcept;
        [[nodiscard]] SceneRequest take_requested_scene();
        [[nodiscard]] bool wants_to_quit() const noexcept;
        [[nodiscard]] bool locks_mouse() const noexcept;

      private:
        struct Impl;

        explicit ScriptHost(std::shared_ptr<Impl> impl);

        std::shared_ptr<Impl> m_impl;
    };
} // namespace star::scripting
