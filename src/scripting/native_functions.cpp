#include "native_functions.hpp"

#include <algorithm>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "star/animation/animation_system.hpp"
#include "star/animation/components/animator.hpp"
#include "star/animation/components/morphs.hpp"
#include "star/animation/graph_player.hpp"
#include "star/core/logger.hpp"
#include "star/ecs/clone.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/ecs/entity_path.hpp"
#include "star/ecs/type_query.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/physics/physics_system.hpp"
#include "star/platform/input/input.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/morphing.hpp"
#include "star/scene/prefab.hpp"
#include "star/scene/scene.hpp"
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

    void forget_queries() {
        s_queries.clear();
        s_unknown_parameters.clear();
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

    static u8 raycast(const Vector3* origin, const Vector3* direction, const f32 reach, const u64 ignored,
                      RayHit* hit) {
        const auto found =
            s_services.physics->raycast(world(), {*origin, direction->normalized()}, reach, find_entity(ignored));
        if (!found)
            return false;
        *hit = {found->entity.id(), found->point, found->normal, found->distance};
        return true;
    }

    static u8 key_state(const i32 key, const i32 moment) {
        const auto* input = s_services.input.source;
        const auto code = static_cast<platform::KeyCode>(key);
        switch (static_cast<Moment>(moment)) {
            case Moment::Held:
                return input && input->is_key_pressed(code);
            case Moment::Pressed:
                return input && input->is_key_just_pressed(code);
            case Moment::Released:
                return input && input->is_key_just_released(code);
        }
        return false;
    }

    static u8 button_state(const i32 button, const i32 moment) {
        const auto* input = s_services.input.source;
        const auto code = static_cast<platform::MouseButton>(button);
        switch (static_cast<Moment>(moment)) {
            case Moment::Held:
                return input && input->is_mouse_button_pressed(code);
            case Moment::Pressed:
                return input && input->is_mouse_button_just_pressed(code);
            case Moment::Released:
                return input && input->is_mouse_button_just_released(code);
        }
        return false;
    }

    static void mouse(Vector2* position, Vector2* moved) {
        const auto* input = s_services.input.source;
        *position = input ? input->mouse_position() - s_services.input.origin : Vector2{};
        *moved = input ? input->mouse_delta() : Vector2{};
    }

    static u8 mouse_is_locked() {
        return s_requests->locks_mouse;
    }

    static void lock_mouse(const u8 is_locked) {
        s_requests->locks_mouse = is_locked != 0;
    }

    static void scene_load(const char* name, const i32 size) {
        s_requests->scene = text_of(name, size);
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
