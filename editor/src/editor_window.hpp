#pragma once

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/commands/command_stack.hpp"
#include "core/editor_events.hpp"
#include "core/entity_request.hpp"
#include "core/file_dialog.hpp"
#include "core/game_code.hpp"
#include "core/guests.hpp"
#include "core/notifications.hpp"
#include "core/prefab_watcher.hpp"
#include "core/project_manager.hpp"
#include "core/scene_snapshot.hpp"
#include "core/selection.hpp"
#include "core/shader_watcher.hpp"
#include "core/terrain_brush.hpp"
#include "star/application/app_window.hpp"
#include "star/resources/import/async_model_loader.hpp"
#include "star/resources/source/asset_id.hpp"
#include "star/runtime/simulation.hpp"
#include "star/scene/scene_loading.hpp"
#include "star/scene/scene_serializer.hpp"

namespace star::editor {
    class IconRegistry;
    struct Preset;
    struct SkyPreset;

    enum class PlayState : u8 {
        Editing,
        Playing,
        Paused
    };

    [[nodiscard]] const char* name_of(PlayState state);

    class EditorWindow final : public application::AppWindow {
      public:
        EditorWindow();
        ~EditorWindow() override;

        void play();
        void pause();
        void step_frame();
        void stop();

        [[nodiscard]] PlayState play_state() const noexcept {
            return m_play_state;
        }

        [[nodiscard]] scene::Scene& scene() const;
        [[nodiscard]] IconRegistry& icons();

        [[nodiscard]] ProjectManager& projects() noexcept {
            return m_projects;
        }

        [[nodiscard]] const ProjectManager& projects() const noexcept {
            return m_projects;
        }

        [[nodiscard]] Selection& selection() noexcept {
            return m_selection;
        }

        [[nodiscard]] CommandStack& commands() noexcept {
            return m_commands;
        }

        [[nodiscard]] Notifications& notifications() noexcept {
            return m_notifications;
        }

        [[nodiscard]] u32 shader_revision() const noexcept {
            return m_shader_revision;
        }

        [[nodiscard]] GameCode& code() noexcept {
            return *m_code;
        }

        [[nodiscard]] runtime::Simulation& simulation() noexcept {
            return m_simulation;
        }

        [[nodiscard]] EntityRequest& entity_request() noexcept {
            return m_entity_request;
        }

        [[nodiscard]] Guests& guests() noexcept {
            return m_guests;
        }

        void mirror_scripts(const ecs::Entity& entity) const;

        [[nodiscard]] EditorEvents& events() noexcept {
            return m_events;
        }

        void open_file_dialog(FileRequest request);
        using ModelReady = std::function<void(const resources::ImportedModel*)>;

        void load_model(const std::filesystem::path& path, ModelReady ready);
        void import_model(const std::filesystem::path& path, const ecs::Entity& parent = {});
        void keep_model(const std::filesystem::path& path);
        void offer_model(const std::filesystem::path& path);
        void load_environment(const std::filesystem::path& path);
        [[nodiscard]] std::vector<std::string> imports_in_flight() const;

        void set_import_folder(std::string folder) {
            m_import_folder = std::move(folder);
        }

        [[nodiscard]] std::string import_folder(std::string_view usual) const;

        bool create_project(const std::filesystem::path& parent_dir, std::string_view name);
        bool open_project(const std::filesystem::path& path);

        void new_scene();
        bool save_scene();
        bool open_scene(const std::filesystem::path& path);
        void import_file(const std::filesystem::path& path);
        void open_asset(const std::filesystem::path& path);
        void follow_moved_file(const std::filesystem::path& from, const std::filesystem::path& to);
        void capture_frame();

        void create(const Preset& preset, const ecs::Entity& parent);
        [[nodiscard]] Handle<resources::Material> load_material(const std::string& name);
        void drop_on(const ecs::Entity& entity, const std::string& asset);
        void create_script(const std::string& name, const ecs::Entity& owner);
        [[nodiscard]] std::string create_graph(const resources::AssetId& rig, const std::string& clip = {});
        void give_graph(const ecs::Entity& animated, const std::string& asset);

        [[nodiscard]] std::string create_sound(const std::string& clip);
        [[nodiscard]] std::string create_terrain(const resources::Terrain& terrain);

        [[nodiscard]] TerrainBrush& terrain_brush() noexcept {
            return m_terrain_brush;
        }

