#include "editor_window.hpp"

#include "core/asset_importer.hpp"
#include "core/gltf_import.hpp"
#include "core/icon_registry.hpp"
#include "layers/editor_ui_layer.hpp"
#include "scenes/sample_scene.hpp"
#include "star/application/application.hpp"
#include "star/resources/import/gltf_importer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/scene_manager.hpp"

namespace star::editor {
    EditorWindow::EditorWindow() : AppWindow("Star Engine Editor") {}

    EditorWindow::~EditorWindow() = default;

    scene::Scene& EditorWindow::scene() const {
        return *scenes().active_scene();
    }

    IconRegistry& EditorWindow::icons() {
        return *m_icons;
    }

    bool EditorWindow::on_initialize() {
        auto& scene = scenes().create_scene("MainScene");
        scene.world().enable_explorer();
        build_empty_scene(scene);

        m_icons = std::make_unique<IconRegistry>(resources());
        m_model_loader =
            std::make_unique<resources::AsyncModelLoader>(application::Application::instance().jobs(), resources());
        push_overlay(std::make_unique<EditorUILayer>(*this));

        if (const auto& recent = m_projects.recent(); !recent.empty())
            open_project(std::filesystem::path{recent.front()});
        update_window_title();
        return true;
    }

    void EditorWindow::on_shutdown() {
        m_commands.clear();
        m_scene_snapshot.reset();
        m_model_loader.reset();
    }

    void EditorWindow::on_update(const f32 delta_time) {
        set_render_interpolation(m_play_state == PlayState::Playing);
        m_notifications.update(delta_time);
        collect_file_requests();
        collect_imported_models();
    }

    void EditorWindow::on_fixed_update(const f32 fixed_dt) {
        if (m_play_state == PlayState::Playing)
            m_physics.update(scene().world(), fixed_dt);
    }

    void EditorWindow::collect_file_requests() {
        for (const auto& [request, path] : m_file_dialogs.poll()) {
            switch (request) {
                case FileRequest::Model:
                    import_model(path);
                    break;
                case FileRequest::Environment:
                    load_environment(path);
                    break;
                case FileRequest::Scene:
                    open_scene(path);
                    break;
            }
        }
    }

    void EditorWindow::collect_imported_models() {
        for (const auto& [id, path, model] : m_model_loader->poll()) {
            if (model)
                instantiate_model(scene(), *model);
            else
                m_notifications.error("The model was not imported", describe(model.error()));
        }
    }

    void EditorWindow::open_file_dialog(const FileRequest request) {
        m_file_dialogs.open(request, &window());
    }

    void EditorWindow::load_environment(const std::filesystem::path& path) {
        const auto* project = m_projects.active();
        if (!project)
            return;

        const auto name = import_asset(*project, path, project::layout::ENVIRONMENTS);
        if (!name) {
            m_notifications.error("The environment was not imported", describe(name.error()));
            return;
        }

        const auto environment = resources().load_texture({.name = *name}, resources::TextureUse::Environment);
        if (!environment) {
            m_notifications.error("The environment was not loaded", describe(environment.error()));
            return;
        }
        scene().render_settings().environment = *environment;
    }

    void EditorWindow::import_model(const std::filesystem::path& path) {
        const auto* project = m_projects.active();
        if (!project)
            return;

        const auto dependencies = resources::gltf_dependencies(path);
        if (!dependencies) {
            m_notifications.error("The model was not imported", describe(dependencies.error()));
            return;
        }

        const auto name = import_asset(*project, path, project::layout::MODELS, *dependencies);
        if (!name) {
            m_notifications.error("The model was not imported", describe(name.error()));
            return;
        }
        m_model_loader->enqueue(project->resolve(*name), *name);
    }

    std::vector<std::string> EditorWindow::imports_in_flight() const {
        return m_model_loader->in_flight_names();
    }

    void EditorWindow::play() {
        if (m_play_state == PlayState::Editing) {
            m_scene_snapshot.emplace(scene());
            m_events.publish(PlayStarted{});
        }
        m_play_state = PlayState::Playing;
    }

