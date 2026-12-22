#pragma once

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace star::editor {
    struct NamedLayout {
        std::string name;
        std::string icon;
        nlohmann::json tree;
    };

    [[nodiscard]] const std::vector<NamedLayout>& layouts();
} // namespace star::editor
