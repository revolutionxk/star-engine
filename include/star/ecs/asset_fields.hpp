#pragma once

#include <string>
#include <utility>

#include "star/ecs/serialization.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::ecs {
    template<typename T, typename Load>
    void read_asset(const nlohmann::json& j, const char* key, Handle<T>& handle, ReadContext& context, const Load& load,
                    T stand_in = {}) {
        if (!j.contains(key))
            return;
        const auto id = j.value(key, resources::AssetId{});
        if (id.is_empty()) {
            handle = {};
            return;
        }
        if (const auto loaded = load(id)) {
            handle = *loaded;
        } else {
            handle = context.resources.missing<T>(id, std::move(stand_in));
            context.report("'" + std::string{key} + "' is missing, " + describe(loaded.error()));
        }
    }
} // namespace star::ecs
