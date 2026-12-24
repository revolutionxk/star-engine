#include "star/ui/ui.hpp"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>

#include "elements/elements.hpp"
#include "input_router.hpp"
#include "painting/frame_painter.hpp"
#include "star/core/assert.hpp"
#include "star/core/logger.hpp"
#include "star/core/platform.hpp"
#include "star/platform/window.hpp"
#include "star/rendering/renderer.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/ui/scene_screens.hpp"
#include "star/ui/side_window.hpp"
#include "ui_files.hpp"
#include "ui_pass.hpp"
#include "ui_renderer.hpp"
#include "ui_system.hpp"

namespace star::ui {
    constexpr f32 REFERENCE_HEIGHT = 1080.0f;
#ifdef STAR_PLATFORM_MOBILE
    constexpr f32 SMALLEST_UNIT = 0.625f;
#endif

    Ui::Ui(graphics::Device& device, resources::ResourceManager& resources, rendering::Renderer& renderer,
           platform::Input& input, platform::Window& window)
        : m_window(window), m_input(input), m_target_renderer(renderer), m_system(std::make_unique<UiSystem>(window)),
          m_files(std::make_unique<UiFiles>(resources)), m_renderer(std::make_unique<UiRenderer>(device)),
          m_painter(std::make_unique<FramePainter>(device, resources)) {
        STAR_ASSERT(!Rml::GetSystemInterface(), "There can be only one Ui");
        Rml::SetSystemInterface(m_system.get());
        Rml::SetFileInterface(m_files.get());
        Rml::SetRenderInterface(m_renderer.get());
        Rml::Initialise();
        register_elements();
        Rml::LoadFontFace("engine/fonts/B612-Regular.ttf", true);
        Rml::LoadFontFace("engine/fonts/B612-Bold.ttf");

        m_system->on_sound([this](const Rml::Context* context, const std::string& sound) {
            for (const auto& canvas : m_canvases)
                if (&canvas->context() == context)
                    canvas->hear(sound);
        });
        m_game = &create_canvas("game");
        m_screens = std::make_unique<SceneScreens>(*m_game);

        renderer.add_pass(std::make_unique<UiPass>(UiPass::Stage::Viewports, *m_painter, m_canvases));
        renderer.add_pass(std::make_unique<UiPass>(UiPass::Stage::Window, *m_painter, m_canvases));
        m_router = std::make_unique<InputRouter>(input, window, *m_system, m_canvases);
    }

    Ui::~Ui() {
        m_router.reset();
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
        return create_canvas(name, m_window);
    }

    Canvas& Ui::create_canvas(const std::string& name, platform::Window& window) {
        return *m_canvases.emplace_back(std::make_unique<Canvas>(name, window));
    }

    void Ui::destroy_canvas(const Canvas& canvas) {
        m_router->forget(canvas);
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

    static f32 game_scale(const f32 height, [[maybe_unused]] const f32 density) {
#ifdef STAR_PLATFORM_MOBILE
        return std::max(height / REFERENCE_HEIGHT, density * SMALLEST_UNIT);
#else
        return height / REFERENCE_HEIGHT;
#endif
    }

    static platform::Insets in_pixels(const platform::Insets& insets, const f32 density) {
        return {insets.left * density, insets.top * density, insets.right * density, insets.bottom * density};
    }

    void Ui::fit_to_targets() const {
        for (const auto& canvas : m_canvases) {
            const auto* viewport = canvas->viewport();
            const auto window = canvas->window().size();
            const u32 width = viewport ? viewport->width() : static_cast<u32>(window.x);
            const u32 height = viewport ? viewport->height() : static_cast<u32>(window.y);
            const f32 density = canvas->window().pixel_density();
            const f32 scale =
                canvas.get() == m_game ? game_scale(static_cast<f32>(height), density) : density * canvas->zoom();
            canvas->resize(width, height, scale);
            canvas->keep_clear(viewport ? platform::Insets{} : in_pixels(canvas->window().safe_insets(), density));
        }
    }

    void Ui::lend(const std::string& source, const Handle<graphics::Texture> texture, const Vector2& size) const {
        m_renderer->lend(source, texture, size);
    }

    void Ui::update() const {
        fit_to_targets();
        for (const auto& canvas : m_canvases)
            canvas->context().Update();
        record();
    }

    void Ui::record() const {
        std::vector<WindowUse> windows;
        for (const auto& canvas : m_canvases) {
            canvas->record(*m_renderer);
            if (!canvas->viewport())
                windows.push_back({canvas->framebuffer(), canvas->frame().area, canvas->frame().reads_screen});
            for (const auto* side : canvas->sides())
                windows.push_back({side->framebuffer(), side->frame().area, side->frame().reads_screen});
        }
        m_painter->prepare(windows);
    }

    bool Ui::is_using_mouse() const {
        return m_router->is_using_mouse();
    }

    bool Ui::is_using_keyboard() const {
        return m_router->is_using_keyboard();
    }
} // namespace star::ui
