#pragma once

#include <string>
#include <utility>
#include <vector>

namespace star::ui {
    using Declaration = std::pair<std::string, std::string>;

    void translate_declaration(const std::string& name, const std::string& value, std::vector<Declaration>& into);
} // namespace star::ui
