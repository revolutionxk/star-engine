#include "editor_window.hpp"

#include <algorithm>
#include <array>
#include <chrono>

#include "core/asset_importer.hpp"
#include "core/carried.hpp"
#include "core/commands/prefab_commands.hpp"
#include "core/gltf_import.hpp"
#include "core/graph_edits.hpp"
#include "core/icon_registry.hpp"
#include "core/preferences.hpp"
#include "core/presets.hpp"
#include "core/visuals.hpp"
#include "scenes/sample_scene.hpp"
#include "star/animation/components/animator.hpp"
#include "star/application/application.hpp"
#include "star/audio/components/sound_source.hpp"
#include "star/core/file.hpp"
#include "star/core/text.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/ecs/dynamic_component.hpp"
#include "star/graphics/device_context.hpp"
#include "star/platform/system.hpp"
#include "star/publish/game_exporter.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/rendering/particle_system.hpp"
#include "star/rendering/renderer.hpp"
#include "star/resources/import/gltf_importer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/sound/sound_asset.hpp"
#include "star/scene/components/prefab_instance.hpp"
#include "star/scene/prefab_library.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/scene_manager.hpp"
#include "star/ui/ui.hpp"
#include "ui/editor_ui.hpp"

namespace star::editor {
    constexpr std::array<std::string_view, 5> TEXTURE_EXTENSIONS{".png", ".jpg", ".jpeg", ".tga", ".cube"};
    constexpr std::chrono::milliseconds TIME_TO_UPLOAD{6};

    const char* name_of(const PlayState state) {
        switch (state) {
            case PlayState::Playing:
                return "playing";
            case PlayState::Paused:
                return "paused";
            case PlayState::Editing:
                break;
        }
        return "editing";
    }

    EditorWindow::EditorWindow() : AppWindow({.title = "Star Engine", .title_bar = platform::TitleBar::Custom}) {}

    EditorWindow::~EditorWindow() = default;

    scene::Scene& EditorWindow::scene() const {
        return *scenes().active_scene();
    }

    IconRegistry& EditorWindow::icons() {
        return *m_icons;
    }

    bool EditorWindow::on_initialize() {
        resources().compile_shaders_aside();
        renderer().start_gradually();
        auto& scene = scenes().create_scene("MainScene");
        scene.world().enable_explorer();
        build_empty_scene(scene);

        m_icons = std::make_unique<IconRegistry>(resources());
        m_shader_watcher = std::make_unique<ShaderWatcher>(
            resources(), [this](const auto& name, const auto& result, const bool is_new) {
                ++m_shader_revision;
                const auto shader = std::filesystem::path{name}.stem().string();
                if (result && !is_new)
                    m_notifications.info("Reloaded the shader " + shader);
                else if (!result)
                    m_notifications.error("The shader " + shader + " has an error", result.error().detail);
            });
        m_code = std::make_unique<GameCode>(resources(), m_notifications);
        m_model_loader =
            std::make_unique<resources::AsyncModelLoader>(application::Application::instance().jobs(), resources());
        push_overlay(std::make_unique<EditorUi>(*this));
        window().set_close_callback([this] { return can_leave_scene(); });
        window().set_drop_callback([this](const std::filesystem::path& path) { import_file(path); });

        const auto& asked = application::Application::instance().config().command_line_args.positional();
        const auto& recent = m_projects.recent();
        if (!asked.empty())
            open_project(std::filesystem::absolute(asked.front()));
        else if (!recent.empty() && Preferences::load(Preferences::file()).reopen_project)
            open_project(std::filesystem::path{recent.front()});
        update_window_title();
        return true;
    }

    void EditorWindow::on_shutdown() {
        m_opening.reset();
        m_simulation.stop();
        m_commands.clear();
        m_scene_snapshot.reset();
        m_model_loader.reset();
    }

    void EditorWindow::on_update(const f32 delta_time) {
        const auto* project = m_projects.active();
        application::Application::instance().game_loop().set_fixed_rate(project ? project->settings().physics_rate
                                                                                : physics::DEFAULT_STEP_RATE);
        m_notifications.update(delta_time);
        window().set_edited(has_unsaved_changes());
        collect_file_requests();
        collect_imported_models();
        show_captured_frame();
        if (project)
            m_shader_watcher->update(project->root(), delta_time);
        m_code->update(delta_time);
        m_guests.update(delta_time);
        continue_opening();
        if (m_is_about_to_play && !m_opening && !m_code->is_compiling())
            start_playing();
        add_new_script();
        if (project && m_play_state == PlayState::Editing)
            m_prefab_watcher.update(project->root(), scene(), resources(), delta_time);
    }

