#pragma once

#include <array>
#include <memory>
#include <span>

#include "star/core/reflection/type_id.hpp"
#include "star/ecs/world.hpp"

struct ecs_query_t;

namespace star::ecs {
    struct Chunk {
        static constexpr std::size_t MAX_COLUMNS = 6;

        const u64* entities{nullptr};
        i32 count{0};
        std::array<void*, MAX_COLUMNS> columns{};
    };

    class TypeQuery {
      public:
        [[nodiscard]] static std::unique_ptr<TypeQuery> create(World& world, std::span<const reflection::TypeId> with,
                                                               std::span<const reflection::TypeId> without);
        ~TypeQuery();

        TypeQuery(const TypeQuery&) = delete;
        TypeQuery& operator=(const TypeQuery&) = delete;

        [[nodiscard]] i32 read(std::size_t columns, std::span<Chunk> chunks) const;

      private:
        TypeQuery(World& world, ecs_query_t* query) : m_world(world), m_query(query) {}

        World& m_world;
        ecs_query_t* m_query;
    };
} // namespace star::ecs
