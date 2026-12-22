#include "log_history.hpp"

#include <utility>

namespace star::editor {
    static void shorten(std::string& text) {
        if (text.size() <= LogHistory::MAX_LENGTH)
            return;
        auto end = LogHistory::MAX_LENGTH;
        while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80)
            --end;
        text = text.substr(0, end) + "\u2026";
    }

    static void append(LogHistory::Messages& messages, std::shared_ptr<LogMessage> message) {
        if (!messages.empty() && messages.back()->repeats(*message)) {
            messages.back()->time = std::move(message->time);
            messages.back()->times += message->times;
            return;
        }
        messages.push_back(std::move(message));
        if (messages.size() > LogHistory::MAX_MESSAGES)
            messages.pop_front();
    }

    void LogHistory::write(LogMessage message) {
        shorten(message.text);
        const std::scoped_lock lock{m_mutex};
        append(m_arrived, std::make_shared<LogMessage>(std::move(message)));
    }

    bool LogHistory::receive() {
        Messages arrived;
        {
            const std::scoped_lock lock{m_mutex};
            arrived.swap(m_arrived);
        }
        for (auto& message : arrived) {
            if (message->severity == Severity::Error)
                m_errors += message->times;
            append(m_messages, std::move(message));
        }
        return !arrived.empty();
    }

    void LogHistory::clear() {
        m_messages.clear();
    }
} // namespace star::editor
