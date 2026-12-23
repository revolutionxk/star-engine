#include "star/runtime/loading_screen.hpp"

#include "star/scripting/script_host.hpp"
#include "star/ui/canvas.hpp"

namespace star::runtime {
    constexpr f32 SECONDS_BEFORE_OPENING = 0.15f;
    constexpr f32 SECONDS_TO_LEAVE = 0.5f;

    void LoadingScreen::start(const bool is_wanted, const bool opens_now) {
        m_seconds = 0.0f;
        m_steps_left = 0;
        m_is_leaving = false;
        m_is_wanted = is_wanted;
        m_is_open |= opens_now;
    }

    void LoadingScreen::update(const News& news, const f32 delta_time, ui::Canvas* canvas,
                               scripting::ScriptHost* scripts) {
        m_seconds += delta_time;
        m_is_open |= m_is_wanted && !news.is_ready && m_seconds >= SECONDS_BEFORE_OPENING;

        scripting::LoadingLook look{.title = m_title, .progress = news.read};
        if (scripts)
            look = scripts->continue_loading({.title = m_title,
                                              .read = news.read,
                                              .read_share = news.read_share,
                                              .seconds = m_seconds,
                                              .delta = delta_time,
                                              .is_settling = news.is_settling,
                                              .is_ready = news.is_ready,
                                              .is_open = m_is_open,
                                              .is_leaving = m_is_leaving});
        m_steps_left = look.steps_left;
        if (!m_is_open)
            return;

        if (look.is_own_screen)
            m_view.reset();
        else if (canvas && !m_view)
            m_view = std::make_unique<LoadingView>(*canvas);
        if (m_view && !m_is_leaving)
            m_view->show(look, delta_time);

        if (m_is_leaving) {
            m_seconds_to_leave -= delta_time;
        } else if (news.is_ready && look.can_leave) {
            m_is_leaving = true;
            m_seconds_to_leave = look.is_own_screen ? look.seconds_to_leave : m_view ? SECONDS_TO_LEAVE : 0.0f;
            if (m_view)
                m_view->leave();
        }
        if (m_is_leaving && m_seconds_to_leave <= 0.0f)
            stop(scripts);
    }

    void LoadingScreen::stop(scripting::ScriptHost* scripts) {
        if (scripts)
            scripts->end_loading();
        m_view.reset();
        m_steps_left = 0;
        m_is_open = m_is_leaving = m_is_wanted = false;
    }
} // namespace star::runtime
