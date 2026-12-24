#include "native_functions.hpp"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <ranges>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "star/animation/animation_system.hpp"
#include "star/animation/components/animator.hpp"
#include "star/animation/components/morphs.hpp"
#include "star/animation/graph_player.hpp"
#include "star/audio/audio_system.hpp"
#include "star/audio/components/sound_source.hpp"
#include "star/core/logger.hpp"
#include "star/ecs/clone.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/entity_path.hpp"
#include "star/ecs/type_query.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/navigation/navigation_system.hpp"
#include "star/network/transport.hpp"
#include "star/physics/components/water.hpp"
#include "star/physics/physics_system.hpp"
#include "star/physics/water_waves.hpp"
#include "star/platform/input/input_map.hpp"
#include "star/project/game_settings.hpp"
#include "star/project/project.hpp"
#include "star/rendering/debug_overlay.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/sound/sound_asset.hpp"
#include "star/scene/components/terrain.hpp"
#include "star/scene/morphing.hpp"
#include "star/scene/prefab.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/scene_serializer.hpp"
#include "ui_functions.hpp"

namespace star::scripting {
    enum class Moment : i32 {
        Held,
        Pressed,
        Released,
    };

    static ScriptServices s_services;
    static ScriptRequests* s_requests{nullptr};
    static std::vector<std::unique_ptr<ecs::TypeQuery>> s_queries;
    static std::set<std::string> s_unknown_parameters;
    static std::unordered_map<std::string, Handle<resources::Sound>> s_sounds;

    void forget_queries() {
        s_queries.clear();
        s_unknown_parameters.clear();
        s_sounds.clear();
    }

    void set_native_context(const ScriptServices& services, ScriptRequests& requests) {
        s_services = services;
        s_requests = &requests;
    }

    static ecs::World& world() {
        return s_services.scene->world();
    }

    static void set_world_position(u64 id, const Vector3* position);
    static void set_world_rotation(u64 id, const Quaternion* rotation);

    static ecs::Entity find_entity(const u64 id) {
        return s_services.scene && world().is_alive(id) ? world().entity(id) : ecs::Entity{};
    }

    static const reflection::RuntimeTypeInfo* find_type(const u64 id) {
        return reflection::TypeRegistry::instance().find(reflection::TypeId::from_value(id));
    }

    static const ecs::EcsComponentInfo* storage_of(const u64 id) {
        return reflection::TypeRegistry::instance().extension<ecs::EcsComponentInfo>(
            reflection::TypeId::from_value(id));
    }

    static std::string text_of(const char* text, const i32 size) {
        return {text, static_cast<std::size_t>(std::max(size, 0))};
    }

    static physics::BodyHandle body_of(const u64 id) {
        return s_services.physics ? s_services.physics->body_of(find_entity(id)) : physics::INVALID_BODY;
    }

    static void log(const i32 level, const char* text, const i32 size) {
        const auto severity = static_cast<spdlog::level::level_enum>(std::clamp(level, 0, 5));
        STAR_LOG(LogCategory::Game, severity, "{}", std::string_view{text, static_cast<std::size_t>(size)});
    }

    static u64 entity_create(const char* name, const i32 size, const u64 parent) {
        const auto owner = find_entity(parent);
        return s_services.scene->create_entity(text_of(name, size), owner.is_valid() ? owner : s_services.scene->root())
            .id();
    }

    static u64 entity_clone(const u64 id) {
        const auto entity = find_entity(id);
        if (!entity.is_valid())
            return 0;
        const auto copy = ecs::clone(world(), entity);
        s_requests->start_scripts();
        return copy.id();
    }

    static u64 prefab_spawn(const char* uuid, const char* name, const u64 parent, const Vector3* position,
                            const Quaternion* rotation) {
        const auto owner = find_entity(parent);
        const auto spawned = scene::spawn_prefab(*s_services.scene, {UUID::parse(uuid).value_or(UUID{}), name},
                                                 owner.is_valid() ? owner : s_services.scene->root());
        if (!spawned) {
            STAR_LOG_ERROR(LogCategory::Game, "The prefab was not opened. {}", describe(spawned.error()));
            return 0;
        }
        if (position)
            set_world_position(spawned->id(), position);
        if (rotation)
            set_world_rotation(spawned->id(), rotation);
        s_requests->start_scripts();
        return spawned->id();
    }

    static void entity_destroy(const u64 id) {
        if (const auto entity = find_entity(id); entity.is_valid())
            entity.destroy();
    }

    static u8 entity_is_valid(const u64 id) {
        return find_entity(id).is_valid();
    }

    static const char* entity_name(const u64 id) {
        const auto entity = find_entity(id);
        return entity.is_valid() ? entity.name().data() : nullptr;
    }

    static void entity_rename(const u64 id, const char* name, const i32 size) {
        if (const auto entity = find_entity(id); entity.is_valid())
            entity.rename(text_of(name, size));
    }

