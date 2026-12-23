#include "star/runtime/simulation.hpp"

#include <filesystem>

#include "star/core/logger.hpp"
#include "star/project/project.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/runtime/collision_meshes.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/scene_serializer.hpp"

namespace star::runtime {
    static std::string scene_file(const std::string& name) {
        std::filesystem::path file{name};
        if (file.extension() != project::layout::SCENE_EXTENSION)
            file += project::layout::SCENE_EXTENSION;
        if (file.empty() || *file.begin() != project::layout::ASSETS)
            file = project::layout::SCENES / file;
        return file.generic_string();
    }

    void Simulation::start(scene::Scene& scene, resources::ResourceManager& resources, scripting::ScriptHost* scripts) {
        stop();
        m_scene = &scene;
        m_resources = &resources;
        m_scripts = scripts;
        m_physics.take_meshes_from(resources, &meshes_shown_by);
        begin();
    }

    void Simulation::begin() {
        m_physics.settle(m_scene->world());
        m_animation.rewind(m_scene->world());
        m_audio.begin();
        if (m_scripts)
            m_scripts->begin({.scene = m_scene,
                              .physics = &m_physics,
                              .animation = &m_animation,
                              .audio = &m_audio,
                              .overlay = &m_overlay,
                              .resources = m_resources,
                              .input = m_input,
                              .screens = m_screens});
    }

    void Simulation::stop() {
        if (!m_scene)
            return;
        if (m_scripts)
            m_scripts->end();
        m_physics.reset();
        m_audio.end();
        m_overlay.clear();
        m_scene = nullptr;
    }

    void Simulation::set_paused(const bool is_paused) {
        if (m_scene)
            m_audio.set_paused(is_paused);
    }

    void Simulation::fixed_update(const f32 fixed_dt) {
        if (!m_scene)
            return;
        m_overlay.begin_fixed_step();
        m_times.measure(Stage::Physics, [&] { m_physics.settle(m_scene->world()); });
        if (m_scripts)
            m_times.measure(Stage::Scripts, [&] { m_scripts->fixed_update(fixed_dt); });
        m_times.measure(Stage::Physics, [&] { m_physics.update(m_scene->world(), fixed_dt); });
        if (m_scripts)
            m_times.measure(Stage::Scripts, [&] { m_scripts->send(m_physics.take_contacts()); });
    }

    void Simulation::update(const f32 delta_time, const f32 alpha) {
        if (!m_scene)
            return;
        m_overlay.begin_frame(delta_time);
        m_times.measure(Stage::Physics, [&] { m_physics.blend(m_scene->world(), alpha); });
        if (m_scripts) {
            m_times.measure(Stage::Scripts, [&] { m_scripts->update(delta_time); });
            if (const auto next = m_scripts->take_requested_scene(); !next.empty())
                open_scene(next);
        }
        m_times.measure(Stage::Animation, [&] { m_animation.update(m_scene->world(), *m_resources, delta_time); });
        if (m_scripts)
            m_times.measure(Stage::Scripts, [&] { m_scripts->send(m_animation.take_events()); });
        m_times.measure(Stage::Sound, [&] { m_audio.update(m_scene->world(), *m_resources); });
    }

    void Simulation::open_scene(const std::string& name) {
        const auto file = scene_file(name);
        auto document = m_resources->load_document(resources::AssetKind::Scene, file);
        if (!document) {
            STAR_LOG_ERROR(LogCategory::Game, "The scene was not opened. {}", describe(document.error()));
            return;
        }

        if (m_scripts)
            m_scripts->end();
        m_physics.reset();
        m_audio.leave_scene();
        m_overlay.clear();
        const auto report = scene::deserialize_scene(*m_scene, std::move(*document), *m_resources);
        if (!report)
            STAR_LOG_ERROR(LogCategory::Game, "The scene was not opened. {}: {}", file, describe(report.error()));
        else
            for (const auto& problem : report->problems)
                STAR_LOG_WARN(LogCategory::Game, "{}: {}", file, problem);
        begin();
    }

    void Simulation::listen_to(const scripting::GameInput& input) {
        m_input = input;
        if (m_scripts && m_scene)
            m_scripts->listen_to(input);
    }

    bool Simulation::locks_mouse() const noexcept {
        return m_scripts && m_scripts->locks_mouse();
    }

    bool Simulation::wants_to_quit() const noexcept {
        return m_scripts && m_scripts->wants_to_quit();
    }
} // namespace star::runtime
