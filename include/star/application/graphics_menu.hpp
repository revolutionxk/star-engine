#pragma once

#include <string>

#include "star/application/graphics_settings.hpp"

namespace star::ui {
    class Canvas;
    class Model;
} // namespace star::ui

namespace star::application {
    class GraphicsMenu {
      public:
        GraphicsMenu(ui::Canvas& canvas, GraphicsSettings& settings);
        ~GraphicsMenu();

        GraphicsMenu(const GraphicsMenu&) = delete;
        GraphicsMenu& operator=(const GraphicsMenu&) = delete;

        void update();

      private:
        ui::Canvas& m_canvas;
        GraphicsSettings& m_settings;
        GraphicsSettings m_shown;
        std::string m_level;
        std::string m_shown_level;
        ui::Model& m_model;
    };
} // namespace star::application