    static u64 entity_parent(const u64 id) {
        const auto entity = find_entity(id);
        const auto parent = entity.is_valid() ? entity.parent() : ecs::Entity{};
        return parent.is_valid() && parent != s_services.scene->root() ? parent.id() : 0;
    }

    static void entity_set_parent(const u64 id, const u64 parent_id) {
        const auto entity = find_entity(id);
        if (!entity.is_valid())
            return;
        const auto parent = find_entity(parent_id);
        const auto place = ecs::world_matrix(entity);
        entity.child_of(parent.is_valid() ? parent : s_services.scene->root());
        if (auto* transform = entity.get_mut<components::Transform>())
            *transform = ecs::local_transform(entity, place);
    }

    static i32 entity_children(const u64 id, u64* children, const i32 capacity) {
        const auto entity = id == 0 ? s_services.scene->root() : find_entity(id);
        if (!entity.is_valid())
            return 0;
        const auto found = entity.children();
        for (std::size_t i = 0; i < std::min(found.size(), static_cast<std::size_t>(capacity)); ++i)
            children[i] = found[i].id();
        return static_cast<i32>(found.size());
    }

    static u64 entity_find(const u64 from, const char* path, const i32 size) {
        const auto root = s_services.scene ? s_services.scene->root() : ecs::Entity{};
        const auto found = ecs::find_by_path(root, find_entity(from), {path, static_cast<std::size_t>(size)});
        return found.is_valid() ? found.id() : 0;
    }

    static const char* entity_path(const u64 from, const u64 to) {
        static std::string path;
        const auto target = find_entity(to);
        path = target.is_valid() ? ecs::path_between(find_entity(from), target) : std::string{};
        return path.c_str();
    }

    static i32 entities_with(const u64 type, u64* entities, const i32 capacity) {
        const auto* storage = storage_of(type);
        i32 count = 0;
        const auto visit = [&](const auto& self, const ecs::Entity& parent) -> void {
            for (const auto& child : parent.children()) {
                if (storage->has(child)) {
                    if (count < capacity)
                        entities[count] = child.id();
                    ++count;
                }
                self(self, child);
            }
        };
        if (storage)
            visit(visit, s_services.scene->root());
        return count;
    }

    static std::vector<reflection::TypeId> types_from(const u64* ids, const i32 count) {
        std::vector<reflection::TypeId> types;
        for (i32 i = 0; i < count; ++i)
            types.push_back(reflection::TypeId::from_value(ids[i]));
        return types;
    }

    static u64 query_find(const u64* with, const i32 with_count, const u64* without, const i32 without_count) {
        auto query = ecs::TypeQuery::create(world(), types_from(with, with_count), types_from(without, without_count));
        if (!query)
            return 0;
        s_queries.push_back(std::move(query));
        return s_queries.size();
    }

    static i32 query_chunks(const u64 query, const i32 columns, ecs::Chunk* chunks, const i32 capacity) {
        return s_queries[query - 1]->read(static_cast<std::size_t>(columns),
                                          {chunks, static_cast<std::size_t>(capacity)});
    }

    static void world_position(const u64 id, Vector3* position) {
        const auto entity = find_entity(id);
        *position = entity.is_valid() ? ecs::world_position(entity) : Vector3{};
    }

    static void set_world_position(const u64 id, const Vector3* position) {
        const auto entity = find_entity(id);
        if (auto* transform = entity.is_valid() ? entity.get_mut<components::Transform>() : nullptr) {
            const auto parent = entity.parent();
            transform->position = parent.is_valid() ? ecs::world_to_local(parent, *position) : *position;
        }
    }

    static void world_rotation(const u64 id, Quaternion* rotation) {
        const auto entity = find_entity(id);
        *rotation = entity.is_valid() ? ecs::world_rotation(entity) : Quaternion::identity();
    }

    static void set_world_rotation(const u64 id, const Quaternion* rotation) {
        const auto entity = find_entity(id);
        if (auto* transform = entity.is_valid() ? entity.get_mut<components::Transform>() : nullptr) {
            const auto parent = entity.parent();
            transform->rotation = parent.is_valid() ? ecs::world_rotation(parent).inverse() * *rotation : *rotation;
        }
    }

    static u8 component_has(const u64 id, const u64 type) {
        const auto entity = find_entity(id);
        const auto* storage = storage_of(type);
        return entity.is_valid() && storage && storage->has(entity);
    }

    static u8 component_add(const u64 id, const u64 type) {
        const auto entity = find_entity(id);
        const auto* storage = storage_of(type);
        if (!entity.is_valid() || !storage)
            return false;
        s_requests->type_being_added = reflection::TypeId::from_value(type);
        if (!storage->has(entity))
            storage->add(entity);
        s_requests->type_being_added = {};
        return true;
    }

