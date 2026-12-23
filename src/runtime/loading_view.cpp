#include "star/runtime/loading_view.hpp"

#include <algorithm>

#include <RmlUi/Core/ElementDocument.h>

#include "star/core/logger.hpp"
#include "star/scripting/script_host.hpp"
#include "star/ui/canvas.hpp"

namespace star::runtime {
    constexpr const char* MODEL = "loading";
    constexpr const char* DOCUMENT = "engine/loading.rml";
    constexpr f32 BAR_SPEED = 8.0f;

    LoadingView::LoadingView(ui::Canvas& canvas) : m_canvas(canvas) {
        auto& model = canvas.create_model(MODEL);
        model.show("title", m_title);
        model.show("subtitle", m_subtitle);
        model.show("background", m_background);
        model.show("fraction", m_fraction);
        model.show("is_leaving", m_is_leaving);
        if (const auto document = canvas.open(DOCUMENT))
            (*document)->Show(Rml::ModalFlag::None, Rml::FocusFlag::None);
        else
            STAR_LOG_ERROR(LogCategory::Ui, "{}", describe(document.error()));
    }

    LoadingView::~LoadingView() {
        m_canvas.close(DOCUMENT);
        m_canvas.remove_model(MODEL);
    }

    void LoadingView::show(const scripting::LoadingLook& look, const f32 delta_time) {
        m_title = look.title;
        m_subtitle = look.subtitle;
        m_background = look.background;
        const f32 ahead = std::max(look.progress - *m_fraction, 0.0f);
        m_fraction = *m_fraction + ahead * std::min(delta_time * BAR_SPEED, 1.0f);
    }

    void LoadingView::leave() {
        m_fraction = 1.0f;
        m_is_leaving = true;
    }
} // namespace star::runtime