    void EditorWindow::on_fixed_update(const f32 fixed_dt) {
        if (m_play_state == PlayState::Playing)
            m_simulation.fixed_update(fixed_dt);
    }

    void EditorWindow::on_frame(const f32 delta_time, const f32 alpha) {
        if (m_play_state == PlayState::Editing) {
            m_simulation.animation().update(scene().world(), resources(), 0.0f);
            m_simulation.audio().update_preview();
        }
        if (m_play_state != PlayState::Playing)
            return;
        m_simulation.update(delta_time, alpha);
        if (m_simulation.wants_to_quit())
            stop();
    }

    void EditorWindow::mirror_scripts(const ecs::Entity& entity) const {
        if (auto* scripts = m_code->scripts(); scripts && m_play_state != PlayState::Editing)
            scripts->mirror(entity);
    }

    void EditorWindow::collect_file_requests() {
        for (const auto& [request, path] : m_file_dialogs.poll()) {
            switch (request) {
                case FileRequest::Model:
                    offer_model(path);
                    break;
                case FileRequest::Environment:
                    load_environment(path);
                    break;
                case FileRequest::Scene:
                    open_scene(path);
                    break;
                case FileRequest::Project:
                    open_project(path);
                    break;
                case FileRequest::NewProjectFolder:
                    m_project_folder = path;
                    break;
            }
        }
    }

    void EditorWindow::collect_imported_models() {
        for (const auto& [id, path, model] : m_model_loader->poll()) {
            if (!model)
                m_notifications.error("The model was not imported", describe(model.error()));
            if (const auto waiting = m_models_on_the_way.extract(id))
                waiting.mapped()(model ? &*model : nullptr);
        }
    }

    void EditorWindow::open_file_dialog(const FileRequest request) {
        m_file_dialogs.open(request, &window());
    }

    void EditorWindow::load_environment(const std::filesystem::path& path) {
        const auto* project = m_projects.active();
        if (!project)
            return;

        const auto name = import_asset(*project, path, import_folder(project::layout::ENVIRONMENTS));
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
        mark_changed();
    }

    std::string EditorWindow::import_folder(const std::string_view usual) const {
        return m_import_folder.empty() ? std::string{usual} : m_import_folder;
    }

    std::expected<std::string, std::string> EditorWindow::bring_model(const std::filesystem::path& path) const {
        const auto dependencies = resources::gltf_dependencies(path);
        if (!dependencies)
            return std::unexpected(describe(dependencies.error()));
        auto name = import_asset(*m_projects.active(), path, import_folder(project::layout::MODELS), *dependencies);
        if (!name)
            return std::unexpected(std::string{describe(name.error())});
        return *std::move(name);
    }

    void EditorWindow::keep_model(const std::filesystem::path& path) {
        if (const auto name = bring_model(path))
            m_events.publish(AssetAdded{*name});
        else
            m_notifications.error("The model was not imported", name.error());
    }

    void EditorWindow::offer_model(const std::filesystem::path& path) {
        const auto* project = m_projects.active();
        if (!project)
            return;
        const auto place = project->to_relative(path);
        const bool is_kept = *place.begin() == project::layout::ASSETS;
        if (is_kept)
            import_model(path);
        else
            m_events.publish(ModelOffered{path});
    }

    void EditorWindow::load_model(const std::filesystem::path& path, ModelReady ready) {
        const auto* project = m_projects.active();
        if (!project)
            return;
        const auto refuse = [&](const std::string& reason) {
            m_notifications.error("The model was not imported", reason);
            ready(nullptr);
        };

        const auto name = bring_model(path);
        if (!name)
            return refuse(name.error());
        m_models_on_the_way.emplace(m_model_loader->enqueue(project->resolve(*name), *name), std::move(ready));
    }

    void EditorWindow::import_model(const std::filesystem::path& path, const ecs::Entity& parent) {
        load_model(path, [this, parent](const resources::ImportedModel* model) {
            if (!model)
                return;
            const auto added = instantiate_model(scene(), *model, parent.is_valid() ? parent : scene().root());
            m_commands.push(
                std::make_unique<AddEntityCommand>(scene().world(), added, "Add " + std::string{added.name()}));
            m_selection.select(added);
        });
    }

