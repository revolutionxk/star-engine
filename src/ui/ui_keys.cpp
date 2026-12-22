#include "ui_keys.hpp"

namespace star::ui {
    Rml::Input::KeyIdentifier rml_key(const platform::KeyCode key) {
        using platform::KeyCode;
        const auto within = [key](const KeyCode first, const KeyCode last) { return key >= first && key <= last; };
        const auto offset = [key](const KeyCode first, const Rml::Input::KeyIdentifier target) {
            const int distance = static_cast<int>(key) - static_cast<int>(first);
            return static_cast<Rml::Input::KeyIdentifier>(static_cast<int>(target) + distance);
        };

        if (within(KeyCode::A, KeyCode::Z))
            return offset(KeyCode::A, Rml::Input::KI_A);
        if (within(KeyCode::Key0, KeyCode::Key9))
            return offset(KeyCode::Key0, Rml::Input::KI_0);
        if (within(KeyCode::F1, KeyCode::F12))
            return offset(KeyCode::F1, Rml::Input::KI_F1);

        switch (key) {
            case KeyCode::Up:
                return Rml::Input::KI_UP;
            case KeyCode::Down:
                return Rml::Input::KI_DOWN;
            case KeyCode::Left:
                return Rml::Input::KI_LEFT;
            case KeyCode::Right:
                return Rml::Input::KI_RIGHT;
            case KeyCode::Space:
                return Rml::Input::KI_SPACE;
            case KeyCode::Enter:
                return Rml::Input::KI_RETURN;
            case KeyCode::Tab:
                return Rml::Input::KI_TAB;
            case KeyCode::Escape:
                return Rml::Input::KI_ESCAPE;
            case KeyCode::Backspace:
                return Rml::Input::KI_BACK;
            case KeyCode::Delete:
                return Rml::Input::KI_DELETE;
            case KeyCode::Insert:
                return Rml::Input::KI_INSERT;
            case KeyCode::Home:
                return Rml::Input::KI_HOME;
            case KeyCode::End:
                return Rml::Input::KI_END;
            case KeyCode::PageUp:
                return Rml::Input::KI_PRIOR;
            case KeyCode::PageDown:
                return Rml::Input::KI_NEXT;
            default:
                return Rml::Input::KI_UNKNOWN;
        }
    }

    int rml_button(const platform::MouseButton button) {
        switch (button) {
            case platform::MouseButton::Left:
                return 0;
            case platform::MouseButton::Right:
                return 1;
            case platform::MouseButton::Middle:
                return 2;
            default:
                return 3;
        }
    }
} // namespace star::ui