    static void component_remove(const u64 id, const u64 type) {
        const auto entity = find_entity(id);
        if (const auto* storage = storage_of(type); storage && entity.is_valid() && storage->has(entity))
            storage->remove(entity);
    }

    static void component_write(const u64 id, const u64 type, const char* values, const i32 size) {
        const auto entity = find_entity(id);
        const auto* storage = storage_of(type);
        if (!entity.is_valid() || !storage || !storage->has(entity))
            return;
        ecs::ReadContext context{*s_services.resources};
        storage->deserialize(entity, nlohmann::json::parse(values, values + size, nullptr, false), context);
    }

    static void* component_data(const u64 id, const u64 type) {
        const auto entity = find_entity(id);
        const auto* storage = entity.is_valid() ? storage_of(type) : nullptr;
        return storage && storage->has(entity) ? storage->data(entity) : nullptr;
    }

    static std::string* component_string(const u64 id, const u64 type, const std::string_view key) {
        void* data = component_data(id, type);
        const auto* info = find_type(type);
        if (!data || !info)
            return nullptr;
        const auto field = std::ranges::find(info->fields, key, &reflection::RuntimeField::key);
        return field != info->fields.end() ? field->get_mut(data).as<std::string>() : nullptr;
    }

    static const char* component_text(const u64 id, const u64 type, const char* key) {
        const auto* text = component_string(id, type, key);
        return text ? text->c_str() : nullptr;
    }

    static void set_component_text(const u64 id, const u64 type, const char* key, const char* text, const i32 size) {
        if (auto* place = component_string(id, type, key))
            *place = text_of(text, size);
    }

    static void body_velocity(const u64 id, Vector3* velocity) {
        *velocity = s_services.physics->bodies().linear_velocity(body_of(id));
    }

    static void set_body_velocity(const u64 id, const Vector3* velocity) {
        s_services.physics->bodies().set_linear_velocity(body_of(id), *velocity);
    }

    static void body_spin(const u64 id, Vector3* spin) {
        *spin = s_services.physics->bodies().angular_velocity(body_of(id));
    }

    static void set_body_spin(const u64 id, const Vector3* spin) {
        s_services.physics->bodies().set_angular_velocity(body_of(id), *spin);
    }

    static void body_push(const u64 id, const Vector3* impulse) {
        s_services.physics->bodies().apply_impulse(body_of(id), *impulse);
    }

    static void body_push_at(const u64 id, const Vector3* impulse, const Vector3* point) {
        s_services.physics->bodies().apply_impulse_at(body_of(id), *impulse, *point);
    }

    static void ragdoll_push(const u64 id, const Vector3* impulse, const Vector3* point) {
        s_services.physics->ragdolls().push(find_entity(id), *impulse, *point);
    }

    static void body_force(const u64 id, const Vector3* force) {
        s_services.physics->bodies().apply_force(body_of(id), *force);
    }

    static const resources::Rig* rig_of(const ecs::Entity& entity) {
        const auto* animator = entity.is_valid() ? entity.get<components::Animator>() : nullptr;
        return animator ? s_services.resources->get(animator->rig) : nullptr;
    }

    static const char* clip_name(const u64 id, const i32 index) {
        const auto* rig = rig_of(find_entity(id));
        return rig && index >= 0 && static_cast<std::size_t>(index) < rig->clips.size()
                   ? rig->clips[static_cast<std::size_t>(index)].name.c_str()
                   : nullptr;
    }

    static f32 clip_length(const u64 id, const char* name) {
        const auto* rig = rig_of(find_entity(id));
        const auto* clip = rig ? rig->clip(name) : nullptr;
        return clip ? clip->seconds : 0.0f;
    }

    static u8 joint_place(const u64 id, const char* name, Vector3* position, Quaternion* rotation) {
        const auto entity = find_entity(id);
        const auto* rig = rig_of(entity);
        const auto joint = rig ? rig->joint(name) : std::nullopt;
        const auto* pose = joint ? entity.get<animation::Pose>() : nullptr;
        if (!pose || *joint >= pose->joints.size())
            return 0;
        const auto place = (ecs::world_matrix(entity) * pose->joints[*joint]).decompose();
        *position = place.position;
        *rotation = place.rotation;
        return 1;
    }

    static const char* morph_name(const u64 id, const i32 index) {
        static std::string s_name;
        const auto names = scene::morph_names(find_entity(id), *s_services.resources);
        if (index < 0 || static_cast<std::size_t>(index) >= names.size())
            return nullptr;
        s_name = names[static_cast<std::size_t>(index)];
        return s_name.c_str();
    }

    static components::Morphs* morphs_of(const u64 id) {
        const auto entity = find_entity(id);
        return entity.is_valid() ? entity.get_mut<components::Morphs>() : nullptr;
    }

