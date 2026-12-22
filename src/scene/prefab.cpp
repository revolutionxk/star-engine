#include "star/scene/prefab.hpp"

#include <random>
#include <unordered_set>
#include <vector>

#include "entity_tree.hpp"
#include "star/ecs/clone.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/scene/components/prefab_instance.hpp"
#include "star/scene/prefab_library.hpp"
#include "star/scene/scene.hpp"

namespace star::scene {
    using components::PrefabInstance;
    using components::PrefabPart;
    using resources::AssetError;

    struct KeptInstance {
        ecs::Entity root;
        nlohmann::json changes;
        std::unordered_set<u64> parts;
    };

    Result<ecs::Entity, AssetError> spawn_prefab(Scene& scene, const resources::AssetId& prefab,
                                                 const ecs::Entity& parent, const std::string& name) {
        const auto source = scene.prefabs().find(prefab);
        if (!source)
            return source;
        const auto entity = ecs::clone(scene.world(), *source, parent, name);
        entity.set(PrefabInstance{.prefab = prefab});
        return entity;
    }

    ecs::Entity instance_of(const ecs::Entity& entity) {
        ecs::Entity outermost;
        for (auto step = entity; step.is_valid(); step = step.parent()) {
            if (step.has<PrefabInstance>())
                outermost = step;
            if (!step.has<PrefabPart>())
                break;
        }
        return outermost;
    }

    static void take_out_place(nlohmann::json& components) {
        const auto transform = components.find("Transform");
        if (transform == components.end())
            return;
        transform->erase("position");
        transform->erase("rotation");
        if (transform->empty())
            components.erase(transform);
    }

    bool has_changes(const Scene& scene, const ecs::Entity& instance, const resources::ResourceManager& resources) {
        const auto source = scene.prefabs().source_of(instance);
        if (!source.is_valid())
            return false;
        auto changes = TreeWriter{scene.prefabs(), resources}.changes(instance, source);
        if (const auto components = changes.find("components"); components != changes.end()) {
            take_out_place(*components);
            if (components->empty())
                changes.erase(components);
        }
        return !changes.empty();
    }

    void name_parts(const ecs::Entity& root) {
        static std::mt19937 random{std::random_device{}()};
        std::unordered_set<u32> used;
        for (const auto& child : root.children()) {
            const auto* part = child.get<PrefabPart>();
            u32 id = part ? part->id : 0;
            while (id == 0 || !used.insert(id).second)
                id = random();
            if (!part || part->id != id)
                child.set(PrefabPart{id});
            name_parts(child);
        }
    }

    static nlohmann::json document_with(nlohmann::json body) {
        return {{"version", PREFAB_VERSION}, {"prefab", std::move(body)}};
    }

    static nlohmann::json write_as_instance(const TreeWriter& writer, const ecs::Entity& root,
                                            const resources::AssetId& base, const ecs::Entity& source) {
        auto changes = writer.changes(root, source);
        if (const auto components = changes.find("components"); components != changes.end())
            take_out_place(*components);
        return document_with({{"name", root.name()}, {"prefab", base}, {"changes", std::move(changes)}});
    }

    static nlohmann::json write_whole(const TreeWriter& writer, const ecs::Entity& root) {
        auto components = ecs::serialize_components(root, {writer.resources});
        take_out_place(components);
        components.erase(std::string{reflection::type_name<components::PrimaryCamera>()});
        if (root.has<components::Transform>() && !components.contains("Transform"))
            components["Transform"] = nlohmann::json::object();
        return document_with(
            {{"name", root.name()}, {"components", std::move(components)}, {"children", writer.children(root)}});
    }

    nlohmann::json write_new_prefab(const Scene& scene, const ecs::Entity& root,
                                    const resources::ResourceManager& resources) {
        const TreeWriter writer{scene.prefabs(), resources, true};
        const auto* instance = root.get<PrefabInstance>();
        const auto source = instance ? scene.prefabs().find(instance->prefab).value_or(ecs::Entity{}) : ecs::Entity{};
        return source.is_valid() ? write_as_instance(writer, root, instance->prefab, source)
                                 : write_whole(writer, root);
    }

    nlohmann::json write_changed_prefab(const Scene& scene, const ecs::Entity& instance,
                                        const resources::ResourceManager& resources) {
        const TreeWriter writer{scene.prefabs(), resources, true};
        const auto* own = instance.get<PrefabInstance>();
        const auto source = own ? scene.prefabs().find(own->prefab).value_or(ecs::Entity{}) : ecs::Entity{};
        const auto* base = source.is_valid() ? source.get<PrefabInstance>() : nullptr;
        const auto below = base ? scene.prefabs().find(base->prefab).value_or(ecs::Entity{}) : ecs::Entity{};
        auto document =
            below.is_valid() ? write_as_instance(writer, instance, base->prefab, below) : write_whole(writer, instance);
        if (source.is_valid())
            document["prefab"]["name"] = source.name();
        return document;
    }