    Handle<resources::Material> EditorWindow::load_material(const std::string& name) {
        const auto loaded = resources().load_material({.name = name});
        if (!loaded)
            m_notifications.error("The material was not loaded", describe(loaded.error()));
        return loaded.value_or({});
    }

    void EditorWindow::drop_on(const ecs::Entity& entity, const std::string& asset) {
        const auto path = m_projects.active()->resolve(asset);
        const auto extension = lowercase(path.extension().string());
        if (extension == ".glb" || extension == ".gltf")
            import_model(path, entity);
        else if (extension == project::layout::PREFAB_EXTENSION) {
            const auto owner = entity.is_valid() ? entity : scene().root();
            if (const auto added = spawn_prefab(asset, owner); added.is_valid()) {
                m_commands.push(
                    std::make_unique<AddEntityCommand>(scene().world(), added, "Add " + std::string{added.name()}));
                m_selection.select(added);
            }
        } else if (extension == project::layout::GRAPH_EXTENSION)
            give_graph(entity, asset);
        else if (resources::is_sound(asset))
            give_sound(entity, asset);
        else if (extension != project::layout::MATERIAL_EXTENSION)
            m_notifications.error("This can't go on an entity", "Drop a prefab, a material, a model or a sound");
        else if (!entity.is_valid() || !entity.has<components::MeshRenderer>())
            m_notifications.error("The material was not applied", "Drop it on an entity that has a mesh");
        else if (const auto material = load_material(asset); material.is_valid())
            m_commands.push(wear_material(entity, material));
    }

    static ecs::Entity animated_in(const ecs::Entity& entity) {
        if (!entity.is_valid() || entity.has<components::Animator>())
            return entity;
        for (const auto& child : entity.children())
            if (const auto found = animated_in(child); found.is_valid())
                return found;
        return {};
    }

    void EditorWindow::give_graph(const ecs::Entity& animated, const std::string& asset) {
        const auto entity = animated_in(animated);
        if (!entity.is_valid()) {
            m_notifications.error("The animation graph was not used", "Drop it on an entity that has an Animator");
            return;
        }
        const auto graph = resources().load_animation_graph({.name = asset});
        if (!graph) {
            m_notifications.error("The animation graph was not loaded", describe(graph.error()));
            return;
        }
        auto after = *entity.get<components::Animator>();
        after.graph = *graph;
        const auto type = reflection::id_of<components::Animator>();
        m_commands.push(std::make_unique<SetComponentCommand>(entity, type, clone_component(entity, type),
                                                              std::move(after), "Use an animation graph"));
    }

    std::string EditorWindow::create_graph(const resources::AssetId& rig, const std::string& clip) {
        const auto& project = *m_projects.active();
        const auto model = std::filesystem::path{rig.name.substr(0, rig.name.find('#'))}.stem().string();
        const auto file = project::free_path(project.root() / project::layout::ANIMATIONS,
                                             model.empty() ? "Animation" : model, project::layout::GRAPH_EXTENSION);
        const resources::AnimationGraph graph{.model = rig, .graph = graph_with_clip(clip)};
        std::error_code failure;
        std::filesystem::create_directories(file.parent_path(), failure);
        if (!failure)
            failure = write_file(file, graph_to_json(graph).dump(4));
        if (failure) {
            m_notifications.error("The animation graph was not created", failure.message());
            return {};
        }
        return project.to_relative(file).generic_string();
    }

    std::string EditorWindow::create_terrain(const resources::Terrain& terrain) {
        const auto& project = *m_projects.active();
        const auto file = project::free_path(project.root() / project::layout::TERRAINS, scene_title(),
                                             project::layout::TERRAIN_EXTENSION);
        const auto bytes = encode_terrain(terrain);
        std::error_code failure;
        std::filesystem::create_directories(file.parent_path(), failure);
        if (!failure)
            failure = write_file(file, {reinterpret_cast<const char*>(bytes.data()), bytes.size()});
        if (failure) {
            m_notifications.error("The terrain was not created", failure.message());
            return {};
        }
        return project.to_relative(file).generic_string();
    }

    std::string EditorWindow::create_sound(const std::string& clip) {
        const auto& project = *m_projects.active();
        const auto file =
            project::free_path(project.root() / project::layout::SOUNDS, std::filesystem::path{clip}.stem().string(),
                               project::layout::SOUND_EXTENSION);
        const auto loaded = resources().load_sound_clip({.name = clip});
        std::error_code failure;
        std::filesystem::create_directories(file.parent_path(), failure);
        if (loaded && !failure)
            failure = write_file(file, resources::sound_to_json({.clips = {*loaded}}, resources()).dump(4));
        if (!loaded || failure) {
            m_notifications.error("The sound was not created", loaded ? failure.message() : describe(loaded.error()));
            return {};
        }
        return project.to_relative(file).generic_string();
    }

