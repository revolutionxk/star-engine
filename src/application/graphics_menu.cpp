#include "star/application/graphics_menu.hpp"

#include <algorithm>

#include "star/ui/canvas.hpp"

namespace star::application {
    constexpr const char* MODEL = "graphics";
    constexpr const char* OWN_CHOICES = "Custom";

    static std::string name_of(const rendering::RenderQuality& quality) {
        const auto level = quality.level();
        return level ? std::string{rendering::QUALITY_LEVELS.labels[static_cast<std::size_t>(*level)]} : OWN_CHOICES;
    }

    GraphicsMenu::GraphicsMenu(ui::Canvas& canvas, GraphicsSettings& settings)
        : m_canvas(canvas), m_settings(settings), m_shown(settings), m_level(name_of(settings.quality)),
          m_shown_level(m_level), m_model(canvas.create_model(MODEL)) {
        m_model.show("level", m_level);
        m_model.show("quality", m_settings.quality);
        m_model.show("vsync", m_settings.vsync);
        m_model.show("limits_frames", m_settings.limits_frames);
        m_model.show("most_frames", m_settings.most_frames);
    }

    GraphicsMenu::~GraphicsMenu() {
        m_canvas.remove_model(MODEL);
    }

    void GraphicsMenu::update() {
        if (m_level != m_shown_level) {
            const auto& levels = rendering::QUALITY_LEVELS.labels;
            const auto chosen = std::ranges::find(levels, m_level);
            if (chosen != levels.end())
                m_settings.quality =
                    rendering::RenderQuality::of(static_cast<rendering::QualityLevel>(chosen - levels.begin()));
            m_shown_level = m_level;
        }
        if (m_settings == m_shown)
            return;
        m_shown = m_settings;
        m_level = m_shown_level = name_of(m_settings.quality);
        m_model.changed();
    }
} // namespace star::application
