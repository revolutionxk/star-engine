#include "star/application/loading_view.hpp"

#include <algorithm>

#include <RmlUi/Core/ElementDocument.h>

#include "star/core/logger.hpp"
#include "star/ui/canvas.hpp"

namespace star::application {
    constexpr const char* MODEL = "loading";
    constexpr const char* DOCUMENT = "engine/loading.rml";
    constexpr f32 SECONDS_TO_LEAVE = 0.6f;
    constexpr f32 BAR_SPEED = 8.0f;

    LoadingView::LoadingView(ui::Canvas& canvas, std::string title)
        : m_canvas(canvas), m_seconds_left(SECONDS_TO_LEAVE), m_title(std::move(title)) {
        auto& model = canvas.create_model(MODEL);
        model.show("title", m_title);
        model.show("fraction", m_fraction);
        model.show("is_leaving", m_is_leaving);
        if (const auto document = canvas.open(DOCUMENT))
            (*document)->Show();
        else
            STAR_LOG_ERROR(LogCategory::Application, "{}", describe(document.error()));
    }

    LoadingView::~LoadingView() {
        m_canvas.close(DOCUMENT);
        m_canvas.remove_model(MODEL);
    }

    void LoadingView::update(const f32 progress, const f32 delta_time) {
        const f32 ahead = std::max(progress - *m_fraction, 0.0f);
        m_fraction = *m_fraction + ahead * std::min(delta_time * BAR_SPEED, 1.0f);
        if (is_leaving())
            m_seconds_left -= delta_time;
    }

    void LoadingView::leave() {
        m_fraction = 1.0f;
        m_is_leaving = true;
    }
} // namespace star::application
