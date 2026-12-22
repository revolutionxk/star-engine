#include "star/ecs/type_query.hpp"

#include <algorithm>

#include "star/ecs/component_registry.hpp"

namespace star::ecs {
    using reflection::TypeId;

    std::unique_ptr<TypeQuery> TypeQuery::create(World& world, const std::span<const TypeId> with,
                                                 const std::span<const TypeId> without) {
        if (with.size() + without.size() > FLECS_TERM_COUNT_MAX)
            return nullptr;
        const auto& registry = reflection::TypeRegistry::instance();
        ecs_query_desc_t wanted{.cache_kind = EcsQueryCacheAuto};
        std::size_t term = 0;
        const auto add = [&](const std::span<const TypeId> types, const ecs_oper_kind_t kind) {
            return std::ranges::all_of(types, [&](const TypeId type) {
                const auto* storage = registry.extension<EcsComponentInfo>(type);
                if (storage) {
                    wanted.terms[term].id = storage->id_in(world.native());
                    wanted.terms[term++].oper = static_cast<i16>(kind);
                }
                return storage != nullptr;
            });
        };
        if (!add(with, EcsAnd) || !add(without, EcsNot))
            return nullptr;
        auto* query = ecs_query_init(world.native(), &wanted);
        return query ? std::unique_ptr<TypeQuery>{new TypeQuery{world, query}} : nullptr;
    }

    TypeQuery::~TypeQuery() {
        ecs_query_fini(m_query);
    }

    i32 TypeQuery::read(const std::size_t columns, const std::span<Chunk> chunks) const {
        auto it = ecs_query_iter(m_world.native(), m_query);
        std::size_t found = 0;
        while (ecs_query_next(&it)) {
            if (it.count == 0)
                continue;
            if (found < chunks.size()) {
                auto& chunk = chunks[found];
                chunk = {.entities = it.entities, .count = it.count};
                for (std::size_t i = 0; i < std::min(columns, Chunk::MAX_COLUMNS); ++i) {
                    const auto field = static_cast<i8>(i);
                    chunk.columns[i] = ecs_field_w_size(&it, ecs_field_size(&it, field), field);
                }
            }
            ++found;
        }
        return static_cast<i32>(found);
    }
} // namespace star::ecs
