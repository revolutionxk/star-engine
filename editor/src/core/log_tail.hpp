#pragma once

#include <filesystem>
#include <string>

#include "star/core/types.hpp"

namespace star::editor {
    class LogTail {
      public:
        LogTail(std::string name, std::filesystem::path file) : m_name(std::move(name)), m_file(std::move(file)) {}

        void read();

      private:
        void tell(const std::string& line) const;

        std::string m_name;
        std::filesystem::path m_file;
        std::streamoff m_position{0};
    };
} // namespace star::editor
