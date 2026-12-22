#include "native_functions.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "star/core/logger.hpp"
#include "star/ecs/clone.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/physics/physics_system.hpp"
#include "star/platform/input/input.hpp"
#include "star/scene/scene.hpp"

namespace star::scripting {
    enum class Moment : i32 {
        Held,
        Pressed,
        Released,
    };

    static ScriptServices s_services;
    static ScriptRequests* s_requests{nullptr};
    static std::vector<ecs_query_t*> s_queries;

    void forget_queries() {
        for (auto* query : std::exchange(s_queries, {}))
            ecs_query_fini(query);
    }

    void set_native_context(const ScriptServices& services, ScriptRequests& requests) {
        s_services = services;
        s_requests = &requests;
    }

    static ecs::World& world() {
        return s_services.scene->world();
    }

    static ecs::Entity find_entity(const u64 id) {
        const bool is_alive = s_services.scene && id != 0 && ecs_is_alive(world().native(), id);
        return is_alive ? world().entity(id) : ecs::Entity{};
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
        return entity.is_valid() ? ecs::clone(world(), entity).id() : 0;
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

    static ecs::Entity find_child(const ecs::Entity& parent, const std::string& name) {
        for (const auto& child : parent.children())
            if (child.name() == name)
                return child;
        return {};
    }

    static ecs::Entity find_below(const ecs::Entity& parent, const std::string& name) {
        if (const auto child = find_child(parent, name); child.is_valid())
            return child;
        for (const auto& child : parent.children())
            if (const auto found = find_below(child, name); found.is_valid())
                return found;
        return {};
    }

    static u64 entity_find(const char* name, const i32 size) {
        std::string_view path{name, static_cast<std::size_t>(size)};
        auto found = s_services.scene && size > 0 ? s_services.scene->root() : ecs::Entity{};
        for (bool is_first = true; found.is_valid() && !path.empty(); is_first = false) {
            const auto end = std::min(path.find('/'), path.size());
            const std::string step{path.substr(0, end)};
            path.remove_prefix(std::min(end + 1, path.size()));
            found = is_first ? find_below(found, step) : find_child(found, step);
        }
        return found.is_valid() ? found.id() : 0;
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

    static u64 query_find(const u64* with, const i32 with_count, const u64* without, const i32 without_count) {
        ecs_query_desc_t wanted{};
        i32 term = 0;
        const auto add = [&](const u64 type, const i16 kind) {
            const auto* storage = storage_of(type);
            if (!storage || term == FLECS_TERM_COUNT_MAX)
                return false;
            wanted.terms[term].id = storage->id_in(world().native());
            wanted.terms[term].oper = kind;
            ++term;
            return true;
        };
        for (i32 i = 0; i < with_count; ++i)
            if (!add(with[i], EcsAnd))
                return 0;
        for (i32 i = 0; i < without_count; ++i)
            if (!add(without[i], EcsNot))
                return 0;
        wanted.cache_kind = EcsQueryCacheAuto;
        auto* query = ecs_query_init(world().native(), &wanted);
        if (query)
            s_queries.push_back(query);
        return reinterpret_cast<u64>(query);
    }

    static i32 query_chunks(const u64 id, const i32 columns, QueryChunk* chunks, const i32 capacity) {
        const auto* query = reinterpret_cast<const ecs_query_t*>(id);
        auto it = ecs_query_iter(world().native(), query);
        i32 count = 0;
        while (ecs_query_next(&it)) {
            if (it.count == 0)
                continue;
            if (count < capacity) {
                QueryChunk chunk{.entities = it.entities, .count = it.count};
                for (i8 i = 0; i < std::min(columns, QUERY_COLUMNS); ++i)
                    chunk.columns[i] = ecs_field_w_size(&it, ecs_field_size(&it, i), i);
                chunks[count] = chunk;
            }
            ++count;
        }
        return count;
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