    static u8 morph_weight(const u64 id, const char* name, f32* weight) {
        const auto* morphs = morphs_of(id);
        if (!morphs || !morphs->weights.contains(name))
            return 0;
        *weight = morphs->weights.find(name)->second;
        return 1;
    }

    static void set_morph_weight(const u64 id, const char* name, const f32* weight) {
        auto* morphs = morphs_of(id);
        if (morphs && weight)
            morphs->weights[name] = *weight;
        else if (morphs)
            morphs->weights.erase(name);
    }

    using ParameterKind = resources::GraphParameter::Kind;

    static animation::GraphPlayer* player_of(const u64 id) {
        return s_services.animation ? s_services.animation->player_of(find_entity(id), *s_services.resources) : nullptr;
    }

    static animation::ParameterValue* parameter_of(const u64 id, const char* name, const ParameterKind kind) {
        auto* player = player_of(id);
        auto* value = player ? player->parameter(name, kind) : nullptr;
        if (const auto entity = find_entity(id);
            !value && entity.is_valid() && s_unknown_parameters.insert(std::to_string(id) + '/' + name).second) {
            constexpr std::string_view KINDS[]{"number", "switch", "trigger", "point"};
            if (player)
                STAR_LOG_WARN(LogCategory::Game, "The animation graph of '{}' has no {} called '{}'", entity.name(),
                              KINDS[static_cast<std::size_t>(kind)], name);
            else
                STAR_LOG_WARN(LogCategory::Game, "'{}' has no animation graph, so '{}' changes nothing", entity.name(),
                              name);
        }
        return value;
    }

    static void set_graph_number(const u64 id, const char* name, const f32 number) {
        if (auto* value = parameter_of(id, name, ParameterKind::Number))
            value->number = number;
    }

    static void set_graph_switch(const u64 id, const char* name, const u8 is_on) {
        if (auto* value = parameter_of(id, name, ParameterKind::Switch))
            value->is_on = is_on != 0;
    }

    static void set_graph_point(const u64 id, const char* name, const Vector3* point) {
        if (auto* value = parameter_of(id, name, ParameterKind::Point))
            value->point = *point;
    }

    static void fire_graph_trigger(const u64 id, const char* name) {
        if (auto* value = parameter_of(id, name, ParameterKind::Trigger))
            value->fire();
    }

    static f32 graph_number(const u64 id, const char* name) {
        const auto* value = parameter_of(id, name, ParameterKind::Number);
        return value ? value->number : 0.0f;
    }

    static u8 graph_switch(const u64 id, const char* name) {
        const auto* value = parameter_of(id, name, ParameterKind::Switch);
        return value && value->is_on;
    }

    static void graph_point(const u64 id, const char* name, Vector3* point) {
        const auto* value = parameter_of(id, name, ParameterKind::Point);
        *point = value ? value->point : Vector3{};
    }

    static const char* graph_state(const u64 id) {
        static std::string s_state;
        const auto* player = player_of(id);
        s_state = player ? player->state() : std::string{};
        return s_state.c_str();
    }

    static void graph_travel(const u64 id, Vector3* travel) {
        const auto* player = player_of(id);
        *travel = player ? ecs::world_matrix(find_entity(id)).transform_direction(player->sample().travel) : Vector3{};
    }

    static Handle<resources::Sound> sound_of(const char* uuid, const char* name) {
        const auto [it, is_new] = s_sounds.try_emplace(*uuid ? uuid : name);
        if (!is_new)
            return it->second;
        const auto file = *uuid ? resources::AssetId{UUID::parse(uuid).value_or(UUID{}), name}
                                : resources::find_sound(name, *s_services.resources);
        const auto sound = file ? s_services.resources->load_sound(*file)
                                : fail(resources::AssetError::NotFound, name, "it is not in Assets/Sounds");
        if (sound)
            it->second = *sound;
        else
            STAR_LOG_ERROR(LogCategory::Game, "The sound can't be played. {}", describe(sound.error()));
        return it->second;
    }

    static u64 number_of(const audio::VoiceId voice) {
        return voice.is_valid() ? static_cast<u64>(voice.generation) << 32 | voice.id : 0;
    }

    static audio::VoiceId voice_of(const u64 number) {
        return number != 0 ? audio::VoiceId{static_cast<u32>(number), static_cast<u32>(number >> 32)}
                           : audio::VoiceId{};
    }

    static u64 sound_play(const char* uuid, const char* name, const f32 volume, const f32 pitch, const f32 fade_in,
                          const Vector3* position, const u64 followed) {
        if (!s_services.audio)
            return 0;
        audio::PlayRequest request{
            .volume = volume, .pitch = pitch, .fade_in = fade_in, .followed = find_entity(followed)};
        if (position)
            request.position = *position;
        return number_of(s_services.audio->play(sound_of(uuid, name), request, *s_services.resources));
    }

