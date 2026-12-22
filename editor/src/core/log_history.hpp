#pragma once

#include <deque>
#include <memory>
#include <mutex>
#include <string>

#include "editor_log_sink.hpp"

namespace star::editor {
    struct LogMessage {
        std::string time;
        std::string from;
        std::string text;
        Severity severity{Severity::Info};
        int times{1};

        [[nodiscard]] bool repeats(const LogMessage& other) const {
            return severity == other.severity && from == other.from && text == other.text;
        }
    };

    class LogHistory {
      public:
        using Messages = std::deque<std::shared_ptr<LogMessage>>;

        static constexpr std::size_t MAX_MESSAGES = 5000;
        static constexpr std::size_t MAX_LENGTH = 2000;

        void write(LogMessage message);
        bool receive();
        void clear();

        [[nodiscard]] const Messages& messages() const noexcept {
            return m_messages;
        }

        [[nodiscard]] int errors() const noexcept {
            return m_errors;
        }

      private:
        std::mutex m_mutex;
        Messages m_arrived;
        Messages m_messages;
        int m_errors{0};
    };
} // namespace star::editor
