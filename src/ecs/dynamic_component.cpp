#include "star/ecs/dynamic_component.hpp"

#include <algorithm>
#include <cstring>
#include <memory>
#include <new>
#include <span>
#include <utility>

#include "star/ecs/component_registry.hpp"
#include "star/ecs/unknown_components.hpp"

namespace star::ecs {
    using components::UnknownComponents;
    using reflection::RuntimeField;
    using reflection::TypeId;
    using reflection::TypeRegistry;

    class DynamicLayout {
      public:
        DynamicLayout(const DynamicComponent& component, DynamicEvents events)
            : m_id(component.name), m_path("scripts." + component.name), m_events(std::move(events)),
              m_is_plain(component.memory.has_value()) {
            for (const auto& field : component.fields) {
                const std::size_t offset =
                    m_is_plain ? field.offset
                               : (m_size + field.type->alignment - 1) / field.type->alignment * field.type->alignment;
                m_slots.push_back({field.key, field.type, offset, field.options, field.is_saved});
                m_size = offset + field.type->size;
                m_alignment = std::max(m_alignment, field.type->alignment);
            }
            if (m_is_plain) {
                m_size = component.memory->initial.size();
                m_alignment = component.memory->alignment;
            }
            m_size = std::max<std::size_t>((m_size + m_alignment - 1) / m_alignment * m_alignment, 1);

            m_initial = allocate();
            if (m_is_plain) {
                std::ranges::copy(std::as_bytes(std::span{component.memory->initial}), m_initial.get());
                return;
            }
            for (std::size_t i = 0; i < m_slots.size(); ++i) {
                void* place = m_initial.get() + m_slots[i].offset;
                m_slots[i].type->construct(place);
                read_slot(m_slots[i], component.fields[i].initial, place);
            }
        }

        ~DynamicLayout() {
            destroy(m_initial.get());
        }

        DynamicLayout(const DynamicLayout&) = delete;
        DynamicLayout& operator=(const DynamicLayout&) = delete;

        void construct(void* object) const {
            if (m_is_plain) {
                std::memcpy(object, m_initial.get(), m_size);
                return;
            }
            for (const auto& slot : m_slots) {
                slot.type->construct(at(object, slot));
                slot.type->copy(at(object, slot), m_initial.get() + slot.offset);
            }
        }

        void destroy(void* object) const {
            for (const auto& slot : m_slots)
                slot.type->destroy(at(object, slot));
        }

        void copy(void* to, const void* from) const {
            if (m_is_plain) {
                std::memmove(to, from, m_size);
                return;
            }
            for (const auto& slot : m_slots)
                slot.type->copy(at(to, slot), static_cast<const std::byte*>(from) + slot.offset);
        }

        [[nodiscard]] nlohmann::json write(const void* object, const bool is_for_file = false) const {
            auto json = nlohmann::json::object();
            for (const auto& slot : m_slots)
                if (slot.is_saved || !is_for_file)
                    json[slot.key] = write_slot(slot, object);
            return json;
        }

        [[nodiscard]] nlohmann::json write_changes(const void* object, const bool is_for_file) const {
            auto json = nlohmann::json::object();
            for (const auto& slot : m_slots)
                if ((slot.is_saved || !is_for_file) &&
                    !slot.type->is_same(static_cast<const std::byte*>(object) + slot.offset,
                                        m_initial.get() + slot.offset))
                    json[slot.key] = write_slot(slot, object);
            return json;
        }

        template<typename Report>
        void read(const nlohmann::json& json, void* object, const Report& report) const {
            for (const auto& slot : m_slots) {
                const auto value = json.find(slot.key);
                if (value == json.end())
                    continue;
                if (!read_slot(slot, *value, at(object, slot)))
                    report("'" + slot.key + "' was ignored, " + value->dump() + " does not fit it");
            }
        }

        [[nodiscard]] flecs::entity_t find_in(const ecs_world_t* world) const {
            return ecs_lookup(world, m_path.c_str());
        }

        [[nodiscard]] flecs::entity_t ensure_in(ecs_world_t* world,
                                                const std::shared_ptr<const DynamicLayout>& self) const;

