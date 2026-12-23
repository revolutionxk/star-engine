#include "star/runtime/simulation.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <optional>
#include <ranges>
#include <utility>
#include <vector>

#include "star/core/logger.hpp"
#include "star/physics/components/character_controller.hpp"
#include "star/physics/components/ragdoll.hpp"
#include "star/project/project.hpp"
#include "star/rendering/components/decal.hpp"
#include "star/rendering/components/particles.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/sound/sound_asset.hpp"
#include "star/runtime/collision_meshes.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/scene_serializer.hpp"
#include "star/ui/canvas.hpp"

namespace star::runtime {
    constexpr f32 NEXT_TO_A_WALL = 0.3f;
    constexpr f32 ALMOST_ALL = 0.99f;
    constexpr std::chrono::milliseconds TIME_TO_UPLOAD{2};

    void Simulation::use(const project::GameSettings& settings) {
        m_settings = settings;
        m_physics.use(settings.collision_layers);
        m_controls.use(settings.input_actions);
    }

    void Simulation::keep_files_in(const std::filesystem::path& folder) {
        m_controls.keep_changes_in(folder / "controls.json");
        m_saves = folder / "Saves";
    }

    void Simulation::start(scene::Scene& scene, resources::ResourceManager& resources, scripting::ScriptHost* scripts) {
        stop();
        m_scene = &scene;
        m_resources = &resources;
        m_scripts = scripts;
        m_physics.take_meshes_from(resources, &meshes_shown_by);
        m_physics.take_grounds_from([&resources](const ecs::World& world, std::vector<physics::PlacedGround>& found) {
            grounds_in(world, resources, found);
        });
        begin();
    }

    void Simulation::begin() {
        m_physics.settle(m_scene->world());
        m_navigation.build(m_scene->world(), m_physics.bodies());
        m_animation.rewind(m_scene->world());
        m_audio.begin();
        if (m_screens)
            static_cast<void>(m_screens->take_sounds());
        if (m_scripts)
            m_scripts->begin(services(*m_scene, *m_resources, m_overlay));
    }

    scripting::ScriptServices Simulation::services(scene::Scene& scene, resources::ResourceManager& resources,
                                                   rendering::DebugOverlay& overlay) {
        return {.scene = &scene,
                .physics = &m_physics,
                .navigation = &m_navigation,
                .animation = &m_animation,
                .audio = &m_audio,
                .overlay = &overlay,
                .resources = &resources,
                .input = m_input,
                .screens = m_screens,
                .settings = &m_settings,
                .controls = &m_controls,
                .saves = m_saves.string(),
                .prepare_scene = [this](const std::string& name) { return prepare_scene(name); },
                .loading_progress = [this] { return m_next ? m_next->progress : 1.0f; }};
    }

    rendering::DebugOverlay Simulation::gizmos_of(const std::span<const ecs::Entity> entities, scene::Scene& scene,
                                                  resources::ResourceManager& resources,
                                                  scripting::ScriptHost& scripts) {
        rendering::DebugOverlay drawn;
        scripts.draw_gizmos(entities, services(scene, resources, drawn));
        return drawn;
    }

    void Simulation::stop() {
        if (!m_scene)
            return;
        if (m_scripts)
            m_scripts->end();
        m_navigation.reset();
        m_physics.reset();
        m_audio.end();
        m_overlay.clear();
        m_next.reset();
        m_ahead.clear();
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
            m_times.measure(Stage::Scripts, [&] {
                m_scripts->send(m_physics.take_contacts());
                m_scripts->send_broken_joints(m_physics.take_broken_joints());
            });
    }

    void Simulation::update(const f32 delta_time, const f32 alpha) {
        if (!m_scene)
            return;
        m_overlay.begin_frame(delta_time);
        m_times.measure(Stage::Physics, [&] { m_physics.blend(m_scene->world(), alpha); });
        if (m_scripts) {
            m_times.measure(Stage::Scripts, [&] { m_scripts->update(delta_time); });
            if (const auto next = m_scripts->take_requested_scene(); !next.name.empty())
                ask_for(next);
        }
        continue_loading();
        m_times.measure(Stage::Physics, [&] {
            m_navigation.follow_changes(m_scene->world(), m_physics.bodies(), delta_time);
            m_navigation.move_agents(m_scene->world(), delta_time);
        });
        age_particles(delta_time);
        age_decals(delta_time);
        m_times.measure(Stage::Animation, [&] {
            auto& ragdolls = m_physics.ragdolls();
            ragdolls.forget_missing(m_scene->world());
            m_animation.update(m_scene->world(), *m_resources, delta_time,
                               [&](const ecs::Entity& entity, const resources::Rig& rig, std::vector<Matrix4>& joints) {
                                   ragdolls.pose(entity, rig, joints, delta_time, alpha);
                               });
        });
        if (m_scripts)
            m_times.measure(Stage::Scripts, [&] { m_scripts->send(m_animation.take_events()); });
        m_times.measure(Stage::Sound, [&] {
            play_screen_sounds();
            m_audio.update(m_scene->world(), *m_resources, delta_time,
                           [this](const auto&... way) { return is_sound_blocked(way...); });
        });
    }

