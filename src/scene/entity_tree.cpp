#include "entity_tree.hpp"

#include <algorithm>
#include <vector>

#include "star/ecs/clone.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/scene/components/prefab_instance.hpp"
#include "star/scene/prefab_library.hpp"

namespace star::scene {
    using components::PrefabInstance;
    using components::PrefabPart;

    static bool is_part(const ecs::Entity& entity, const u32 id) {
        const auto* part = entity.get<PrefabPart>();
        return part && part->id == id;
    }

    ecs::Entity part_of(const ecs::Entity& parent, const u32 id) {
        const auto children = parent.children();
        const auto it = std::ranges::find_if(children, [id](const auto& child) { return is_part(child, id); });
        return it != children.end() ? *it : ecs::Entity{};
    }

    nlohmann::json TreeWriter::entity(const ecs::Entity& entity) const {
        nlohmann::json node{{"name", entity.name()}};
        const auto* part = entity.get<PrefabPart>();
        const auto* instance = entity.get<PrefabInstance>();
        if (instance && !instance->lost.is_null()) {
            auto lost = instance->lost;
            lost["name"] = entity.name();
            return lost;
        }
        if (has_ids && part)
            node["id"] = part->id;
        if (instance)
            if (const auto source = prefabs.find(instance->prefab)) {
                node["prefab"] = instance->prefab;
                node["changes"] = changes_of_root(entity, *source);
                return node;
            }

        node["components"] = ecs::serialize_components(entity, {resources});
        if (auto below = children(entity); !below.empty())
            node["children"] = std::move(below);
        return node;
    }

    nlohmann::json TreeWriter::children(const ecs::Entity& parent) const {
        auto nodes = nlohmann::json::array();
        for (const auto& child : parent.children())
            nodes.push_back(entity(child));
        return nodes;
    }

    nlohmann::json TreeWriter::changes(const ecs::Entity& entity, const ecs::Entity& source) const {
        auto changed = nlohmann::json::object();
        const ecs::WriteContext everything{resources, true};
        const auto now = ecs::serialize_components(entity, everything);
        const auto before = ecs::serialize_components(source, everything);
        for (const auto& [type, values] : now.items()) {
            const auto old = before.find(type);
            if (old == before.end()) {
                changed["components"][type] = ecs::serialize_components(entity, {resources}).at(type);
                continue;
            }
            for (const auto& [field, value] : values.items())
                if (const auto kept = old->find(field); kept == old->end() || *kept != value)
                    changed["components"][type][field] = value;
        }
        for (const auto& [type, values] : before.items())
            if (!now.contains(type) && type != reflection::type_name<components::PrimaryCamera>())
                changed["without"].push_back(type);

        std::vector<ecs::Entity> matched;
        for (const auto& original : source.children()) {
            const auto id = original.get<PrefabPart>()->id;
            const auto child = part_of(entity, id);
            if (!child.is_valid()) {
                changed["missing"].push_back(id);
                continue;
            }
            matched.push_back(child);
            auto below = changes(child, original);
            if (child.name() != original.name())
                below["name"] = child.name();
            if (!below.empty())
                changed["children"][std::to_string(id)] = std::move(below);
        }
        if (has_added)
            for (const auto& child : entity.children())
                if (std::ranges::find(matched, child) == matched.end())
                    changed["added"].push_back(this->entity(child));
        return changed;
    }

    nlohmann::json TreeWriter::changes_of_root(const ecs::Entity& entity, const ecs::Entity& source) const {
        auto changed = changes(entity, source);
        const auto now = ecs::serialize_components(entity, {resources});
        if (const auto transform = now.find("Transform"); transform != now.end())
            for (const char* field : {"position", "rotation"})
                changed["components"]["Transform"][field] = transform->at(field);
        return changed;
    }

    ecs::Entity TreeReader::entity(const nlohmann::json& node, const ecs::Entity& parent) const {
        if (!node.is_object()) {
            context.report("a damaged entity was left out");
            return {};
        }

        const auto named = node.find("name");
        const auto name = named != node.end() && named->is_string() ? named->get<std::string>() : std::string{};
        ecs::Entity entity;
        if (node.contains("prefab")) {
            entity = instance(node, parent, name);
        } else {
            entity = world.create();
            entity.child_of(parent, name);
            context.place = std::string{entity.name()};
            if (const auto components = node.find("components"); components != node.end())
                ecs::deserialize_components(entity, *components, context);
            if (const auto below = node.find("children"); below != node.end())
                children(*below, entity);
        }
        if (const auto id = node.find("id"); id != node.end() && id->is_number_unsigned())
            entity.set(PrefabPart{id->get<u32>()});
        return entity;
    }

    ecs::Entity TreeReader::instance(const nlohmann::json& node, const ecs::Entity& parent,
                                     const std::string& name) const {
        const auto prefab = node.at("prefab").get<resources::AssetId>();
        const auto source = prefabs.find(prefab);
        if (!source) {
            const auto entity = world.create();
            entity.child_of(parent, name);
            entity.set(PrefabInstance{.prefab = prefab, .lost = node});
            context.place = std::string{entity.name()};
            context.report("the prefab was not opened, " + describe(source.error()) + ". Its changes were kept");
            return entity;
        }

        const auto entity = ecs::clone(world, *source, parent, name);
        entity.set(PrefabInstance{.prefab = prefab});
        context.place = std::string{entity.name()};
        if (const auto changed = node.find("changes"); changed != node.end())
            changes(*changed, entity);
        return entity;
    }

    void TreeReader::children(const nlohmann::json& nodes, const ecs::Entity& parent) const {
        if (!nodes.is_array()) {
            context.report("the list of entities is damaged and was left out");
            return;
        }
        for (const auto& node : nodes)
            entity(node, parent);
    }

    void TreeReader::changes(const nlohmann::json& changes, const ecs::Entity& entity) const {
        const auto& registry = reflection::TypeRegistry::instance();
        if (const auto name = changes.find("name"); name != changes.end())
            entity.rename(name->get<std::string>());
        if (const auto without = changes.find("without"); without != changes.end())
            for (const auto& type : *without)
                if (const auto* info = registry.find(type.get<std::string>()))
                    registry.extension<ecs::EcsComponentInfo>(info->id)->remove(entity);
        if (const auto components = changes.find("components"); components != changes.end())
            ecs::deserialize_components(entity, *components, context);
        if (const auto missing = changes.find("missing"); missing != changes.end())
            for (const auto& id : *missing)
                if (const auto child = part_of(entity, id.get<u32>()); child.is_valid())
                    child.destroy();
        if (const auto below = changes.find("children"); below != changes.end())
            for (const auto& [id, changed] : below->items())
                if (const auto child = part_of(entity, static_cast<u32>(std::stoul(id))); child.is_valid())
                    this->changes(changed, child);
                else
                    context.report("changes to a part that left the prefab were dropped");
        if (const auto added = changes.find("added"); added != changes.end())
            children(*added, entity);
    }
} // namespace star::scene
