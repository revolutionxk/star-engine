#include "console_panel.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

#include <spdlog/pattern_formatter.h>

#include "star/core/logger.hpp"
#include "star/platform/system.hpp"

namespace star::editor {
    static const char* name_of(const LogLevel level) {
        switch (level) {
            case LogLevel::Error:
                return "error";
            case LogLevel::Warning:
                return "warning";
            case LogLevel::Info:
                break;
        }
        return "info";
    }

    ConsolePanel::ConsolePanel()
        : Panel("Console", "terminal", Region::Bottom),
          m_filters({{"Info", "info"}, {"Warnings", "warning"}, {"Errors", "error"}}) {
        const auto sink = std::make_shared<EditorLogSink_mt>([this](std::string line, const LogLevel level) {
            const auto time_end = line.find('\t');
            const auto from_end = line.find('\t', time_end + 1);
            const std::scoped_lock lock{m_mutex};
            m_arrived.push_back({.time = line.substr(0, time_end),
                                 .from = line.substr(time_end + 1, from_end - time_end - 1),
                                 .text = line.substr(from_end + 1),
                                 .level = name_of(level)});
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
        });
        model.on("clear", [this] { m_all.clear(); });
        model.on("copy", [](const std::string& text) { platform::set_clipboard_text(text); });
    }

    bool ConsolePanel::passes(const Row& row) const {
        const auto filter = std::ranges::find(*m_filters, row.level, &Filter::level);
        return filter->is_on && (m_search->empty() || row.text.contains(*m_search) || row.from.contains(*m_search));
    }

    void ConsolePanel::update(const f32) {
        {
            const std::scoped_lock lock{m_mutex};
            std::ranges::move(m_arrived, std::back_inserter(m_all));
            m_arrived.clear();
        }
        if (m_all.size() > MAX_ROWS)
            m_all.erase(m_all.begin(), m_all.end() - MAX_ROWS);
        if (!is_visible())
            return;

        std::vector<Row> shown;
        std::ranges::copy_if(m_all, std::back_inserter(shown), [this](const Row& row) { return passes(row); });
        m_rows.set(std::move(shown));
    }
} // namespace star::editor
