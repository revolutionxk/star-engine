#pragma once

#include <filesystem>
#include <vector>

#include "log_tail.hpp"
#include "star/core/types.hpp"
#include "star/platform/process.hpp"
#include "star/scripting/script_host.hpp"

namespace star::editor {
    class EditorWindow;

    class Guests {
      public:
        struct Plan {
            u32 count{0};
            bool join{true};
            bool has_server{false};

            [[nodiscard]] bool is_empty() const noexcept {
                return count == 0 && !has_server;
            }
        };

        explicit Guests(EditorWindow& editor) : m_editor(editor) {}

        ~Guests();

        Guests(const Guests&) = delete;
        Guests& operator=(const Guests&) = delete;

        void expect(const Plan& plan) noexcept {
            m_plan = plan;
        }

        [[nodiscard]] bool prepare(const std::filesystem::path& scene_file);
        void start();
        void update(f32 delta_time);
        void stop();

        [[nodiscard]] scripting::NetworkPart part_of_editor() const noexcept;

      private:
        [[nodiscard]] std::filesystem::path folder() const;
        void open(const std::string& name, const std::vector<std::string>& options);

        EditorWindow& m_editor;
        Plan m_plan;
        std::vector<platform::Process> m_running;
        std::vector<platform::Process> m_leaving;
        std::vector<LogTail> m_logs;
        f32 m_since_read{0.0f};
        u32 m_code_revision{0};
    };
} // namespace star::editor