    static f32 sound_length(const char* uuid, const char* name) {
        const auto* sound = s_services.audio ? s_services.resources->get(sound_of(uuid, name)) : nullptr;
        f32 longest = 0.0f;
        if (sound)
            for (const auto handle : sound->clips)
                if (const auto* clip = s_services.resources->get(handle))
                    longest = std::max(longest, s_services.audio->engine().length_of(*clip));
        return longest;
    }

    static void sounds_stop(const f32 fade_out) {
        if (s_services.audio)
            s_services.audio->engine().stop_all(false, fade_out);
    }

    static audio::VoiceSettings* voice_settings(const u64 voice) {
        return s_services.audio ? s_services.audio->engine().settings_of(voice_of(voice)) : nullptr;
    }

    static f32 voice_time(const u64 voice) {
        return s_services.audio ? s_services.audio->engine().time_of(voice_of(voice)) : 0.0f;
    }

    static void set_voice_time(const u64 voice, const f32 seconds) {
        if (s_services.audio)
            s_services.audio->engine().set_time(voice_of(voice), seconds);
    }

    static void voice_stop(const u64 voice, const f32 fade_out) {
        if (s_services.audio)
            s_services.audio->engine().stop(voice_of(voice), fade_out);
    }

    static audio::MixerSettings* mixer_settings(const i32 mixer) {
        return s_services.audio ? &s_services.audio->engine().settings_of(static_cast<audio::Mixer>(mixer)) : nullptr;
    }

    static void source_restart(const u64 id) {
        if (s_services.audio)
            s_services.audio->restart(find_entity(id));
    }

    static u64 source_voice(const u64 id) {
        const auto entity = find_entity(id);
        return s_services.audio && entity.is_valid() ? number_of(s_services.audio->voice_of(entity)) : 0;
    }

    static components::SoundSource* source_of(const u64 id) {
        const auto entity = find_entity(id);
        return entity.is_valid() ? entity.get_mut<components::SoundSource>() : nullptr;
    }

    static const char* source_sound(const u64 id) {
        static std::string s_name;
        const auto* source = source_of(id);
        s_name = source ? s_services.resources->id_of(source->sound).name : std::string{};
        return s_name.c_str();
    }

    static void set_source_sound(const u64 id, const char* uuid, const char* name) {
        if (auto* source = source_of(id))
            source->sound = *uuid || *name ? sound_of(uuid, name) : Handle<resources::Sound>{};
    }

    static void add_to_overlay(rendering::DebugOverlay::Shape shape, const PackedVector4* color, const f32 seconds,
                               const u8 is_on_top, const f32 fill = 0.0f) {
        if (s_services.overlay)
            s_services.overlay->add(std::move(shape), {.color = {color->x, color->y, color->z, color->w},
                                                       .seconds = seconds,
                                                       .fill = fill,
                                                       .is_on_top = is_on_top != 0});
    }

    static void overlay_line(const Vector3* from, const Vector3* to, const PackedVector4* color, const f32 seconds,
                             const u8 is_on_top) {
        add_to_overlay(rendering::OverlayLine{*from, *to}, color, seconds, is_on_top);
    }

    static void overlay_arrow(const Vector3* from, const Vector3* to, const PackedVector4* color, const f32 seconds,
                              const u8 is_on_top) {
        add_to_overlay(rendering::OverlayArrow{*from, *to}, color, seconds, is_on_top);
    }

    static void overlay_box(const Vector3* center, const Vector3* half_size, const Quaternion* rotation,
                            const PackedVector4* color, const f32 seconds, const u8 is_on_top, const f32 fill) {
        add_to_overlay(rendering::OverlayBox{*center, *half_size, *rotation}, color, seconds, is_on_top, fill);
    }

    static void overlay_sphere(const Vector3* center, const f32 radius, const PackedVector4* color, const f32 seconds,
                               const u8 is_on_top, const f32 fill) {
        add_to_overlay(rendering::OverlaySphere{*center, radius}, color, seconds, is_on_top, fill);
    }

    static void overlay_capsule(const Vector3* from, const Vector3* to, const f32 radius, const PackedVector4* color,
                                const f32 seconds, const u8 is_on_top, const f32 fill) {
        add_to_overlay(rendering::OverlayCapsule{*from, *to, radius}, color, seconds, is_on_top, fill);
    }

    static void overlay_circle(const Vector3* center, const Vector3* normal, const f32 radius,
                               const PackedVector4* color, const f32 seconds, const u8 is_on_top, const f32 fill) {
        add_to_overlay(rendering::OverlayCircle{*center, *normal, radius}, color, seconds, is_on_top, fill);
    }

    static void overlay_cone(const Vector3* tip, const Vector3* direction, const f32 length, const f32 radius,
                             const PackedVector4* color, const f32 seconds, const u8 is_on_top, const f32 fill) {
        add_to_overlay(rendering::OverlayCone{*tip, *direction, length, radius}, color, seconds, is_on_top, fill);
    }