    void EditorWindow::pause() {
        if (m_play_state == PlayState::Playing)
            m_play_state = PlayState::Paused;
        else if (m_play_state == PlayState::Paused)
            m_play_state = PlayState::Playing;
    }

    void EditorWindow::stop() {
        if (m_play_state == PlayState::Editing)
            return;

        m_physics.reset(scene().world());
        m_scene_snapshot->restore();
        m_scene_snapshot.reset();
        m_play_state = PlayState::Editing;
        m_selection.clear();
        m_events.publish(PlayStopped{});
    }

    bool EditorWindow::create_project(const std::filesystem::path& parent_dir, const std::string_view name) {
        if (const auto created = m_projects.create(parent_dir, name); !created) {
            m_notifications.error("The project was not created", describe(created.error()));
            return false;
        }

        const auto& project = *m_projects.active();
        enter_project(project);
        reset_scene();
        build_sample_scene(scene(), resources());
        enter_scene(project.resolve(project.default_scene()));
        return save_scene();
    }

    bool EditorWindow::open_project(const std::filesystem::path& path) {
        if (const auto opened = m_projects.open(path); !opened) {
            m_notifications.error("The project was not opened", describe(opened.error()));
            return false;
        }

        const auto& project = *m_projects.active();
        enter_project(project);
        if (project.default_scene().empty() || !load_scene(project.resolve(project.default_scene())))
            new_scene();
        return true;
    }

    void EditorWindow::enter_project(const project::Project& project) {
        m_model_loader->discard();
        resources().set_asset_root(project.root());
    }

    void EditorWindow::leave_scene() {
        stop();
        m_selection.clear();
    }

    void EditorWindow::enter_scene(std::filesystem::path path) {
        m_scene_path = std::move(path);
        update_window_title();
        m_events.publish(SceneLoaded{});
    }

    void EditorWindow::reset_scene() {
        leave_scene();
        for (const auto& entity : scene().root().children())
            entity.destroy();
        scene().render_settings() = {};
    }

    void EditorWindow::new_scene() {
        reset_scene();
        build_empty_scene(scene());
        enter_scene({});
    }

    bool EditorWindow::load_scene(const std::filesystem::path& path) {
        leave_scene();
        const auto report = scene::load_scene(scene(), path, resources());
        if (!report) {
            m_notifications.error("The scene was not opened", describe(report.error()));
            return false;
        }

        enter_scene(path);
        if (!report->problems.empty())
            m_notifications.warn("The scene opened with problems", report->problems);
        return true;
    }

    bool EditorWindow::open_scene(const std::filesystem::path& path) {
        if (!load_scene(path))
            return false;
        remember_scene(path);
        return true;
    }

    bool EditorWindow::save_scene() {
        if (m_play_state != PlayState::Editing) {
            m_notifications.error("The scene was not saved", "Stop playing before saving");
            return false;
        }
        const auto* project = m_projects.active();
        if (!project)
            return false;

        const auto path = m_scene_path.empty()
                              ? project->scenes_dir() / (scene().name() + std::string{project::layout::SCENE_EXTENSION})
                              : m_scene_path;
        if (const auto saved = scene::save_scene(scene(), path, resources()); !saved) {
            m_notifications.error("The scene was not saved", describe(saved.error()));
            return false;
        }

        m_scene_path = path;
        update_window_title();
        remember_scene(path);
        m_notifications.info("Scene saved");
        return true;
    }

    void EditorWindow::remember_scene(const std::filesystem::path& path) {
        if (const auto saved = m_projects.set_default_scene(path); !saved)
            m_notifications.error("The project was not updated", describe(saved.error()));
    }

    void EditorWindow::update_window_title() const {
        const auto* project = m_projects.active();
        std::string title = project ? project->name() + "  —  Star Engine" : "Star Engine Editor";
        title += "  —  " + (m_scene_path.empty() ? scene().name() : m_scene_path.stem().string());
        window().set_title(title);
    }
} // namespace star::editor