    ecs::Entity EditorWindow::spawn_sound(const std::string& asset, const ecs::Entity& parent) {
        const auto sound = resources().load_sound({.name = asset});
        if (!sound) {
            m_notifications.error("The sound was not added", describe(sound.error()));
            return {};
        }
        const auto entity = scene().create_entity(std::filesystem::path{asset}.stem().string(), parent);
        entity.set(components::Transform{});
        entity.set(components::SoundSource{.sound = *sound});
        return entity;
    }

    void EditorWindow::give_sound(const ecs::Entity& entity, const std::string& asset) {
        if (!entity.is_valid()) {
            if (const auto added = spawn_sound(asset, scene().root()); added.is_valid()) {
                m_commands.push(
                    std::make_unique<AddEntityCommand>(scene().world(), added, "Add " + std::string{added.name()}));
                m_selection.select(added);
            }
            return;
        }
        const auto sound = resources().load_sound({.name = asset});
        if (!sound) {
            m_notifications.error("The sound was not used", describe(sound.error()));
            return;
        }
        const auto type = reflection::id_of<components::SoundSource>();
        const auto* source = entity.get<components::SoundSource>();
        const auto before = source ? *source : components::SoundSource{};
        auto after = before;
        after.sound = *sound;
        std::vector<std::unique_ptr<Command>> steps;
        if (!source)
            steps.push_back(std::make_unique<AddComponentCommand>(entity, type, ""));
        steps.push_back(std::make_unique<SetComponentCommand>(entity, type, before, after, ""));
        m_commands.push(std::make_unique<GroupCommand>(std::move(steps), "Use a sound"));
    }

    void EditorWindow::hear(const std::string& asset) {
        auto& audio = m_simulation.audio();
        const auto sound = resources().load_sound({.name = asset});
        if (!sound)
            m_notifications.error("The sound can't be played", describe(sound.error()));
        else if (audio.is_previewing(*sound))
            audio.stop_preview();
        else
            audio.preview(*sound, resources());
    }

    bool EditorWindow::is_heard(const std::string& asset) {
        return m_simulation.audio().is_previewing(resources().find<resources::Sound>(asset));
    }

    void EditorWindow::add_script(const ecs::Entity& entity, const std::filesystem::path& file) {
        const auto name = file.stem().string();
        const auto type = m_code->find_script(name);
        if (!type)
            m_notifications.error("The script was not added",
                                  "There is no script named " + name + " in " + file.filename().string());
        else if (entity.is_valid() && !component_info(*type)->has(entity))
            m_commands.push(std::make_unique<AddComponentCommand>(entity, *type, "Add " + readable_name(name)));
    }

    void EditorWindow::create_script(const std::string& name, const ecs::Entity& owner) {
        const auto created = m_code->create_script(name);
        if (!created) {
            m_notifications.error("The script was not created", created.error());
            return;
        }
        m_new_script = {.owner = owner, .file = *created, .revision = m_code->revision()};
        m_code->edit(created->stem().string());
    }

    void EditorWindow::add_new_script() {
        if (!m_new_script || m_new_script->revision == m_code->revision())
            return;
        const auto [owner, file, revision] = *std::exchange(m_new_script, std::nullopt);
        if (owner.is_valid())
            add_script(owner, file);
    }

    void EditorWindow::create_prefab(const ecs::Entity& entity, std::filesystem::path folder) {
        const auto& project = *m_projects.active();
        if (scene::instance_of(entity).is_valid() && scene::instance_of(entity) != entity) {
            m_notifications.error("The prefab was not created", "This entity is already a part of another prefab");
            return;
        }
        if (folder.empty())
            folder = project.resolve(project::layout::PREFABS);

        std::vector<SavedEntity> before;
        save_subtree(entity, before);
        scene::name_parts(entity);
        const std::string name{entity.name()};
        const auto file = project::free_path(folder, publish::file_name_for(name), project::layout::PREFAB_EXTENSION);
        std::error_code ec;
        std::filesystem::create_directories(folder, ec);
        if (const auto error = write_file(file, scene::write_new_prefab(scene(), entity, resources()).dump(2))) {
            m_notifications.error("The prefab was not created", error.message());
            return;
        }
        const auto asset = resources().resolve({.name = project.to_relative(file).generic_string()});
        entity.set(components::PrefabInstance{.prefab = asset.value_or(resources::AssetId{})});
        m_commands.push(
            std::make_unique<ReplaceSubtreeCommand>(scene().world(), std::move(before), "Create the prefab " + name));
        m_notifications.info("Created " + file.filename().string());
    }