    static void overlay_text(const Vector3* place, const char* text, const PackedVector4* color, const f32 seconds) {
        add_to_overlay(rendering::OverlayText{*place, text}, color, seconds, true);
    }

    static u8 write_hit(const std::optional<ecs::RaycastHit>& found, RayHit* hit) {
        if (found)
            *hit = {found->entity.id(), found->point, found->normal, found->distance};
        return found.has_value();
    }

    static physics::QueryOptions options_of(const u64 ignored, const u32 layers) {
        return {.ignored = find_entity(ignored), .layers = layers};
    }

    static physics::ColliderDesc described(const Volume& volume) {
        return {.shape = static_cast<physics::ColliderShape>(volume.shape),
                .half_extents = volume.half_size,
                .radius = volume.radius,
                .half_height = volume.half_height,
                .position = volume.center,
                .rotation = volume.rotation};
    }

    static u8 raycast(const Vector3* origin, const Vector3* way, const u64 ignored, const u32 layers, RayHit* hit) {
        const f32 reach = way->length();
        return reach > 0.0f && write_hit(s_services.physics->raycast(world(), {*origin, *way / reach}, reach,
                                                                     options_of(ignored, layers)),
                                         hit);
    }

    static u8 sweep(const Volume* volume, const Vector3* way, const u64 ignored, const u32 layers, RayHit* hit) {
        return write_hit(s_services.physics->sweep(world(), described(*volume), *way, options_of(ignored, layers)),
                         hit);
    }

    static i32 overlap(const Volume* volume, const u64 ignored, const u32 layers, u64* entities, const i32 capacity) {
        const auto found = s_services.physics->overlap(world(), described(*volume), options_of(ignored, layers));
        const auto count = std::min(found.size(), static_cast<std::size_t>(capacity));
        std::ranges::transform(found | std::views::take(count), entities, &ecs::Entity::id);
        return static_cast<i32>(found.size());
    }

    static i32 navigation_path(const Vector3* from, const Vector3* to, Vector3* corners, const i32 capacity) {
        const auto path = s_services.navigation ? s_services.navigation->find_path(*from, *to) : std::vector<Vector3>{};
        std::ranges::copy(path | std::views::take(capacity), corners);
        return static_cast<i32>(path.size());
    }

    static u8 write_place(const std::optional<Vector3>& place, Vector3* found) {
        if (place)
            *found = *place;
        return place.has_value();
    }

    static u8 navigation_closest(const Vector3* place, const f32 reach, Vector3* found) {
        return s_services.navigation && write_place(s_services.navigation->closest(*place, reach), found);
    }

    static u8 navigation_random(const Vector3* center, const f32 radius, Vector3* found) {
        return s_services.navigation && write_place(s_services.navigation->random_around(*center, radius), found);
    }

    static const project::GameSettings& settings() {
        static const project::GameSettings DEFAULTS;
        return s_services.settings ? *s_services.settings : DEFAULTS;
    }

    static u8 terrain_surface(const u64 id, const Vector3* place, Vector3* surface, Vector3* normal) {
        const auto entity = find_entity(id);
        const auto* terrain = entity.is_valid() ? entity.get<components::Terrain>() : nullptr;
        const auto* shape = terrain ? s_services.resources->get(terrain->terrain) : nullptr;
        if (!shape)
            return 0;
        const resources::TerrainPlace ground{*shape, ecs::world_position(entity), terrain->size, terrain->height};
        const auto found = ground.surface_under(*place);
        if (!found)
            return 0;
        *surface = *found;
        *normal = ground.normal_under(*place);
        return 1;
    }

    static u8 water_surface(const u64 id, const Vector3* place, Vector3* surface, Vector3* normal) {
        const auto entity = find_entity(id);
        const auto* water = entity.is_valid() ? entity.get<components::Water>() : nullptr;
        if (!water || !water->enabled)
            return 0;
        const Vector3 center = ecs::world_position(entity);
        if (std::abs(place->x - center.x) > water->size.x * 0.5f ||
            std::abs(place->z - center.z) > water->size.y * 0.5f)
            return 0;
        const physics::WaterWaves waves{*water};
        const Vector2 spot{place->x, place->z};
        *surface = {place->x, center.y + waves.height_at(spot, water->clock), place->z};
        *normal = waves.normal_at(spot, water->clock);
        return 1;
    }

    static i32 layer_index(const char* name) {
        return settings().collision_layers.find(name);
    }

    static const char* layer_name(const i32 layer) {
        const auto& layers = settings().collision_layers;
        const auto index = static_cast<std::size_t>(layer);
        return layers.is_used(index) ? layers.names()[index].c_str() : "";
    }

    constexpr i32 NO_BINDING = -1;

    static i32 packed(const platform::InputBinding& binding) {
        return static_cast<i32>(binding.device) << 16 | binding.code;
    }

