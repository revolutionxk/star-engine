#pragma once

#include <functional>
#include <string>
#include <vector>

#include "../ui/panel.hpp"
#include "../ui/properties.hpp"
#include "star/rendering/image_effect.hpp"

namespace star::editor {
    class EditorWindow;

    class RenderingPanel final : public Panel {
      public:
        RenderingPanel(EditorWindow& editor, PropertyInstancer& instancer, Popups& popups, ColorPicker& colors);

        [[nodiscard]] std::string view() const override {
            return "rendering";
        }

        void show_in(ui::Model& model) override;
        void update(f32 delta_time) override;

      private:
        void build();
        void add_color_table();
        void add_environment();
        void add_effects();
        void add_effect(std::size_t place);
        void change_effects(const std::function<void(std::vector<rendering::ImageEffect>&)>& change);

        struct Shown {
            std::vector<Handle<resources::Shader>> effects;
            u32 shader_revision{0};

            bool operator==(const Shown&) const = default;
        };

        [[nodiscard]] Shown current() const;

        EditorWindow& m_editor;
        Popups& m_popups;
        PropertySheet m_sheet;
        Shown m_shown;
    };
} // namespace star::editor
