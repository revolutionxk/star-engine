#pragma once

#include <filesystem>
#include <string>
#include <string_view>

#include "star/ecs/entity.hpp"
#include "star/resources/animation/animation_graph.hpp"

namespace star::editor {
    struct Visual {
        const char* icon;
        const char* star_class;

        bool operator==(const Visual&) const = default;
    };

    [[nodiscard]] std::string readable_name(std::string_view type_name);
    [[nodiscard]] Visual visual_of(const ecs::Entity& entity);
    [[nodiscard]] Visual visual_of_component(std::string_view name);
    [[nodiscard]] std::string_view category_of_component(std::string_view name);
    [[nodiscard]] Visual visual_of_group(std::string_view name);
    [[nodiscard]] Visual visual_of_file(std::string_view name, bool is_folder);
    [[nodiscard]] Visual visual_of_node(const resources::GraphNodeBody& body);
    [[nodiscard]] Visual visual_of_parameter(resources::GraphParameter::Kind kind);
    [[nodiscard]] std::string look_of_material(const std::filesystem::path& file);
} // namespace star::editor
