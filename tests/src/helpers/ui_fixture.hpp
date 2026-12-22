#pragma once

#include <memory>
#include <string>

#include <RmlUi/Core/ElementDocument.h>
#include <spdlog/sinks/ringbuffer_sink.h>

#include <catch2/catch_test_macros.hpp>

#include "fake_window.hpp"
#include "headless_device.hpp"
#include "platform/sdl/sdl_input.hpp"
#include "project_folder.hpp"
#include "star/core/job_system.hpp"
#include "star/core/logger.hpp"
#include "star/rendering/renderer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/ui/ui.hpp"

namespace test {
    class UiFixture {
      public:
        UiFixture() {
            REQUIRE(m_ready);
            m_resources.set_asset_root(m_project.root());
            m_warnings->set_level(spdlog::level::warn);
            star::Logger::add_sink(m_warnings);
        }

        ~UiFixture() {
            star::Logger::remove_sink(m_warnings);
        }

        UiFixture(const UiFixture&) = delete;
        UiFixture& operator=(const UiFixture&) = delete;

      private:
        std::shared_ptr<spdlog::sinks::ringbuffer_sink_mt> m_warnings{
            std::make_shared<spdlog::sinks::ringbuffer_sink_mt>(16)};
        bool m_ready{HeadlessBgfx::ready()};
        HeadlessDevice m_device;
        star::resources::ResourceManager m_resources{m_device};
        star::JobSystem m_jobs;
        star::rendering::Renderer m_renderer{m_device, m_resources, m_jobs};

      protected:
        void press(const SDL_Keycode key, const SDL_Keymod modifiers = SDL_KMOD_NONE) {
            SDL_Event event{};
            event.type = SDL_EVENT_KEY_DOWN;
            event.key.key = key;
            event.key.mod = modifiers;
            m_input.process_event(event);
            event.type = SDL_EVENT_KEY_UP;
            m_input.process_event(event);
        }

        void type(const char* text) {
            SDL_Event event{};
            event.type = SDL_EVENT_TEXT_INPUT;
            event.text.text = text;
            m_input.process_event(event);
        }

        void move(const star::f32 x, const star::f32 y) {
            SDL_Event event{};
            event.type = SDL_EVENT_MOUSE_MOTION;
            event.motion.x = x;
            event.motion.y = y;
            m_input.process_event(event);
        }

        void mouse_button(const SDL_EventType type) {
            SDL_Event event{};
            event.type = type;
            event.button.button = SDL_BUTTON_LEFT;
            m_input.process_event(event);
        }

        void click(const star::f32 x, const star::f32 y) {
            move(x, y);
            mouse_button(SDL_EVENT_MOUSE_BUTTON_DOWN);
            mouse_button(SDL_EVENT_MOUSE_BUTTON_UP);
        }

        void drag(const star::Vector2& from, const star::Vector2& to) {
            constexpr int STEPS = 4;
            move(from.x, from.y);
            mouse_button(SDL_EVENT_MOUSE_BUTTON_DOWN);
            for (int i = 1; i <= STEPS; ++i) {
                const auto place = from + (to - from) * (static_cast<star::f32>(i) / STEPS);
                move(place.x, place.y);
            }
            mouse_button(SDL_EVENT_MOUSE_BUTTON_UP);
            ui.update();
        }

        void settle() {
            for (int i = 0; i < 4; ++i)
                ui.update();
        }

        [[nodiscard]] std::size_t warnings() const {
            return m_warnings->last_raw().size();
        }

        Rml::ElementDocument& show(const std::string& body, const std::string& links = {}) {
            return show_on(ui.game(), body, links);
        }

        Rml::ElementDocument& show_on(star::ui::Canvas& canvas, const std::string& body, const std::string& links) {
            m_project.add_text(
                "Assets/UI/Test.rml",
                R"(<rml><head><link type="text/rcss" href="/engine/themes.rcss"/>)"
                R"(<link type="text/rcss" href="/engine/controls.rcss"/><style>)"
                R"(body { font-size: 20dp; } #box { position: absolute; left: 10px; top: 10px; }</style>)" +
                    links + "</head><body>" + body + "</body></rml>");
            auto* document = canvas.open("Assets/UI/Test.rml").value();
            document->Show();
            ui.update();
            return *document;
        }

        ProjectFolder m_project{"ui"};
        star::platform::sdl::SDLInput m_input;
        FakeWindow m_window;
        star::ui::Ui ui{m_device, m_resources, m_renderer, m_input, m_window};
    };
} // namespace test
