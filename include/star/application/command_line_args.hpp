#pragma once

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "star/core/types.hpp"

namespace star::application {
    class CommandLineArgs {
      public:
        CommandLineArgs() = default;
        CommandLineArgs(int argc, const char* argv[]);

        void parse(int argc, const char* argv[]);

        [[nodiscard]] bool has_flag(const std::string& name) const;

        [[nodiscard]] std::string value(const std::string& name, const std::string& fallback) const;
        [[nodiscard]] std::string value(const std::string& name, const char* fallback) const;
        [[nodiscard]] i32 value(const std::string& name, i32 fallback) const;
        [[nodiscard]] f32 value(const std::string& name, f32 fallback) const;
        [[nodiscard]] bool value(const std::string& name, bool fallback) const;

        [[nodiscard]] const std::vector<std::string>& positional() const noexcept {
            return m_positional;
        }

        [[nodiscard]] const std::vector<std::string>& all() const noexcept {
            return m_all;
        }

        [[nodiscard]] const std::string& executable_path() const noexcept {
            return m_executable_path;
        }

      private:
        [[nodiscard]] const std::string* find(const std::string& name) const;

        std::string m_executable_path;
        std::vector<std::string> m_all;
        std::vector<std::string> m_positional;
        std::unordered_map<std::string, std::string> m_values;
        std::unordered_set<std::string> m_flags;
    };
} // namespace star::application
