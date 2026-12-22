#pragma once

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "star/core/reflection/json.hpp"
#include "star/core/reflection/reflect.hpp"
#include "star/math/json.hpp"

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::ecs {
    struct WriteContext {
        const resources::ResourceManager& resources;
        bool writes_defaults{false};
    };

    struct ReadContext {
        resources::ResourceManager& resources;
        std::string place{};
        std::vector<std::string> problems{};

        void report(const std::string& problem) {
            problems.push_back(place.empty() ? problem : place + ": " + problem);
        }
    };

    template<reflection::Reflected T>
    [[nodiscard]] nlohmann::json to_json(const T& value, const WriteContext&) {
        return reflection::write_json(value);
    }

    template<reflection::Reflected T>
    void from_json(const nlohmann::json& j, T& value, ReadContext& context) {
        reflection::read_json(j, value, [&context](const std::string& problem) { context.report(problem); });
    }
} // namespace star::ecs
