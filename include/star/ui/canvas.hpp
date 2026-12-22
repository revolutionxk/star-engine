#pragma once

#include <map>
#include <string>

#include "star/math/math.hpp"
#include "star/rendering/render_target.hpp"
#include "star/ui/ui_error.hpp"

namespace Rml {
    class Context;
    class ElementDocument;
} // namespace Rml

namespace star::graphics {
    class Device;
} // namespace star::graphics

namespace star::rendering {
    class Viewport;
} // namespace star::rendering

namespace star::ui {
    class Canvas {
      public:
        Canvas(std::string name, graphics::Device& device);
        ~Canvas();

        Canvas(const Canvas&) = delete;
        Canvas& operator=(const Canvas&) = delete;

        [[nodiscard]] Result<Rml::ElementDocument*, UiError> open(const std::string& file);
        void close(const std::string& file);
        [[nodiscard]] Rml::ElementDocument* document(const std::string& file) const;
        void reload();

        void resize(u32 width, u32 height, f32 scale);

        void show_on(rendering::Viewport* viewport) noexcept {
            m_viewport = viewport;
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
        std::string m_name;
        graphics::Device& m_device;
        Rml::Context* m_context{nullptr};
        std::map<std::string, Rml::ElementDocument*> m_documents;

        rendering::Viewport* m_viewport{nullptr};
        rendering::RenderTarget m_target;
        Vector2 m_position{};
        u32 m_width{0};
        u32 m_height{0};
        bool m_accepts_input{true};
    };
} // namespace star::ui