        [[nodiscard]] std::size_t size() const noexcept {
            return m_size;
        }

        [[nodiscard]] std::size_t offset_of(const std::size_t field) const {
            return m_slots[field].offset;
        }

        [[nodiscard]] bool is_empty() const noexcept {
            return m_slots.empty();
        }

        [[nodiscard]] const void* initial() const noexcept {
            return m_initial.get();
        }

        [[nodiscard]] TypeId id() const noexcept {
            return m_id;
        }

        [[nodiscard]] const DynamicEvents& events() const noexcept {
            return m_events;
        }

      private:
        struct Slot {
            std::string key;
            const ValueType* type;
            std::size_t offset;
            std::vector<std::string> options;
            bool is_saved;
        };

        struct Free {
            std::size_t alignment;

            void operator()(std::byte* memory) const {
                ::operator delete[](memory, std::align_val_t{alignment});
            }
        };

        using Memory = std::unique_ptr<std::byte[], Free>;

        [[nodiscard]] Memory allocate() const {
            return Memory{static_cast<std::byte*>(::operator new[](m_size, std::align_val_t{m_alignment})),
                          Free{m_alignment}};
        }

        [[nodiscard]] static void* at(void* object, const Slot& slot) {
            return static_cast<std::byte*>(object) + slot.offset;
        }

        [[nodiscard]] static nlohmann::json write_slot(const Slot& slot, const void* object) {
            const void* place = static_cast<const std::byte*>(object) + slot.offset;
            const auto option = slot.options.empty() ? 0u : static_cast<std::size_t>(*static_cast<const i32*>(place));
            return option < slot.options.size() ? nlohmann::json(slot.options[option]) : slot.type->write(place);
        }

        static bool read_slot(const Slot& slot, const nlohmann::json& json, void* place) {
            if (json.is_null())
                return true;
            if (!slot.options.empty() && json.is_string()) {
                const auto option = std::ranges::find(slot.options, json.get<std::string>());
                if (option == slot.options.end())
                    return false;
                *static_cast<i32*>(place) = static_cast<i32>(option - slot.options.begin());
                return true;
            }
            try {
                slot.type->read(json, place);
                return true;
            } catch (const nlohmann::json::exception&) {
                return false;
            }
        }

        TypeId m_id;
        std::string m_path;
        DynamicEvents m_events;
        std::vector<Slot> m_slots;
        std::size_t m_size{0};
        std::size_t m_alignment{1};
        bool m_is_plain{false};
        Memory m_initial{nullptr, Free{1}};
    };

    using SharedLayout = std::shared_ptr<const DynamicLayout>;

    static const DynamicLayout& layout_of(const ecs_type_info_t* type) {
        return **static_cast<const SharedLayout*>(type->hooks.ctx);
    }

    template<typename Work>
    static void for_each_object(void* first, const i32 count, const ecs_type_info_t* type, const Work& work) {
        for (i32 i = 0; i < count; ++i)
            work(static_cast<std::byte*>(first) + static_cast<std::size_t>(i) * static_cast<std::size_t>(type->size),
                 static_cast<std::size_t>(i) * static_cast<std::size_t>(type->size));
    }

    static void tell(ecs_iter_t* it, ComponentLifecycle DynamicEvents::* event) {
        const auto& layout = **static_cast<const SharedLayout*>(it->ctx);
        if (const auto& listener = layout.events().*event)
            for (i32 i = 0; i < it->count; ++i)
                listener(flecs::entity{it->real_world, it->entities[i]}, layout.id());
    }

