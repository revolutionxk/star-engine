#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

struct SDL_Process;

namespace star::platform {
    class Process {
      public:
        [[nodiscard]] static std::optional<Process> start(const std::vector<std::string>& arguments);

        [[nodiscard]] bool is_running() const;
        void stop() const;

      private:
        struct Close {
            void operator()(SDL_Process* process) const noexcept;
        };

        explicit Process(SDL_Process* process) : m_process(process) {}

        std::unique_ptr<SDL_Process, Close> m_process;
    };
} // namespace star::platform