    static void match(ecs::World& world, const ecs::Entity& entity, const ecs::Entity& source,
                      const std::unordered_set<u64>& parts, const bool is_root) {
        const auto& registry = reflection::TypeRegistry::instance();
        const auto instance = is_root ? *entity.get<PrefabInstance>() : PrefabInstance{};
        const auto* part = is_root ? entity.get<PrefabPart>() : nullptr;
        const u32 id = part ? part->id : 0;
        for (const auto& type : registry.all_types()) {
            const auto* storage = registry.extension<ecs::EcsComponentInfo>(type.id);
            if (storage && storage->has(entity) && !storage->has(source) &&
                type.id != reflection::id_of<components::PrimaryCamera>())
                storage->remove(entity);
        }
        ecs::copy_components(source, entity);
        if (is_root)
            entity.set(instance);
        if (id != 0)
            entity.set(PrefabPart{id});

        std::unordered_set<u64> found;
        for (const auto& original : source.children()) {
            const auto child = part_of(entity, original.get<PrefabPart>()->id);
            if (!child.is_valid()) {
                found.insert(ecs::clone(world, original, entity).id());
                continue;
            }
            found.insert(child.id());
            if (child.name() != original.name())
                child.rename(std::string{original.name()});
            match(world, child, original, parts, false);
        }
        for (const auto& child : entity.children())
            if (parts.contains(child.id()) && !found.contains(child.id()))
                child.destroy();
    }

    static void collect_parts(const ecs::Entity& entity, const ecs::Entity& source, std::unordered_set<u64>& parts,
                              std::vector<ecs::Entity>& others) {
        for (const auto& original : source.children())
            if (const auto child = part_of(entity, original.get<PrefabPart>()->id); child.is_valid()) {
                parts.insert(child.id());
                collect_parts(child, original, parts, others);
            }
        for (const auto& child : entity.children())
            if (!parts.contains(child.id()))
                others.push_back(child);
    }

    static void collect_instances(Scene& scene, const resources::ResourceManager& resources, const ecs::Entity& entity,
                                  std::vector<KeptInstance>& kept) {
        std::vector<ecs::Entity> below = entity.children();
        const auto* instance = entity.get<PrefabInstance>();
        const auto source = instance ? scene.prefabs().find(instance->prefab).value_or(ecs::Entity{}) : ecs::Entity{};
        if (instance && !instance->lost.is_null()) {
            kept.push_back({.root = entity});
            return;
        }
        if (source.is_valid()) {
            KeptInstance found{.root = entity};
            found.changes = TreeWriter{scene.prefabs(), resources, false, false}.changes_of_root(entity, source);
            below.clear();
            collect_parts(entity, source, found.parts, below);
            kept.push_back(std::move(found));
        }
        for (const auto& child : below)
            collect_instances(scene, resources, child, kept);
    }

    static void rebuild(Scene& scene, resources::ResourceManager& resources, const KeptInstance& kept) {
        const auto source = scene.prefabs().find(kept.root.get<PrefabInstance>()->prefab);
        if (!source)
            return;
        match(scene.world(), kept.root, *source, kept.parts, true);
        ecs::ReadContext context{resources};
        TreeReader{scene.prefabs(), scene.world(), context}.changes(kept.changes, kept.root);
    }

    void revert_instance(Scene& scene, const ecs::Entity& instance, resources::ResourceManager& resources) {
        const auto source = scene.prefabs().source_of(instance);
        if (!source.is_valid())
            return;
        KeptInstance kept{.root = instance};
        std::vector<ecs::Entity> others;
        collect_parts(instance, source, kept.parts, others);
        for (const auto& other : others)
            other.destroy();
        const auto changes = TreeWriter{scene.prefabs(), resources, false, false}.changes_of_root(instance, source);
        if (const auto components = changes.find("components");
            components != changes.end() && components->contains("Transform"))
            for (const char* field : {"position", "rotation"})
                kept.changes["components"]["Transform"][field] = components->at("Transform").at(field);
        rebuild(scene, resources, kept);
    }

    static void forget_parts(const ecs::Entity& entity) {
        for (const auto& child : entity.children()) {
            if (!child.has<PrefabPart>())
                continue;
            child.remove<PrefabPart>();
            if (!child.has<PrefabInstance>())
                forget_parts(child);
        }
    }

    void unpack_instance(const ecs::Entity& instance) {
        instance.remove<PrefabInstance>();
        forget_parts(instance);
    }

    void refresh_instances(Scene& scene, resources::ResourceManager& resources) {
        std::vector<KeptInstance> kept;
        collect_instances(scene, resources, scene.root(), kept);
        scene.prefabs().clear();
        for (const auto& instance : kept) {
            if (!instance.root.is_valid())
                continue;
            const auto lost = instance.root.get<PrefabInstance>()->lost;
            if (lost.is_null()) {
                rebuild(scene, resources, instance);
            } else if (scene.prefabs().find(instance.root.get<PrefabInstance>()->prefab)) {
                const auto parent = instance.root.parent();
                instance.root.destroy();
                ecs::ReadContext context{resources};
                TreeReader{scene.prefabs(), scene.world(), context}.entity(lost, parent);
            }
        }
    }
} // namespace star::scene
