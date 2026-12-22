#pragma once

#include <set>
#include <string>

#include "star/ui/canvas.hpp"

namespace star::ecs {
    class World;
} // namespace star::ecs

namespace star::ui {
    class SceneScreens {
      public:
        explicit SceneScreens(Canvas& canvas) : m_canvas(canvas) {}

        void sync(const ecs::World& world);
        void clear();

      private:
        Canvas& m_canvas;
        std::set<std::string> m_open;
        std::set<std::string> m_failed;
    };
} // namespace star::ui