    ecs::Entity EditorWindow::spawn_prefab(const std::string& asset, const ecs::Entity& parent) {
        if (is_editing_prefab() && m_projects.active()->to_relative(m_scene_path).generic_string() == asset) {
            m_notifications.error("The prefab was not added", "A prefab can't contain itself");
            return {};
        }
        const auto id = resources().resolve({.name = asset}).value_or(resources::AssetId{.name = asset});
        const auto spawned = scene::spawn_prefab(scene(), id, parent);
        if (!spawned)
            m_notifications.error("The prefab was not added", describe(spawned.error()));
        return spawned.value_or(ecs::Entity{});
    }

    void EditorWindow::open_prefab_of(const ecs::Entity& instance) {
        const auto asset = resources().resolve(instance.get<components::PrefabInstance>()->prefab);
        if (asset)
            open_scene(m_projects.active()->resolve(asset->name));
    }

    void EditorWindow::apply_prefab(const ecs::Entity& instance) {
        const auto asset = resources().resolve(instance.get<components::PrefabInstance>()->prefab);
        const auto file = asset ? m_projects.active()->resolve(asset->name) : std::filesystem::path{};
        const auto old = asset ? read_file(file) : std::nullopt;
        if (!old) {
            m_notifications.error("The changes were not applied", "The file of this prefab is missing");
            return;
        }
        std::vector<SavedEntity> before;
        save_subtree(instance, before);
        scene::name_parts(instance);
        auto text = scene::write_changed_prefab(scene(), instance, resources()).dump(2);
        const auto label = "Apply to the prefab " + file.stem().string();
        std::vector<std::unique_ptr<Command>> steps;
        steps.push_back(std::make_unique<ReplaceSubtreeCommand>(scene().world(), std::move(before), label));
        steps.push_back(std::make_unique<WritePrefabCommand>(
            scene(), resources(), file, std::string{old->begin(), old->end()}, std::move(text), label));
        m_commands.push(std::make_unique<GroupCommand>(std::move(steps), label));
    }

    void EditorWindow::revert_prefab(const ecs::Entity& instance) {
        std::vector<SavedEntity> before;
        save_subtree(instance, before);
        scene::revert_instance(scene(), instance, resources());
        m_commands.push(std::make_unique<ReplaceSubtreeCommand>(scene().world(), std::move(before),
                                                                "Revert " + std::string{instance.name()}));
    }

    void EditorWindow::unpack_prefab(const ecs::Entity& instance) {
        std::vector<SavedEntity> before;
        save_subtree(instance, before);
        scene::unpack_instance(instance);
        m_commands.push(std::make_unique<ReplaceSubtreeCommand>(scene().world(), std::move(before),
                                                                "Unpack " + std::string{instance.name()}));
    }

    void EditorWindow::import_file(const std::filesystem::path& path) {
        const auto extension = lowercase(path.extension().string());
        const auto* project = m_projects.active();
        if (extension == project::layout::PROJECT_EXTENSION)
            open_project(path);
        else if (extension == ".glb" || extension == ".gltf")
            offer_model(path);
        else if (extension == ".hdr")
            load_environment(path);
        else if (project && std::ranges::contains(TEXTURE_EXTENSIONS, extension)) {
            if (const auto name = import_asset(*project, path, import_folder(project::layout::TEXTURES)))
                m_notifications.info("Imported " + *name);
            else
                m_notifications.error("The picture was not imported", describe(name.error()));
        } else if (project && resources::is_sound_file(path.filename().string())) {
            if (const auto name = import_asset(*project, path, import_folder(project::layout::SOUNDS)))
                m_notifications.info("Imported " + *name);
            else
                m_notifications.error("The sound was not imported", describe(name.error()));
        } else
            m_notifications.error("This file was not imported",
                                  "Drop a .glb or .gltf model, an .hdr environment, a picture or a sound");
    }

