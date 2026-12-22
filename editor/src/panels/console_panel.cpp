#include "console_panel.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include <spdlog/pattern_formatter.h>

#include "../core/log_text.hpp"
#include "../ui/popups.hpp"
#include "star/core/logger.hpp"
#include "star/core/text.hpp"
#include "star/platform/system.hpp"
#include "star/ui/dom.hpp"

namespace star::editor {
    constexpr std::array TOPICS{
        std::pair{LogCategory::Rendering, "drawing"}, std::pair{LogCategory::Graphics, "drawing"},
        std::pair{LogCategory::Physics, "world"},     std::pair{LogCategory::Scene, "world"},
        std::pair{LogCategory::Audio, "world"},       std::pair{LogCategory::Resources, "assets"},
        std::pair{LogCategory::Network, "assets"},    std::pair{LogCategory::Game, "game"},
        std::pair{LogCategory::Scripting, "game"},
    };

    static const char* name_of(const Severity severity) {
        switch (severity) {
            case Severity::Error:
                return "error";
            case Severity::Warning:
                return "warning";
            case Severity::Info:
                break;
        }
        return "info";
    }

    static std::string topic_of(const std::string_view category) {
        const auto topic =
            std::ranges::find(TOPICS, category, [](const auto& entry) { return to_string(entry.first); });
        return topic != TOPICS.end() ? topic->second : "engine";
    }

    static std::string title_of(const std::string& category) {
        return category.size() > 2 ? category.substr(0, 1) + lowercase(category.substr(1)) : category;
    }

    ConsolePanel::ConsolePanel(Popups& popups)
        : Panel("Console", "terminal"), m_popups(popups), m_filters({{"Messages", name_of(Severity::Info)},
                                                                     {"Warnings", name_of(Severity::Warning)},
                                                                     {"Errors", name_of(Severity::Error)}}) {
        const auto sink = std::make_shared<EditorLogSink_mt>([this](const std::string& line, const Severity severity) {
            const auto time_end = line.find('\t');
            const auto from_end = line.find('\t', time_end + 1);
            m_history.write({.time = line.substr(0, time_end),
                             .from = line.substr(time_end + 1, from_end - time_end - 1),
                             .text = line.substr(from_end + 1),
                             .severity = severity});
        });
        sink->set_level(spdlog::level::info);
        sink->set_formatter(
            std::make_unique<spdlog::pattern_formatter>("%T\t%n\t%v", spdlog::pattern_time_type::local, ""));
        m_sink = sink;
        Logger::add_sink(m_sink);
    }

    ConsolePanel::~ConsolePanel() {
        Logger::remove_sink(m_sink);
    }

    void ConsolePanel::show_in(ui::Model& model) {
        model.show("search", m_search);
        model.show("filters", m_filters);
        m_rows.show_in(model, "rows");
        model.on("toggle", [this](const int index) {
            auto filters = *m_filters;
            auto& is_on = filters[static_cast<std::size_t>(index)].is_on;
            is_on = !is_on;
            m_filters = std::move(filters);
            m_has_changed = true;
        });
        model.on("clear", [this] { clear(); });
        model.on("copy", [](const std::string& text) { platform::set_clipboard_text(text); });
        model.on("press", [this](Rml::Event& event, const std::string& text, const int button) {
            if (button == ui::RIGHT_BUTTON)
                open_menu(ui::mouse_of(event), text);
        });
        model.on("show_latest", [this] { m_rows.scroll_to(static_cast<int>(m_shown.size()) - 1); });
    }

    void ConsolePanel::open_menu(const Vector2& at, const std::string& text) {
        m_popups.open_menu(
            at, {{.label = "Copy message", .action = [text] { platform::set_clipboard_text(text); }, .icon = "copy"},
                 {.label = "Copy all", .action = [this] { platform::set_clipboard_text(shown_text()); }},
                 {},
                 {.label = "Clear", .action = [this] { clear(); }, .icon = "trash-2"}});
    }

    ConsolePanel::Row ConsolePanel::row_of(const LogMessage& message) {
        return {.time = message.time,
                .from = title_of(message.from),
                .topic = topic_of(message.from),
                .text = message.text,
                .colored = colored(message.text),
                .level = name_of(message.severity),
                .times = message.times};
    }

    std::string ConsolePanel::shown_text() const {
        std::string text;
        for (const auto& message : m_shown)
            text += message->time + "  " + title_of(message->from) + "  " + message->text + "\n";
        return text;
    }

    void ConsolePanel::clear() {
        m_history.clear();
        m_has_changed = true;
    }

    void ConsolePanel::publish() {
        auto filters = *m_filters;
        for (auto& filter : filters)
            filter.count = 0;
        m_shown.clear();
        for (const auto& message : m_history.messages()) {
            auto& filter = filters[static_cast<std::size_t>(message->severity)];
            filter.count += message->times;
            if (filter.is_on && (contains_ignoring_case(message->text, m_searched) ||
                                 contains_ignoring_case(message->from, m_searched)))
                m_shown.push_back(message);
        }
        m_filters = std::move(filters);
        m_rows.set(m_shown.size(), [this](const std::size_t index) { return row_of(*m_shown[index]); });
    }

    void ConsolePanel::update(const f32) {
        m_has_changed |= m_history.receive();
        if (!is_visible())
            return;

        m_seen_errors = m_history.errors();
        if (*m_search != m_searched) {
            m_searched = *m_search;
            m_has_changed = true;
        }
        if (std::exchange(m_has_changed, false))
            publish();
    }
} // namespace star::editor
