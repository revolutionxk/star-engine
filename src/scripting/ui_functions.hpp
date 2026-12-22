#pragma once

#include <vector>

#include "star/core/types.hpp"
#include "star/math/math.hpp"

namespace star::ui {
    class Canvas;
} // namespace star::ui

namespace star::scripting {
    struct ScreenEvent {
        u64 body{0};
        u64 element{0};
        const char* name{nullptr};
        const char* value{nullptr};
        const char* key{nullptr};
        Vector2 mouse;
        i32 button{0};
        i32 modifiers{0};
    };

    using TellScreen = void(const ScreenEvent* event);

    void show_screens_on(ui::Canvas* canvas);
    void read_screen_styles_again();
    void tell_screens(TellScreen* tell);

    u64 ui_open();
    void ui_close(u64 body);
    void ui_show(u64 body, u8 is_visible);
    void ui_add_style(u64 body, const char* file);
    u64 ui_element(u64 body, const char* tag);
    u64 ui_text(u64 body, const char* text);
    void ui_set_text(u64 element, const char* text);
    i32 ui_markup(u64 body, const char* markup, u64* elements, i32 capacity);
    void ui_insert(u64 parent, u64 element, u64 before);
    void ui_remove(u64 element);
    void ui_set_attribute(u64 element, const char* name, const char* value);
    void ui_hear(u64 body, const char* event);
    void ui_focus(u64 element);
} // namespace star::scripting
