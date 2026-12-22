#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "star/math/math.hpp"
#include "star/rendering/render_target.hpp"
#include "star/ui/model.hpp"
#include "star/ui/output_window.hpp"
#include "star/ui/screen.hpp"
#include "star/ui/ui_error.hpp"

namespace Rml {
    class Context;
    class ElementDocument;
} // namespace Rml

namespace star::platform {
    class Window;
} // namespace star::platform

namespace star::graphics {
    class Device;
} // namespace star::graphics

namespace star::rendering {
    class Viewport;
} // namespace star::rendering

namespace star::ui {
    class SideWindow;

    class Canvas {
      public:
        Canvas(std::string name, graphics::Device& device, platform::Window& window);
        ~Canvas();

        Canvas(const Canvas&) = delete;
        Canvas& operator=(const Canvas&) = delete;

        [[nodiscard]] Result<Rml::ElementDocument*, UiError> open(const std::string& file);
        [[nodiscard]] Result<Rml::ElementDocument*, UiError> open_another(const std::string& file);
        void close(const std::string& file);
        [[nodiscard]] Rml::ElementDocument* document(const std::string& file) const;
        void reload();

        [[nodiscard]] Model& create_model(const std::string& name);
        void remove_model(const std::string& name);

        void resize(u32 width, u32 height, f32 scale);

        void show_on(rendering::Viewport* viewport) noexcept {
            m_viewport = viewport;
        }

        void show_on(const OutputWindow& output) noexcept {
            m_output = &output;
        }

        void set_zoom(const f32 zoom) noexcept {
            m_zoom = zoom;
        }

        void place_at(const Vector2& window_position) noexcept {
            m_position = window_position;
        }

        void accept_input(const bool accepts) noexcept {
            m_accepts_input = accepts;
        }

        [[nodiscard]] Rml::Context& context() const noexcept {
            return *m_context;
        }

        [[nodiscard]] platform::Window& window() const noexcept {
            return m_window;
        }

        [[nodiscard]] Handle<graphics::Framebuffer> framebuffer() const noexcept {
            return m_output ? m_output->framebuffer() : Handle<graphics::Framebuffer>{};
        }

        [[nodiscard]] const std::vector<SideWindow*>& sides() const noexcept {
            return m_sides;
        }

        [[nodiscard]] Screen screen_at(const Vector2& pixel) const;

        [[nodiscard]] f32 zoom() const noexcept {
            return m_zoom;
        }

        [[nodiscard]] rendering::Viewport* viewport() const noexcept {
            return m_viewport;
        }

        [[nodiscard]] const Vector2& position() const noexcept {
            return m_position;
        }

        [[nodiscard]] bool accepts_input() const noexcept {
            return m_accepts_input;
        }

        [[nodiscard]] bool is_empty() const noexcept {
            return m_documents.empty();
        }

        [[nodiscard]] u32 width() const noexcept {
            return m_width;
        }

        [[nodiscard]] u32 height() const noexcept {
            return m_height;
        }

        [[nodiscard]] const rendering::RenderTarget& target();

      private:
        friend class SideWindow;

        static void fit(rendering::RenderTarget& target, graphics::Device& device, u32 width, u32 height);

        [[nodiscard]] Vector2 add_side(SideWindow& side);
        void remove_side(const SideWindow& side);

        std::string m_name;
        graphics::Device& m_device;
        platform::Window& m_window;
        Rml::Context* m_context{nullptr};
        std::map<std::string, Rml::ElementDocument*> m_documents;
        std::map<std::string, std::unique_ptr<Model>> m_models;
        KnownTypes m_known_types;

        rendering::Viewport* m_viewport{nullptr};
        const OutputWindow* m_output{nullptr};
        std::vector<SideWindow*> m_sides;
        f32 m_zoom{1.0f};
        rendering::RenderTarget m_target;
        Vector2 m_position{};
        u32 m_width{0};
        u32 m_height{0};
        bool m_accepts_input{true};
    };
} // namespace star::ui