    flecs::entity_t DynamicLayout::ensure_in(ecs_world_t* world, const SharedLayout& self) const {
        if (const auto existing = find_in(world))
            return existing;

        ecs_entity_desc_t entity{};
        entity.name = m_path.c_str();
        entity.use_low_id = true;
        ecs_component_desc_t component{};
        component.entity = ecs_entity_init(world, &entity);
        component.type.size = static_cast<ecs_size_t>(m_size);
        component.type.alignment = static_cast<ecs_size_t>(m_alignment);
        auto& hooks = component.type.hooks;
        hooks.ctor = [](void* first, const i32 count, const ecs_type_info_t* type) {
            for_each_object(first, count, type,
                            [type](void* object, std::size_t) { layout_of(type).construct(object); });
        };
        hooks.dtor = [](void* first, const i32 count, const ecs_type_info_t* type) {
            for_each_object(first, count, type, [type](void* object, std::size_t) { layout_of(type).destroy(object); });
        };
        hooks.copy = [](void* first, const void* from, const i32 count, const ecs_type_info_t* type) {
            for_each_object(first, count, type, [type, from](void* object, const std::size_t offset) {
                layout_of(type).copy(object, static_cast<const std::byte*>(from) + offset);
            });
        };
        hooks.move = [](void* first, void* from, const i32 count, const ecs_type_info_t* type) {
            for_each_object(first, count, type, [type, from](void* object, const std::size_t offset) {
                layout_of(type).copy(object, static_cast<const std::byte*>(from) + offset);
            });
        };
        hooks.on_add = [](ecs_iter_t* it) { tell(it, &DynamicEvents::on_add); };
        hooks.on_remove = [](ecs_iter_t* it) { tell(it, &DynamicEvents::on_remove); };
        hooks.ctx = new SharedLayout(self);
        hooks.ctx_free = [](void* context) { delete static_cast<SharedLayout*>(context); };
        return ecs_component_init(world, &component);
    }

    static RuntimeField describe_field(const DynamicField& field, const std::size_t offset) {
        auto& registry = TypeRegistry::instance();
        RuntimeField described;
        described.key = registry.keep(field.key);
        described.label = registry.keep(field.label);
        described.value_type = field.type->type;
        described.size = field.type->size;
        described.attributes = field.attributes;
        for (const auto& option : field.options)
            described.enum_labels.push_back(registry.keep(option));
        described.get_mut = [type = field.type->type, offset](void* object) {
            return reflection::AnyRef{static_cast<std::byte*>(object) + offset, type, false};
        };
        described.get = [type = field.type->type, offset](const void* object) {
            return reflection::AnyRef{const_cast<std::byte*>(static_cast<const std::byte*>(object)) + offset, type,
                                      true};
        };
        described.is_same = [type = field.type, offset](const void* a, const void* b) {
            return type->is_same(static_cast<const std::byte*>(a) + offset, static_cast<const std::byte*>(b) + offset);
        };
        described.copy = [type = field.type, offset](void* to, const void* from) {
            type->copy(static_cast<std::byte*>(to) + offset, static_cast<const std::byte*>(from) + offset);
        };
        return described;
    }

    static EcsComponentInfo describe_storage(const SharedLayout& layout) {
        const auto world_of = [](const Entity& entity) { return entity.native().world().c_ptr(); };
        const auto data_of = [layout, world_of](const Entity& entity) -> void* {
            const auto id = layout->find_in(world_of(entity));
            return id ? ecs_get_mut_id(world_of(entity), entity.id(), id) : nullptr;
        };
        EcsComponentInfo info;
        info.is_empty = layout->is_empty();
        info.has = [layout, world_of](const Entity& entity) {
            const auto id = layout->find_in(world_of(entity));
            return id && ecs_has_id(world_of(entity), entity.id(), id);
        };
        info.add = [layout, world_of](const Entity& entity) {
            ecs_add_id(world_of(entity), entity.id(), layout->ensure_in(world_of(entity), layout));
        };
        info.remove = [layout, world_of](const Entity& entity) {
            if (const auto id = layout->find_in(world_of(entity)))
                ecs_remove_id(world_of(entity), entity.id(), id);
        };
        info.data = [layout, data_of](const Entity& entity) { return layout->is_empty() ? nullptr : data_of(entity); };
        info.serialize = [layout, data_of](const Entity& entity, const WriteContext& context) {
            const void* object = data_of(entity);
            if (!object)
                return nlohmann::json::object();
            return context.writes_defaults ? layout->write(object, true) : layout->write_changes(object, true);
        };
        info.deserialize = [layout, data_of, add = info.add](const Entity& entity, const nlohmann::json& json,
                                                             ReadContext& context) {
            if (!data_of(entity))
                add(entity);
            layout->read(json, data_of(entity), [&context](const std::string& problem) { context.report(problem); });
        };
        info.register_world = [layout](flecs::world& world, std::string_view) {
            (void)layout->ensure_in(world.c_ptr(), layout);
        };
        info.id_in = [layout](flecs::world& world) { return layout->ensure_in(world.c_ptr(), layout); };
        return info;
    }

