#pragma once

#include <string>

#include <flecs.h>

#include "star/core/types.hpp"

namespace star::ecs {
    inline bool name_taken(const flecs::world& world, const flecs::entity_t parent, const std::string& name,
                           const flecs::entity_t self) {
        const flecs::entity_t scope = parent != 0 && world.is_alive(parent) ? parent : 0;
        const flecs::entity_t found = ecs_lookup_child(world.c_ptr(), scope, name.c_str());
        return found != 0 && found != self;
    }

    inline std::string unique_child_name(const flecs::world& world, const flecs::entity_t parent,
                                         const std::string& base, const flecs::entity_t self) {
        if (base.empty())
            return base;

        if (world.is_deferred()) {
            const std::string tag = " #" + std::to_string(self);
            return base.ends_with(tag) ? base : base + tag;
        }

        if (!name_taken(world, parent, base, self))
            return base;

        const auto numbered = [&base](const u32 number) { return base + " (" + std::to_string(number) + ")"; };

        u32 taken = 0;
        u32 available = 1;
        while (name_taken(world, parent, numbered(available), self)) {
            taken = available;
            available *= 2;
        }
        while (available - taken > 1) {
            const u32 middle = taken + (available - taken) / 2;
            if (name_taken(world, parent, numbered(middle), self))
                taken = middle;
            else
                available = middle;
        }
        return numbered(available);
    }

    inline void reparent(const flecs::entity entity, const flecs::entity_t parent, const std::string& name) {
        const flecs::world world = entity.world();
        if (!name.empty())
            entity.set_name(nullptr);

        if (parent != 0) {
            world.entity(parent).add(flecs::OrderedChildren);
            entity.child_of(parent);
        } else {
            entity.remove(flecs::ChildOf, flecs::Wildcard);
        }

        if (!name.empty())
            entity.set_name(unique_child_name(world, parent, name, entity.id()).c_str());
    }
} // namespace star::ecs
