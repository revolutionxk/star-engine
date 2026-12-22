#include "star/ui/scene_screens.hpp"

#include <map>

#include <RmlUi/Core/ElementDocument.h>

#include "star/core/logger.hpp"
#include "star/ecs/world.hpp"
#include "star/ui/components/ui_screen.hpp"

namespace star::ui {
    void SceneScreens::sync(const ecs::World& world) {
        std::map<std::string, bool> wanted;
        world.each<const components::UiScreen>([&wanted](const ecs::Entity&, const components::UiScreen& screen) {
            if (!screen.document.empty())
                wanted[screen.document] |= screen.visible;
        });

        std::erase_if(m_open, [&](const std::string& file) {
            if (wanted.contains(file))
                return false;
            m_canvas.close(file);
            return true;
        });
        std::erase_if(m_failed, [&wanted](const std::string& file) { return !wanted.contains(file); });

        for (const auto& [file, visible] : wanted) {
            if (m_failed.contains(file))
                continue;
            const auto opened = m_canvas.open(file);
            if (!opened) {
                STAR_LOG_WARN(LogCategory::Ui, "{}", describe(opened.error()));
                m_failed.insert(file);
                continue;
            }
            m_open.insert(file);
            if (visible && !(*opened)->IsVisible())
                (*opened)->Show(Rml::ModalFlag::None, Rml::FocusFlag::None);
            else if (!visible && (*opened)->IsVisible())
                (*opened)->Hide();
        }
    }

    void SceneScreens::clear() {
        for (const auto& file : m_open)
            m_canvas.close(file);
        m_open.clear();
        m_failed.clear();
    }
} // namespace star::ui
