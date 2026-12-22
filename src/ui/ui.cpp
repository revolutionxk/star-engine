#include "star/ui/ui.hpp"

#include <algorithm>
#include <ranges>
#include <utility>

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Element.h>

#include "star/core/assert.hpp"
#include "star/core/logger.hpp"
#include "star/platform/window.hpp"
#include "star/rendering/renderer.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/ui/scene_screens.hpp"
#include "ui_files.hpp"
#include "ui_keys.hpp"
#include "ui_pass.hpp"
#include "ui_renderer.hpp"
#include "ui_system.hpp"

namespace star::ui {
    constexpr i32 INPUT_PRIORITY = 100;
    constexpr f32 REFERENCE_HEIGHT = 1080.0f;

    Ui::Ui(graphics::Device& device, resources::ResourceManager& resources, rendering::Renderer& renderer,
           platform::Input& input, platform::Window& window)
        : m_input(input), m_window(window), m_target_renderer(renderer), m_system(std::make_unique<UiSystem>(window)),
          m_files(std::make_unique<UiFiles>(resources)), m_renderer(std::make_unique<UiRenderer>(device, resources)) {
        STAR_ASSERT(!Rml::GetSystemInterface(), "There can be only one Ui");
        Rml::SetSystemInterface(m_system.get());
        Rml::SetFileInterface(m_files.get());
        Rml::SetRenderInterface(m_renderer.get());
        Rml::Initialise();
        Rml::LoadFontFace("engine/fonts/B612-Regular.ttf", true);
        Rml::LoadFontFace("engine/fonts/B612-Bold.ttf");

        m_game = &create_canvas("game");
        m_screens = std::make_unique<SceneScreens>(*m_game);

        renderer.add_pass(std::make_unique<UiPass>(UiPass::Stage::Viewports, *m_renderer, m_canvases));
        renderer.add_pass(std::make_unique<UiPass>(UiPass::Stage::Window, *m_renderer, m_canvases));
        listen(input);
    }

    Ui::~Ui() {
        m_input.remove_key_listener(m_key_listener);
        m_input.remove_text_listener(m_text_listener);
        m_input.remove_mouse_button_listener(m_mouse_button_listener);
        m_input.remove_mouse_move_listener(m_mouse_move_listener);
        m_input.remove_scroll_listener(m_scroll_listener);

        m_target_renderer.remove_pass("UiViewportPass");
        m_target_renderer.remove_pass("UiWindowPass");
        m_screens.reset();
        m_canvases.clear();
        Rml::Shutdown();
        Rml::SetSystemInterface(nullptr);
        Rml::SetFileInterface(nullptr);
        Rml::SetRenderInterface(nullptr);
    }

    Canvas& Ui::create_canvas(const std::string& name) {
        return *m_canvases.emplace_back(std::make_unique<Canvas>(name, m_renderer->device()));
    }

    void Ui::destroy_canvas(const Canvas& canvas) {
        if (m_pressed_on == &canvas)
            m_pressed_on = nullptr;
        std::erase_if(m_canvases, [&canvas](const auto& owned) { return owned.get() == &canvas; });
    }

    void Ui::show_screens_of(const ecs::World* world) const {
        if (world)
            m_screens->sync(*world);
        else
            m_screens->clear();
    }

    void Ui::mount(const std::string& prefix, std::filesystem::path folder) const {
        m_files->mount(prefix, std::move(folder));
    }

    void Ui::fit_to_targets() const {
        for (const auto& canvas : m_canvases) {
            const auto* viewport = canvas->viewport();
            const auto window = m_window.size();
            const u32 width = viewport ? viewport->width() : static_cast<u32>(window.x);
            const u32 height = viewport ? viewport->height() : static_cast<u32>(window.y);
            const f32 scale =
                canvas.get() == m_game ? static_cast<f32>(height) / REFERENCE_HEIGHT : m_window.pixel_density();
            canvas->resize(width, height, scale);
        }
    }

    void Ui::update() const {
        fit_to_targets();
        for (const auto& canvas : m_canvases)
            canvas->context().Update();
    }

    bool Ui::is_using_mouse() const {
        return std::ranges::any_of(m_canvases, [](const auto& canvas) {
            return canvas->accepts_input() && canvas->context().IsMouseInteracting();
        });
    }

