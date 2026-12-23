#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include "../core/carried.hpp"
#include "star/ui/dom.hpp"

namespace star::ui {
    class Canvas;
} // namespace star::ui

namespace star::editor {
    class Dock;
    class EditorWindow;
    class Popups;
    class ScenePanel;

    class SceneDrag {
      public:
        SceneDrag(EditorWindow& editor, const ui::Canvas& canvas, const Popups& popups, const ScenePanel& scene,
                  const Dock& dock)
            : m_editor(editor), m_canvas(canvas), m_popups(popups), m_scene(scene), m_dock(dock) {}

        void attach(Rml::Element& root, Rml::Element& label);
        void update(bool is_held);
        void cancel();

        [[nodiscard]] bool is_active() const noexcept {
            return m_grabbed && m_grabbed->is_lifted;
        }

      private:
        struct Grabbed {
            std::string asset;
            std::string entity;
            Vector2 pressed;
            bool is_lifted{false};
        };

        void grab(Rml::Element& element, const Vector2& mouse);
        void pick_up();
        void release();
        void hover();
        void land(std::unique_ptr<Carried> carried);
        void show_label();
        [[nodiscard]] bool is_elsewhere(const Vector2& mouse) const;
        [[nodiscard]] bool has_moved_to(const Vector2& mouse) const;
        void fill_label(const std::string& name, const std::string& icon, const std::string& color,
                        const std::string& look = {});
        [[nodiscard]] std::unique_ptr<Carried> carry_asset(const std::string& asset);
        [[nodiscard]] std::unique_ptr<Carried> carry_model(const std::filesystem::path& path);

        EditorWindow& m_editor;
        const ui::Canvas& m_canvas;
        const Popups& m_popups;
        const ScenePanel& m_scene;
        const Dock& m_dock;
        Rml::Element* m_label{nullptr};
        Rml::Element* m_hint{nullptr};
        std::unique_ptr<Carried> m_carried;
        std::unique_ptr<Carried> m_landing;
        std::optional<Grabbed> m_grabbed;
        Vector2 m_mouse;
        std::string m_shown_hint;
        bool m_is_over{false};
    };
} // namespace star::editor
