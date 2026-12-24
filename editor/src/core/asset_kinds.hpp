#pragma once

#include <string>

namespace star::editor {
    [[nodiscard]] bool is_model(const std::string& name);
    [[nodiscard]] bool is_mesh(const std::string& name);
    [[nodiscard]] bool is_picture(const std::string& name);
    [[nodiscard]] bool is_color_table(const std::string& name);
    [[nodiscard]] bool is_photo(const std::string& name);
    [[nodiscard]] bool is_ground(const std::string& name);
    [[nodiscard]] bool is_material(const std::string& name);
    [[nodiscard]] bool is_prefab(const std::string& name);
    [[nodiscard]] bool is_shader(const std::string& name);
    [[nodiscard]] bool is_graph(const std::string& name);
} // namespace star::editor
