#pragma once

#include <string>

namespace star::publish {
    [[nodiscard]] std::string escape_xml(const std::string& text);
} // namespace star::publish
