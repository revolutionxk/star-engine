#pragma once

#include "color_filters.hpp"
#include "picture_decorator.hpp"

namespace star::ui {
    class Effects {
      public:
        Effects();

      private:
        PictureInstancer m_picture;
        BlendInstancer m_blend;
        TintInstancer m_tint;
    };
} // namespace star::ui