    bool Simulation::is_sound_blocked(const Vector3& from, const Vector3& to, const ecs::Entity& ear,
                                      const u64 emitter) const {
        const auto way = to - from;
        const f32 reach = way.length() - NEXT_TO_A_WALL;
        if (reach <= 0.0f)
            return false;
        const auto& world = m_scene->world();
        const auto hit = m_physics.raycast(world, {from, way.normalized()}, reach, {.ignored = ear});
        if (!hit)
            return false;
        const auto body = physics::group_above(hit->entity);
        const bool is_someone = body.has<components::CharacterController>() || hit->entity.has<components::Ragdoll>();
        return !is_someone && !(world.is_alive(emitter) && physics::group_above(world.entity(emitter)) == body);
    }

    static bool has_finished(const ecs::Entity& entity) {
        const auto* particles = entity.get<components::Particles>();
        return (!particles || particles->is_finished()) && std::ranges::all_of(entity.children(), has_finished);
    }

    void Simulation::age_particles(const f32 delta_time) const {
        std::vector<ecs::Entity> finished;
        m_scene->world().each<components::Particles>([&](const ecs::Entity& entity, components::Particles& particles) {
            particles.elapsed += delta_time;
            if (particles.removes_itself && has_finished(entity))
                finished.push_back(entity);
        });
        for (const auto& entity : finished)
            if (entity.is_valid())
                entity.destroy();
    }

    void Simulation::age_decals(const f32 delta_time) const {
        std::vector<ecs::Entity> worn;
        m_scene->world().each<components::Decal>([&](const ecs::Entity& entity, components::Decal& decal) {
            decal.age += delta_time;
            if (decal.lasts > 0.0f && decal.age >= decal.lasts)
                worn.push_back(entity);
        });
        for (const auto& entity : worn)
            if (entity.is_valid())
                entity.destroy();
    }

    void Simulation::play_screen_sounds() {
        if (!m_screens)
            return;
        for (const auto& name : m_screens->take_sounds()) {
            const auto file = resources::find_sound(name, *m_resources);
            const auto sound = file ? m_resources->load_sound(*file)
                                    : fail(resources::AssetError::NotFound, name, "it is not in Assets/Sounds");
            if (sound)
                m_audio.play(*sound, {}, *m_resources);
            else
                STAR_LOG_WARN(LogCategory::Game, "A style asks for a sound that can't be played. {}",
                              describe(sound.error()));
        }
    }

    void Simulation::ask_for(const scripting::SceneRequest& request) {
        if (m_next && m_next->request == request)
            return;
        auto file = request.is_save ? request.name : project::scene_file(request.name);
        scene::SceneLoading::Read read = scene::asset_reader(*m_resources, file);
        if (request.is_save)
            read = [file] { return scene::read_scene(file); };
        auto loading = std::make_unique<scene::SceneLoading>(*m_resources, std::move(read));
        m_next.emplace(request, std::move(file), std::move(loading));
    }

    bool Simulation::prepare_scene(const std::string& name) {
        const auto file = project::scene_file(name);
        const auto [asked, is_new] = m_ahead.try_emplace(file);
        if (is_new)
            asked->second =
                std::make_unique<scene::SceneLoading>(*m_resources, scene::asset_reader(*m_resources, file));
        return !asked->second;
    }

    void Simulation::continue_loading() {
        for (auto& loading : m_ahead | std::views::values) {
            if (!loading)
                continue;
            loading->update(TIME_TO_UPLOAD);
            if (loading->is_ready())
                loading.reset();
        }
        if (!m_next)
            return;
        m_next->loading->update(TIME_TO_UPLOAD);
        m_next->progress = std::max(m_next->progress, m_next->loading->progress().fraction() * ALMOST_ALL);
        if (!m_next->loading->is_ready())
            return;
        const auto next = std::move(*std::exchange(m_next, std::nullopt));
        enter(next.file, next.loading->take_document());
    }

    void Simulation::enter(const std::string& file, scene::SceneLoading::Document document) {
        if (!document) {
            STAR_LOG_ERROR(LogCategory::Game, "The scene was not opened. {}: {}", file, describe(document.error()));
            return;
        }
        if (m_scripts)
            m_scripts->end();
        m_navigation.reset();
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