    void register_dynamic_component(const DynamicComponent& component, DynamicEvents events) {
        auto& registry = TypeRegistry::instance();
        const auto layout = std::make_shared<const DynamicLayout>(component, std::move(events));

        reflection::RuntimeTypeInfo type;
        type.name = registry.keep(component.name);
        type.id = layout->id();
        type.size = layout->size();
        type.is_plain = component.memory.has_value();
        for (std::size_t i = 0; i < component.fields.size(); ++i)
            type.fields.push_back(describe_field(component.fields[i], layout->offset_of(i)));
        type.defaults = std::shared_ptr<const void>{layout, layout->initial()};
        type.clone = [layout, name = component.name](const void* object) {
            return std::any{DynamicValues{name, layout->write(object)}};
        };
        type.restore = [layout](void* object, const std::any& saved) {
            const auto* known = std::any_cast<DynamicValues>(&saved);
            if (known)
                layout->read(known->values, object, [](const std::string&) {});
            return known != nullptr;
        };
        registry.register_type(std::move(type));
        registry.extend<EcsComponentInfo>(layout->id(), describe_storage(layout));
        registry.extend<SharedLayout>(layout->id(), layout);
    }

    void unregister_dynamic_component(const TypeId type) {
        TypeRegistry::instance().remove(type);
    }

    void keep_as_unknown(World& world, const TypeId type) {
        const auto& registry = TypeRegistry::instance();
        const auto* info = registry.find(type);
        const auto* storage = registry.extension<EcsComponentInfo>(type);
        const auto* layout = registry.extension<SharedLayout>(type);
        const auto component =
            info ? ecs_lookup(world.native(), ("scripts." + std::string{info->name}).c_str()) : flecs::entity_t{0};
        if (!storage || !layout || !component)
            return;

        std::vector<Entity> owners;
        world.native().query_builder().with(component).build().each(
            [&owners](const flecs::entity entity) { owners.emplace_back(entity); });
        for (const auto& owner : owners) {
            if (!owner.has<UnknownComponents>())
                owner.add<UnknownComponents>();
            owner.get_mut<UnknownComponents>()->saved[std::string{info->name}] =
                (*layout)->write_changes(ecs_get_id(world.native(), owner.id(), component), false);
            storage->remove(owner);
        }
        ecs_delete(world.native(), component);
    }

    bool keep_as_unknown(const Entity& entity, const std::any& saved) {
        const auto* lost = std::any_cast<DynamicValues>(&saved);
        if (!lost)
            return false;
        if (!entity.has<UnknownComponents>())
            entity.add<UnknownComponents>();
        entity.get_mut<UnknownComponents>()->saved[lost->type] = lost->values;
        return true;
    }

    void bring_back_known(World& world, ReadContext& context) {
        const auto& registry = TypeRegistry::instance();
        std::vector<Entity> waiting;
        world.each<const UnknownComponents>(
            [&waiting](const Entity& entity, const UnknownComponents&) { waiting.push_back(entity); });
        for (const auto& entity : waiting) {
            auto saved = entity.get<UnknownComponents>()->saved;
            for (auto it = saved.begin(); it != saved.end();) {
                const auto* type = registry.find(it->first);
                const auto* storage = type ? registry.extension<EcsComponentInfo>(type->id) : nullptr;
                if (storage)
                    storage->deserialize(entity, it->second, context);
                it = storage ? saved.erase(it) : std::next(it);
            }
            if (saved.empty())
                entity.remove<UnknownComponents>();
            else
                entity.get_mut<UnknownComponents>()->saved = std::move(saved);
        }
    }
} // namespace star::ecs
