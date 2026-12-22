#pragma once

#include <string>
#include <string_view>

#include "star/ecs/entity.hpp"

namespace star::ecs {
    [[nodiscard]] std::string path_between(const Entity& from, const Entity& to);
    [[nodiscard]] Entity find_by_path(const Entity& root, const Entity& from, std::string_view path);
} // namespace star::ecs