    bool Ui::is_using_keyboard() const {
        return std::ranges::any_of(m_canvases, [](const auto& canvas) {
            const auto* focused = canvas->accepts_input() ? canvas->context().GetFocusElement() : nullptr;
            return focused && (focused->GetTagName() == "input" || focused->GetTagName() == "textarea");
        });
    }

    void Ui::listen(platform::Input& input) {
        m_key_listener = input.add_key_listener([this](const auto& event) { return on_key(event); }, INPUT_PRIORITY);
        m_text_listener = input.add_text_listener([this](const auto& event) { return on_text(event); }, INPUT_PRIORITY);
        m_mouse_button_listener = input.add_mouse_button_listener(
            [this](const auto& event) { return on_mouse_button(event); }, INPUT_PRIORITY);
        m_mouse_move_listener = input.add_mouse_move_listener([this](const auto& event) { on_mouse_move(event); });
        m_scroll_listener =
            input.add_scroll_listener([this](const auto& event) { return on_scroll(event); }, INPUT_PRIORITY);
    }

    int Ui::modifiers() const {
        using platform::KeyCode;
        const auto held = [this](const KeyCode left, const KeyCode right) {
            return m_input.is_key_pressed(left) || m_input.is_key_pressed(right);
        };
        int state = 0;
        if (held(KeyCode::LeftShift, KeyCode::RightShift))
            state |= Rml::Input::KM_SHIFT;
        if (held(KeyCode::LeftControl, KeyCode::RightControl))
            state |= Rml::Input::KM_CTRL;
        if (held(KeyCode::LeftAlt, KeyCode::RightAlt))
            state |= Rml::Input::KM_ALT;
        return state;
    }

    bool Ui::on_key(const platform::KeyEvent& event) const {
        int state = modifiers();
        if (event.command_pressed)
            state |= Rml::Input::KM_CTRL;

        const auto key = rml_key(event.key);
        for (const auto& canvas : m_canvases | std::views::reverse) {
            if (!canvas->accepts_input() || canvas->is_empty())
                continue;
            auto& context = canvas->context();
            bool passed = event.action == platform::InputAction::Release ? context.ProcessKeyUp(key, state)
                                                                         : context.ProcessKeyDown(key, state);
            if (event.key == platform::KeyCode::Enter && event.action != platform::InputAction::Release)
                passed &= context.ProcessTextInput('\n');
            if (!passed)
                return true;
        }
        return is_using_keyboard() && !event.command_pressed;
    }

    bool Ui::on_text(const platform::TextEvent& event) const {
        for (const auto& canvas : m_canvases | std::views::reverse)
            if (canvas->accepts_input() && !canvas->context().ProcessTextInput(event.text))
                return true;
        return false;
    }

    bool Ui::on_mouse_button(const platform::MouseButtonEvent& event) {
        const int button = rml_button(event.button);
        if (event.action == platform::InputAction::Release) {
            auto* canvas = std::exchange(m_pressed_on, nullptr);
            return canvas && !canvas->context().ProcessMouseButtonUp(button, modifiers());
        }

        for (const auto& canvas : m_canvases | std::views::reverse) {
            if (!canvas->accepts_input() || canvas->is_empty())
                continue;
            if (!canvas->context().ProcessMouseButtonDown(button, modifiers())) {
                m_pressed_on = canvas.get();
                return true;
            }
            canvas->context().ProcessMouseButtonUp(button, modifiers());
        }
        return false;
    }

    void Ui::on_mouse_move(const platform::MouseMoveEvent& event) const {
        const auto mouse = event.position * m_window.pixel_density();
        for (const auto& canvas : m_canvases) {
            if (!canvas->accepts_input() || canvas->is_empty())
                continue;
            const auto local = mouse - canvas->position();
            canvas->context().ProcessMouseMove(static_cast<int>(local.x), static_cast<int>(local.y), modifiers());
        }
    }

    bool Ui::on_scroll(const platform::MouseScrollEvent& event) const {
        for (const auto& canvas : m_canvases | std::views::reverse) {
            if (canvas->accepts_input() && !canvas->is_empty() && canvas->context().IsMouseInteracting()) {
                canvas->context().ProcessMouseWheel({-event.offset.x, -event.offset.y}, modifiers());
                return true;
            }
        }
        return false;
    }
} // namespace star::ui