    void EditorWindow::follow_moved_file(const std::filesystem::path& from, const std::filesystem::path& to) {
        const auto& project = *m_projects.active();
        const auto old_name = project.to_relative(from).generic_string();
        const auto new_name = project.to_relative(to).generic_string();
        resources().follow_moved_file(old_name, new_name);

        if (const auto* asset = m_selection.asset())
            if (auto moved = resources::moved_name(*asset, old_name, new_name))
                m_selection.select_asset(std::move(*moved));
        const auto open_scene = project.to_relative(m_scene_path).generic_string();
        if (const auto moved = resources::moved_name(open_scene, old_name, new_name)) {
            m_scene_path = project.resolve(*moved);
            update_window_title();
        }
        if (const auto moved = resources::moved_name(project.default_scene(), old_name, new_name))
            remember_scene(project.resolve(*moved));
        m_events.publish(AssetMoved{});
    }

    void EditorWindow::open_asset(const std::filesystem::path& path) {
        const auto extension = lowercase(path.extension().string());
        if (extension == project::layout::SCENE_EXTENSION || extension == project::layout::PREFAB_EXTENSION)
            open_scene(path);
        else if (extension == project::layout::MATERIAL_EXTENSION)
            m_selection.select_asset(m_projects.active()->to_relative(path).generic_string());
        else if (resources::is_sound(path.filename().string()))
            hear(m_projects.active()->to_relative(path).generic_string());
        else if (extension == project::layout::GRAPH_EXTENSION)
            m_events.publish(GraphOpened{m_projects.active()->to_relative(path).generic_string()});
        else if (extension == ".glb" || extension == ".gltf")
            import_model(path);
        else if (extension == ".hdr")
            load_environment(path);
        else if (extension == project::layout::SHADER_EXTENSION)
            platform::edit_text_file(path);
        else
            platform::show_file(path);
    }

    void EditorWindow::capture_frame() {
        const auto folder = m_projects.active()->cache_dir() / "Captures";
        std::error_code ec;
        std::filesystem::create_directories(folder, ec);
        if (const auto begun = device().context()->capture_frame(folder); !begun)
            m_notifications.error("Could not capture a frame", describe(begun.error()));
    }

    void EditorWindow::show_captured_frame() {
        const auto file = device().context()->take_capture();
        if (!file)
            return;
        m_notifications.info("Captured a frame");
        platform::show_file(*file);
    }

    void EditorWindow::create(const Preset& preset, const ecs::Entity& parent) {
        auto& world = scene().world();
        auto components = preset.components({world, resources()});
        if (preset.is_placed && parent == scene().root())
            for (auto& [type, value] : components)
                if (auto* transform = std::any_cast<components::Transform>(&value))
                    transform->position = m_creation_point;

        auto command = std::make_unique<CreateEntityCommand>(world, preset.name, parent, "Create " + preset.name,
                                                             std::move(components));
        const auto* created = command.get();
        m_commands.push(std::move(command));
        m_selection.select(created->created());
    }

    void EditorWindow::change_sky(const SkyPreset& preset) {
        m_commands.push(apply_sky(scene().world(), scene().root(), preset));
    }

    void EditorWindow::duplicate_selection() {
        const auto selected = m_selection.topmost();
        if (selected.empty())
            return;
        std::vector<ecs::Entity> copies;
        const auto label = "Duplicate " + title_of(selected);
        m_commands.group(label, [&] {
            for (const auto& entity : selected) {
                auto command = std::make_unique<DuplicateEntityCommand>(scene().world(), entity, label);
                const auto* copy = command.get();
                m_commands.push(std::move(command));
                copies.push_back(copy->created());
            }
        });
        m_selection.select(std::move(copies));
    }

    void EditorWindow::delete_selection() {
        const auto selected = m_selection.topmost();
        const auto label = "Delete " + title_of(selected);
        m_commands.group(label, [&] {
            for (const auto& entity : selected)
                m_commands.push(std::make_unique<DestroyEntityCommand>(scene().world(), entity, label));
        });
    }

    bool EditorWindow::can_leave_scene() {
        if (!has_unsaved_changes() || !m_projects.active())
            return true;
        static constexpr std::array ANSWERS{"Save", "Don't Save", "Cancel"};

        enum : std::size_t {
            SAVE,
            DISCARD
        };

        const auto answer = platform::ask(window(), "Save the changes to " + scene_title() + "?",
                                          "Your changes are lost if you don't save them.", ANSWERS);
        if (answer == SAVE) {
            stop();
            return save_scene();
        }
        return answer == DISCARD;
    }

