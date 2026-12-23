#include "effects.hpp"

#include <RmlUi/Core/Factory.h>

namespace star::ui {
    Effects::Effects() {
        Rml::Factory::RegisterDecoratorInstancer("picture", &m_picture);
        Rml::Factory::RegisterFilterInstancer("mix-blend", &m_blend);
        Rml::Factory::RegisterFilterInstancer("tint", &m_tint);
    }
} // namespace star::ui
