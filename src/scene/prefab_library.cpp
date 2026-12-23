#include "star/scene/prefab_library.hpp"

#include <ranges>
#include <vector>

#include "entity_tree.hpp"
#include "star/core/logger.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/components/prefab_instance.hpp"
#include "star/scene/prefab.hpp"
#include "star/scene/scene_serializer.hpp"

namespace star::scene {
    using components::PrefabInstance;
    using components::PrefabPart;
    using resources::AssetError;

    PrefabLibrary::PrefabLibrary() {
        ecs::register_world_components(m_world.native());
        m_root = m_world.create("Prefabs");
    }

    Result<ecs::Entity, AssetError> PrefabLibrary::find(const resources::AssetId& prefab) {
        const auto asset = m_resources ? m_resources->resolve(prefab) : std::nullopt;
        if (!asset)
            return fail(AssetError::NotFound, prefab.name.empty() ? prefab.uuid.to_string() : prefab.name);
        if (const auto known = m_sources.find(asset->name); known != m_sources.end())
            return known->second;
        if (!m_opening.insert(asset->name).second)
            return fail(AssetError::Malformed, asset->name, "it contains itself");
        auto source = open(asset->name);
        m_opening.erase(asset->name);
        if (source)
            m_sources.emplace(asset->name, *source);
        return source;
    }

    Result<ecs::Entity, AssetError> PrefabLibrary::open(const std::string& name) {
        auto document = m_resources->load_document(resources::AssetKind::Prefab, name);
        if (!document)
            return std::unexpected(document.error());
        const auto body = document->find("prefab");
        if (body == document->end() || !body->is_object())
            return fail(AssetError::Malformed, name);
        if (document->value("version", 0u) > PREFAB_VERSION)
            return fail(AssetError::Unsupported, name, "a newer version of the engine saved it");

        ecs::ReadContext context{*m_resources};
        try {
            upgrade_prefab(*document);
            const auto source = TreeReader{*this, m_world, context}.entity(*body, m_root);
            for (const auto& problem : context.problems)
                STAR_LOG_WARN(LogCategory::Scene, "{}: {}", name, problem);
            return source;
        } catch (const nlohmann::json::exception& error) {
            return fail(AssetError::Malformed, name, error.what());
        }
    }

    ecs::Entity PrefabLibrary::source_of(const ecs::Entity& entity) {
        const PrefabInstance* instance = nullptr;
        std::size_t depth = 0;
        std::vector<u32> path;
        for (auto step = entity; step.is_valid(); step = step.parent()) {
            if (const auto* found = step.get<PrefabInstance>()) {
                instance = found;
                depth = path.size();
            }
            const auto* part = step.get<PrefabPart>();
            if (!part)
                break;
            path.push_back(part->id);
        }
        if (!instance)
            return {};

        auto source = find(instance->prefab).value_or(ecs::Entity{});
        for (const u32 id : path | std::views::take(depth) | std::views::reverse)
            source = source.is_valid() ? part_of(source, id) : ecs::Entity{};
        return source;
    }

    std::vector<std::string> PrefabLibrary::opened() const {
        const auto names = m_sources | std::views::keys;
        return {names.begin(), names.end()};
    }

    void PrefabLibrary::clear() {
        m_sources.clear();
        for (const auto& source : m_root.children())
            source.destroy();
    }
} // namespace star::scene