    std::string EditorWindow::scene_title() const {
        return m_scene_path.empty() ? "New scene" : m_scene_path.stem().string();
    }

    std::vector<std::string> EditorWindow::imports_in_flight() const {
        return m_model_loader->in_flight_names();
    }

    void EditorWindow::play() {
        if (m_play_state != PlayState::Editing) {
            m_simulation.set_paused(false);
            m_play_state = PlayState::Playing;
            return;
        }
        m_is_about_to_play = !m_is_about_to_play;
        if (m_is_about_to_play && !m_opening && m_code->is_current())
            start_playing();
    }

    void EditorWindow::start_playing() {
        m_is_about_to_play = false;
        m_scene_snapshot.emplace(scene());
        m_simulation.audio().stop_preview();
        m_simulation.show_screens_on(ui().game());
        m_simulation.draw_with(renderer());
        m_simulation.set_title(m_projects.active()->name());
        m_simulation.use(m_projects.active()->settings());
        m_simulation.keep_files_in(m_projects.active()->cache_dir());
        m_simulation.set_scene_file(m_projects.active()->to_relative(m_scene_path).generic_string());
        const bool has_guests = m_guests.prepare(m_scene_path);
        m_simulation.play_as(has_guests ? m_guests.part_of_editor() : scripting::NetworkPart::Own);
        m_simulation.start(scene(), resources(), m_code->scripts());
        m_simulation.set_paused(false);
        m_play_state = PlayState::Playing;
        renderer().particles().restart();
        m_events.publish(PlayStarted{});
        if (has_guests)
            m_guests.start();
    }

    void EditorWindow::pause() {
        if (m_play_state == PlayState::Playing)
            m_play_state = PlayState::Paused;
        else if (m_play_state == PlayState::Paused)
            m_play_state = PlayState::Playing;
        m_simulation.set_paused(m_play_state == PlayState::Paused);
    }

    void EditorWindow::step_frame() {
        if (m_play_state != PlayState::Paused)
            return;
        const f32 step = application::Application::instance().game_loop().config().fixed_timestep;
        m_simulation.fixed_update(step);
        m_simulation.update(step, 1.0f);
        if (m_simulation.wants_to_quit())
            stop();
    }

    void EditorWindow::stop() {
        m_is_about_to_play = false;
        if (m_play_state == PlayState::Editing)
            return;

        m_guests.stop();
        m_simulation.stop();
        m_scene_snapshot->restore();
        ecs::ReadContext context{resources()};
        ecs::bring_back_known(scene().world(), context);
        m_scene_snapshot.reset();
        renderer().particles().restart();
        m_play_state = PlayState::Editing;
        m_selection.clear();
        m_events.publish(PlayStopped{});
    }

    bool EditorWindow::create_project(const std::filesystem::path& parent_dir, const std::string_view name) {
        if (!can_leave_scene())
            return false;
        if (const auto created = m_projects.create(parent_dir, name); !created) {
            m_notifications.error("The project was not created", describe(created.error()));
            return false;
        }

        const auto& project = *m_projects.active();
        enter_project(project);
        build_sample_scene(scene(), resources());
        enter_scene(project.resolve(project.default_scene()));
        return save_scene();
    }

    bool EditorWindow::open_project(const std::filesystem::path& path) {
        if (!can_leave_scene())
            return false;
        if (const auto opened = m_projects.open(path); !opened) {
            m_notifications.error("The project was not opened", describe(opened.error()));
            return false;
        }

        const auto& project = *m_projects.active();
        enter_project(project);
        platform::remember_recent_file(project.manifest_path());
        if (project.default_scene().empty())
            start_empty_scene();
        else
            start_opening(project.resolve(project.default_scene()), false);
        return true;
    }

    void EditorWindow::enter_project(const project::Project& project) {
        m_opening.reset();
        reset_scene();
        enter_scene({});
        resources().set_asset_root(project.root());
        m_code->open(project, scene());
    }

    void EditorWindow::start_opening(std::filesystem::path path, const bool is_remembered) {
        stop();
        const bool is_prefab = path.extension() == project::layout::PREFAB_EXTENSION;
        auto loading = std::make_unique<scene::SceneLoading>(
            resources(), [path, is_prefab] { return is_prefab ? scene::read_prefab(path) : scene::read_scene(path); });
        m_opening.emplace(std::move(path), std::move(loading), is_remembered && !is_prefab);
    }