    static platform::InputBinding unpacked(const i32 binding) {
        return {static_cast<platform::InputBinding::Device>(binding >> 16), static_cast<u16>(binding & 0xFFFF)};
    }

    static const platform::GameAction* action_named(const char* name) {
        const auto* action =
            s_services.controls ? platform::find_action(s_services.controls->actions(), name) : nullptr;
        if (!action && s_unknown_parameters.insert(name).second)
            STAR_LOG_WARN(LogCategory::Game, "The project has no input action '{}'. Add it in the settings.", name);
        return action;
    }

    static const char* action_name(const i32 index) {
        const auto place = static_cast<std::size_t>(index);
        return s_services.controls && place < s_services.controls->actions().size()
                   ? s_services.controls->actions()[place].name.c_str()
                   : nullptr;
    }

    static f32 action_value(const char* name) {
        const auto* action = action_named(name);
        const auto* input = s_services.input.source;
        return action && input ? action->value(*input) : 0.0f;
    }

    static void hold_action(const char* name, const f32 value) {
        if (s_services.input.source)
            s_services.input.source->held().hold(name, value);
    }

    static u8 action_state(const char* name, const i32 moment) {
        const auto* action = action_named(name);
        const auto* input = s_services.input.source;
        if (!action || !input)
            return false;
        switch (static_cast<Moment>(moment)) {
            case Moment::Held:
                return action->is_down(*input);
            case Moment::Pressed:
                return action->is_just_pressed(*input);
            case Moment::Released:
                return action->is_just_released(*input);
        }
        return false;
    }

    static i32 action_bindings(const char* name, i32* bindings, const i32 capacity) {
        const auto* action = action_named(name);
        if (!action)
            return 0;
        std::ranges::transform(action->bindings | std::views::take(capacity), bindings, packed);
        return static_cast<i32>(action->bindings.size());
    }

    static void rebind_action(const char* name, const i32* bindings, const i32 count) {
        if (!action_named(name))
            return;
        std::vector<platform::InputBinding> changed;
        std::ranges::transform(std::span{bindings, static_cast<std::size_t>(count)}, std::back_inserter(changed),
                               unpacked);
        s_services.controls->rebind(name, std::move(changed));
    }

    static void reset_actions() {
        if (s_services.controls)
            s_services.controls->reset();
    }

    static const char* binding_name(const i32 binding) {
        static std::string name;
        const auto* input = s_services.input.source;
        name = platform::name_of(unpacked(binding), input ? input->gamepad_style() : platform::GamepadStyle::Xbox);
        return name.c_str();
    }

    static f32 binding_value(const i32 binding) {
        const auto* input = s_services.input.source;
        return input ? platform::value_of(unpacked(binding), *input) : 0.0f;
    }

    static u8 binding_state(const i32 binding, const i32 moment) {
        const auto* input = s_services.input.source;
        if (!input)
            return false;
        const auto wanted = unpacked(binding);
        switch (static_cast<Moment>(moment)) {
            case Moment::Held:
                return platform::value_of(wanted, *input) > 0.5f;
            case Moment::Pressed:
                return platform::is_just_pressed(wanted, *input);
            case Moment::Released:
                return platform::is_just_released(wanted, *input);
        }
        return false;
    }

    static i32 pressed_binding() {
        const auto* input = s_services.input.source;
        const auto pressed = input ? platform::find_just_pressed(*input) : std::nullopt;
        return pressed ? packed(*pressed) : NO_BINDING;
    }

    static u8 gamepad_is_used() {
        return s_services.input.source && s_services.input.source->was_gamepad_used_last();
    }

    static u8 touch_is_used() {
        return s_services.input.source && s_services.input.source->was_touch_used_last();
    }

    static u8 gamepad_is_connected() {
        return s_services.input.source && s_services.input.source->has_gamepad();
    }

    static void gamepad_rumble(const f32 low, const f32 high, const f32 seconds) {
        if (s_services.input.source)
            s_services.input.source->rumble(low, high, seconds);
    }

    static void mouse(Vector2* position, Vector2* moved) {
        const auto* input = s_services.input.source;
        *position = input ? input->mouse_position() - s_services.input.origin : Vector2{};
        *moved = input ? input->mouse_delta() : Vector2{};
    }

    static i32 touches(ScriptTouch* found, const i32 capacity) {
        const auto* input = s_services.input.source;
        if (!input)
            return 0;
        const auto& all = input->touches();
        const auto count = std::min(static_cast<i32>(all.size()), capacity);
        for (i32 i = 0; i < count; ++i) {
            const auto& [finger, position, moved, pressure, has_begun, has_ended] = all[static_cast<std::size_t>(i)];
            found[i] = {.finger = finger,
                        .position = position - s_services.input.origin,
                        .moved = moved,
                        .pressure = pressure,
                        .moment = (has_begun ? 1u : 0u) | (has_ended ? 2u : 0u)};
        }
        return count;
    }

