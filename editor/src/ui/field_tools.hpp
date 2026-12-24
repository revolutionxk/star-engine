#pragma once

namespace star::editor {
    class ColorPicker;
    class Popups;
    class PropertyInstancer;
    class SlotHelper;

    struct FieldTools {
        PropertyInstancer& instancer;
        Popups& popups;
        ColorPicker& colors;
        SlotHelper* slots{nullptr};
    };
} // namespace star::editor
