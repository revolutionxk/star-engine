#pragma once

#include "star/platform/window.hpp"

namespace test {
    class FakeWindow final : public star::platform::Window {
      public:
        void destroy() override {}

        void poll_events() override {}

        void* handle() const override {
            return nullptr;
        }

        void* native_handle() const override {
            return nullptr;
        }

        star::platform::PlatformData platform_data() override {
            return {};
        }

        star::Vector2 size() const override {
            return {800.0f, 600.0f};
        }

        void show() override {}

        void hide() override {}

        void focus() override {}

        bool is_focused() const override {
            return true;
        }

        void set_title(const std::string&) const override {}

        void set_size(int, int) override {}

        void set_cursor(const star::platform::Cursor cursor) override {
            m_cursor = cursor;
        }

        void start_text_input(const star::Vector2&, star::f32) override {
            m_is_typing = true;
        }

        void stop_text_input() override {
            m_is_typing = false;
        }

        [[nodiscard]] star::platform::Cursor cursor() const {
            return m_cursor;
        }

        [[nodiscard]] bool is_typing() const {
            return m_is_typing;
        }

      private:
        star::platform::Cursor m_cursor{star::platform::Cursor::Arrow};
        bool m_is_typing{false};
    };
} // namespace test