        [[nodiscard]] ecs::Entity spawn_sound(const std::string& asset, const ecs::Entity& parent);
        void give_sound(const ecs::Entity& entity, const std::string& asset);
        void hear(const std::string& asset);
        [[nodiscard]] bool is_heard(const std::string& asset);

        void create_prefab(const ecs::Entity& entity, std::filesystem::path folder = {});
        [[nodiscard]] ecs::Entity spawn_prefab(const std::string& asset, const ecs::Entity& parent);
        void open_prefab_of(const ecs::Entity& instance);
        void apply_prefab(const ecs::Entity& instance);
        void revert_prefab(const ecs::Entity& instance);
        void unpack_prefab(const ecs::Entity& instance);
        void change_sky(const SkyPreset& preset);
        void duplicate_selection();
        void delete_selection();

        void set_creation_point(const Vector3& point) noexcept {
            m_creation_point = point;
        }

        struct OpeningState {
            std::string title;
            std::string detail;
            scene::SceneLoading::Progress progress;
        };

        [[nodiscard]] std::optional<OpeningState> opening() const;

        [[nodiscard]] bool is_about_to_play() const noexcept {
            return m_is_about_to_play;
        }

        [[nodiscard]] std::string scene_title() const;
        [[nodiscard]] bool can_leave_scene();

        void mark_changed() noexcept {
            m_commands.mark_changed();
        }

        [[nodiscard]] bool has_unsaved_changes() const noexcept {
            return m_commands.has_unsaved_changes();
        }

        [[nodiscard]] std::optional<std::filesystem::path> take_project_folder() {
            return std::exchange(m_project_folder, std::nullopt);
        }

      protected:
        bool on_initialize() override;
        void on_shutdown() override;
        void on_update(f32 delta_time) override;
        void on_fixed_update(f32 fixed_dt) override;
        void on_frame(f32 delta_time, f32 alpha) override;

        [[nodiscard]] f32 time_scale() const override {
            return m_play_state == PlayState::Paused ? 0.0f : 1.0f;
        }

      private:
        void enter_project(const project::Project& project);
        void leave_scene();
        void enter_scene(std::filesystem::path path);
        void reset_scene();
        void start_empty_scene();
        void start_opening(std::filesystem::path path, bool is_remembered);
        void continue_opening();
        bool show_scene(const std::filesystem::path& path, scene::SceneLoading::Document document);
        bool show_prefab(const std::filesystem::path& path);
        void start_playing();
        bool save_prefab();
        [[nodiscard]] bool is_editing_prefab() const;
        void remember_scene(const std::filesystem::path& path);
        [[nodiscard]] std::expected<std::string, std::string> bring_model(const std::filesystem::path& path) const;
        void collect_file_requests();
        void collect_imported_models();
        void show_captured_frame();
        void update_window_title() const;
        void add_script(const ecs::Entity& entity, const std::filesystem::path& file);
        void add_new_script();

        struct NewScript {
            ecs::Entity owner;
            std::filesystem::path file;
            u32 revision{0};
        };

        EditorFileDialogs m_file_dialogs;
        std::unique_ptr<resources::AsyncModelLoader> m_model_loader;
        std::map<u64, ModelReady> m_models_on_the_way;
        std::unique_ptr<IconRegistry> m_icons;
        std::unique_ptr<ShaderWatcher> m_shader_watcher;
        u32 m_shader_revision{0};

        std::unique_ptr<GameCode> m_code;
        std::optional<NewScript> m_new_script;
        PrefabWatcher m_prefab_watcher;
        runtime::Simulation m_simulation;
        PlayState m_play_state{PlayState::Editing};
        std::optional<SceneSnapshot> m_scene_snapshot;
        bool m_is_about_to_play{false};

        struct Opening {
            std::filesystem::path path;
            std::unique_ptr<scene::SceneLoading> loading;
            bool is_remembered{false};
            bool is_shown{false};
        };

        std::optional<Opening> m_opening;

        ProjectManager m_projects;
        std::filesystem::path m_scene_path;
        Guests m_guests{*this};
        EntityRequest m_entity_request;
        std::string m_import_folder;
        std::optional<std::filesystem::path> m_project_folder;

        Vector3 m_creation_point{};
        Selection m_selection;
        CommandStack m_commands;
        TerrainBrush m_terrain_brush;
        Notifications m_notifications;
        EditorEvents m_events;
    };
} // namespace star::editor
