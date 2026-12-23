#include "opening_sheet.hpp"

#include <algorithm>

#include <spdlog/fmt/fmt.h>

#include "../editor_window.hpp"
#include "popups.hpp"

namespace star::editor {
    constexpr f32 SECONDS_BEFORE_SHOWING = 0.15f;
    constexpr f32 BAR_SPEED = 9.0f;

    OpeningSheet::OpeningSheet(ui::Model& model, EditorWindow& editor, Popups& popups)
        : m_editor(editor), m_popups(popups) {
        model.show("title", m_title);
        model.show("detail", m_detail);
        model.show("count", m_count);
        model.show("fraction", m_fraction);
    }

    void OpeningSheet::update(const f32 delta_time) {
        const auto opening = m_editor.opening();
        if (!opening) {
            if (m_is_open)
                m_popups.close_all();
            m_waited = 0.0f;
            return;
        }

        m_waited += delta_time;
        if (!m_is_open && m_waited < SECONDS_BEFORE_SHOWING)
            return;
        const auto& [title, detail, progress] = *opening;
        if (!m_is_open) {
            m_is_open = true;
            m_fraction = 0.0f;
            m_popups.close_all();
            m_popups.open_sheet("opening", false, [this] { m_is_open = false; });
        }
        m_title = title;
        m_detail = detail;
        m_count = progress.ready > 0 ? fmt::format("{} of {}", progress.ready, progress.total) : "";
        const f32 ahead = std::max(progress.fraction() - *m_fraction, 0.0f);
        m_fraction = *m_fraction + ahead * std::min(delta_time * BAR_SPEED, 1.0f);
    }
} // namespace star::editor
