#include "asset_kinds.hpp"

#include <algorithm>
#include <filesystem>
#include <initializer_list>
#include <string_view>

#include "star/core/text.hpp"
#include "star/project/project.hpp"
#include "star/resources/source/asset_id.hpp"

namespace star::editor {
    namespace layout = project::layout;

    static bool ends_in(const std::string& name, const std::initializer_list<std::string_view> extensions) {
        return std::ranges::contains(extensions, lowercase(std::filesystem::path{name}.extension().string()));
    }

    bool is_model(const std::string& name) {
        return ends_in(name, {".glb", ".gltf"});
    }

    bool is_mesh(const std::string& name) {
        return is_model(name) || name.contains("#m") || resources::is_builtin(name);
    }

    bool is_picture(const std::string& name) {
        return ends_in(name, {".png", ".jpg", ".jpeg", ".tga"});
    }

    bool is_color_table(const std::string& name) {
        return is_picture(name) || ends_in(name, {".cube"});
    }

    bool is_photo(const std::string& name) {
        return ends_in(name, {".hdr"});
    }

    bool is_ground(const std::string& name) {
        return is_picture(name) || ends_in(name, {layout::TERRAIN_EXTENSION});
    }

    bool is_material(const std::string& name) {
        return ends_in(name, {layout::MATERIAL_EXTENSION});
    }

    bool is_prefab(const std::string& name) {
        return ends_in(name, {layout::PREFAB_EXTENSION});
    }

    bool is_shader(const std::string& name) {
        return ends_in(name, {layout::SHADER_EXTENSION});
    }

    bool is_graph(const std::string& name) {
        return ends_in(name, {layout::GRAPH_EXTENSION});
    }
} // namespace star::editor