    void EditorWindow::continue_opening() {
        if (!m_opening)
            return;
        if (m_opening->is_shown) {
            if (!renderer().is_starting())
                m_opening.reset();
            return;
        }
        m_opening->loading->update(TIME_TO_UPLOAD);
        if (!m_opening->loading->is_ready() || m_code->is_compiling())
            return;
        const auto path = m_opening->path;
        m_opening->is_shown = show_scene(path, m_opening->loading->take_document());
        if (m_opening->is_shown) {
            renderer().start_gradually();
            if (m_opening->is_remembered)
                remember_scene(path);
        } else if (scene().root().children().empty()) {
            start_empty_scene();
        } else {
            m_opening.reset();
        }
    }

    std::optional<EditorWindow::OpeningState> EditorWindow::opening() const {
        if (!m_opening)
            return std::nullopt;
        auto progress = m_opening->loading->progress();
        auto detail = m_opening->is_shown              ? "Preparing the image"
                      : m_opening->loading->is_ready() ? "Compiling the scripts"
                                                       : std::filesystem::path{progress.name}.filename().string();
        return OpeningState{"Opening " + m_opening->path.stem().string(), std::move(detail), std::move(progress)};
    }

    void EditorWindow::leave_scene() {
        stop();
        m_model_loader->discard();
        m_models_on_the_way.clear();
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
        if (can_leave_scene())
            start_empty_scene();
    }

    void EditorWindow::start_empty_scene() {
        m_opening.reset();
        reset_scene();
        build_empty_scene(scene());
        enter_scene({});
    }

    bool EditorWindow::is_editing_prefab() const {
        return m_scene_path.extension() == project::layout::PREFAB_EXTENSION;
    }

    bool EditorWindow::show_prefab(const std::filesystem::path& path) {
        reset_scene();
        scene().prefabs().use(resources());
        build_empty_scene(scene());
        enter_scene(path);
        const auto name = m_projects.active()->to_relative(path).generic_string();
        const auto id = resources().resolve({.name = name}).value_or(resources::AssetId{.name = name});
        const auto opened = scene::spawn_prefab(scene(), id, scene().root());
        if (!opened) {
            m_notifications.error("The prefab was not opened", describe(opened.error()));
            return false;
        }
        m_selection.select(*opened);
        return true;
    }

    bool EditorWindow::save_prefab() {
        const auto& project = *m_projects.active();
        const auto name = project.to_relative(m_scene_path).generic_string();
        const auto entities = scene().root().children();
        const auto root = std::ranges::find_if(entities, [&](const auto& entity) {
            const auto* instance = entity.template get<components::PrefabInstance>();
            const auto asset = instance ? resources().resolve(instance->prefab) : std::nullopt;
            return asset && asset->name == name;
        });
        if (root == entities.end()) {
            m_notifications.error("The prefab was not saved", "Its entity is not in the scene");
            return false;
        }
        scene::name_parts(*root);
        const auto text = scene::write_changed_prefab(scene(), *root, resources()).dump(2);
        if (const auto error = write_file(m_scene_path, text)) {
            m_notifications.error("The prefab was not saved", error.message());
            return false;
        }
        scene::refresh_instances(scene(), resources());
        m_commands.mark_saved();
        m_notifications.info("Prefab saved");
        return true;
    }

    bool EditorWindow::show_scene(const std::filesystem::path& path, scene::SceneLoading::Document document) {
        if (document && path.extension() == project::layout::PREFAB_EXTENSION)
            return show_prefab(path);
        if (document)
            leave_scene();
        const auto report = std::move(document).and_then([this](nlohmann::json scene) {
            return scene::deserialize_scene(this->scene(), std::move(scene), resources());
        });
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
        if (!can_leave_scene())
            return false;
        start_opening(path, true);
        return true;
    }

    bool EditorWindow::save_scene() {
        if (m_play_state != PlayState::Editing) {
            m_notifications.error("The scene was not saved", "Stop playing before saving");
            return false;
        }
        const auto* project = m_projects.active();
        if (!project || m_opening)
            return false;

        if (is_editing_prefab())
            return save_prefab();
        const auto path = m_scene_path.empty() ? project->new_scene_path(scene().name()) : m_scene_path;
        if (const auto saved = scene::save_scene(scene(), path, resources()); !saved) {
            m_notifications.error("The scene was not saved", describe(saved.error()));
            return false;
        }

        m_scene_path = path;
        m_commands.mark_saved();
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
        window().set_title((project ? project->name() + " - " : "") + scene_title());
    }
} // namespace star::editor