    static u8 mouse_is_locked() {
        return s_requests->locks_mouse;
    }

    static void lock_mouse(const u8 is_locked) {
        s_requests->locks_mouse = is_locked != 0;
    }

    static void scene_load(const char* name, const i32 size, const u8 shows_screen) {
        s_requests->scene = {.name = text_of(name, size), .shows_screen = shows_screen != 0};
    }

    static u8 scene_prepare(const char* name, const i32 size) {
        return !s_services.prepare_scene || s_services.prepare_scene(text_of(name, size));
    }

    static const char* scene_file() {
        return s_services.scene_file.c_str();
    }

    static u8 network_part() {
        return static_cast<u8>(s_services.network_part);
    }

    static u8 told(const Result<void, network::NetworkError>& result) {
        if (!result)
            STAR_LOG_WARN(LogCategory::Game, "Network: {}", describe(result.error()));
        return result ? 1 : 0;
    }

    static u8 network_host(const i32 port, const i32 most_players) {
        return s_services.network ? told(s_services.network->host(static_cast<u16>(port),
                                                                  static_cast<u32>(std::max(most_players - 1, 1))))
                                  : 0;
    }

    static u8 network_join(const char* address, const i32 port) {
        return s_services.network ? told(s_services.network->join(address, static_cast<u16>(port))) : 0;
    }

    static void network_leave() {
        if (s_services.network)
            s_services.network->leave();
    }

    static u8 network_is_open() {
        return s_services.network && s_services.network->is_open() ? 1 : 0;
    }

    static void network_send(const u32 peer, const u8* data, const i32 size, const u8 is_reliable) {
        if (s_services.network)
            s_services.network->send(peer, {data, static_cast<std::size_t>(size)},
                                     is_reliable != 0 ? network::Delivery::Reliable : network::Delivery::Quick);
    }

    static const u8* network_next(u32* peer, i32* kind, i32* size) {
        static network::NetworkEvent current;
        auto next = s_services.network ? s_services.network->next_event() : std::nullopt;
        *kind = 0;
        if (!next)
            return nullptr;
        current = std::move(*next);
        *peer = current.peer;
        *kind = static_cast<i32>(current.kind);
        *size = static_cast<i32>(current.data.size());
        return current.data.data();
    }

    static i32 network_round_trip(const u32 peer) {
        return s_services.network ? static_cast<i32>(s_services.network->round_trip_of(peer)) : 0;
    }

    static u8 scene_is_loading() {
        return s_services.is_loading && s_services.is_loading();
    }

    static u64 scene_add(const char* name, const i32 size, const Vector3* position, const Quaternion* rotation) {
        const auto file = project::scene_file(text_of(name, size));
        auto document = s_services.resources->load_document(resources::AssetKind::Scene, file);
        if (!document) {
            STAR_LOG_ERROR(LogCategory::Game, "The scene was not added. {}", describe(document.error()));
            return 0;
        }
        const auto holder = s_services.scene->create_entity(std::filesystem::path{file}.stem().string());
        holder.set<components::Transform>({.position = *position, .rotation = *rotation});
        const auto report = scene::add_scene(*s_services.scene, std::move(*document), holder, *s_services.resources);
        if (!report) {
            STAR_LOG_ERROR(LogCategory::Game, "The scene was not added. {}: {}", file, describe(report.error()));
            holder.destroy();
            return 0;
        }
        for (const auto& problem : report->problems)
            STAR_LOG_WARN(LogCategory::Game, "{}: {}", file, problem);
        s_requests->start_scripts();
        return holder.id();
    }

    static void scene_save(const char* file, const i32 size) {
        const auto saved = scene::save_scene(*s_services.scene, text_of(file, size), *s_services.resources);
        if (!saved)
            STAR_LOG_ERROR(LogCategory::Game, "The game was not saved. {}", describe(saved.error()));
    }

    static void scene_restore(const char* file, const i32 size) {
        s_requests->scene = {.name = text_of(file, size), .is_save = true};
    }

    static const char* saves_folder() {
        return s_services.saves.c_str();
    }

    static void screen_size(Vector2* size) {
        *size = s_services.input.size;
    }

    static void screen_insets(platform::Insets* insets) {
        *insets = s_services.input.insets;
    }

    static u64 primary_camera() {
        u64 found = 0;
        world().each<const components::PrimaryCamera, const components::Camera>(
            [&](const ecs::Entity& entity, const auto&, const auto&) {
                if (found == 0)
                    found = entity.id();
            });
        return found;
    }

    static void quit() {
        s_requests->wants_to_quit = true;
    }

    NativeFunctions native_functions() {
        return {
#define STAR_NATIVE(name, ...) .name = &name,
#include "native_functions.inl"
#undef STAR_NATIVE
        };
    }
} // namespace star::scripting
