#include "star/application/app_window.hpp"

#include <utility>

#include "star/application/application.hpp"
#include "star/application/graphics_settings.hpp"
#include "star/graphics/device.hpp"
#include "star/graphics/device_context.hpp"
#include "star/imgui/imgui_default_pass.hpp"
#include "star/imgui/imgui_render_pass.hpp"
#include "star/rendering/renderer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/scene_manager.hpp"
#include "star/ui/ui.hpp"

namespace star::application {
    AppWindow::AppWindow(platform::WindowConfiguration config) : m_configuration(std::move(config)) {}

    AppWindow::AppWindow(std::string title) : m_configuration{.title = std::move(title)} {}

    AppWindow::~AppWindow() {
        STAR_ASSERT(!m_initialized, "The window '{}' was destroyed before its shutdown", title());
    }

    bool AppWindow::initialize() {
        if (!create_subsystems())
            return false;
        m_initialized = true;

        if (!on_initialize()) {
            STAR_LOG_ERROR(LogCategory::Application, "The window '{}' could not start", title());
            shutdown();
            return false;
        }

        if (uses_imgui())
            attach_imgui();
        STAR_LOG_INFO(LogCategory::Application, "The window '{}' is ready", title());
        return true;
    }

    void AppWindow::shutdown() {
        if (!m_initialized)
            return;
        m_window->hide();
        on_shutdown();
        destroy_subsystems();
        m_initialized = false;
    }

    bool AppWindow::create_subsystems() {
        const auto& app = Application::instance();

        m_window_id = app.windows().create_window(m_configuration);
        m_window = app.windows().window(m_window_id);
        if (!m_window)
            return false;

        m_device = graphics::Device::create({
            .api = app.config().graphics_api,
            .platform = m_window->platform_data(),
            .window_size = m_window->size(),
            .vsync = m_configuration.video_mode.vsync,
        });
        if (!m_device) {
            STAR_LOG_ERROR(LogCategory::Application, "There is no usable graphics device");
            destroy_subsystems();
            return false;
        }

        m_resources = std::make_unique<resources::ResourceManager>(*m_device);
        m_resources->work_with(app.jobs());
        m_scene_extractor.set_resource_manager(m_resources.get());
        m_renderer = std::make_unique<rendering::Renderer>(*m_device, *m_resources, app.jobs());
        m_scenes = std::make_unique<scene::SceneManager>();
        m_scenes->on_active_scene_changed([this](const scene::Scene*) { m_scene_extractor.reset(); });

        m_ui = std::make_unique<ui::Ui>(*m_device, *m_resources, *m_renderer, app.input(), *m_window);

        m_window->set_resize_callback([this](const u32 width, const u32 height) { resize(width, height); });
        if (uses_imgui())
            add_imgui_pass();
        return true;
    }

    void AppWindow::destroy_subsystems() {
        Application::instance().jobs().wait_idle();
        m_layers.clear();
        m_scene_extractor.reset();
        m_scenes.reset();
        m_ui.reset();
        m_renderer.reset();
        m_resources.reset();
        m_device.reset();

        m_window = nullptr;
        Application::instance().windows().destroy_window(std::exchange(m_window_id, INVALID_WINDOW_ID));
    }

    void AppWindow::add_imgui_pass() {
        auto pass = imgui::create_default_imgui_pass();
        pass->add_imgui_callback([this] {
            for (const auto& layer : m_layers)
                layer->on_imgui_render();
        });
        m_renderer->add_pass(std::move(pass));
    }

    void AppWindow::attach_imgui() {
        for (const auto& layer : m_layers)
            layer->on_imgui_init();
        if (auto* pass = m_renderer->pass<rendering::ImGuiRenderPass>())
            pass->set_window(m_window);
    }

    void AppWindow::update(const f32 delta_time) {
        m_scenes->update(delta_time);
        on_update(delta_time);
        m_times.measure(Stage::Interface, [&] {
            for (const auto& layer : m_layers)
                layer->update(delta_time);
        });
    }

    void AppWindow::fixed_update(const f32 fixed_dt) {
        on_fixed_update(fixed_dt);
    }

    void AppWindow::render(const f32 delta_time, const f32 alpha) {
        auto* scene = m_scenes->active_scene();
        if (scene) {
            on_frame(delta_time, alpha);
            m_times.measure(Stage::Gathering, [&] { m_scene_extractor.extract(*scene, m_render_scene); });
            m_render_scene.time_scale = time_scale();
        }

        m_times.measure(Stage::Interface, [&] {
            for (const auto& layer : m_layers)
                layer->pre_render(delta_time);
            m_ui->show_screens_of(scene ? &scene->world() : nullptr);
            m_ui->update();
        });
        m_times.measure(Stage::Drawing, [&] { m_renderer->render(scene ? &m_render_scene : nullptr, delta_time); });

        on_render();
        for (const auto& layer : m_layers)
            layer->render();
    }

    void AppWindow::use(const GraphicsSettings& settings) const {
        m_renderer->set_quality(settings.quality);
        m_device->context()->set_vsync(settings.vsync);
        Application::instance().game_loop().set_target_fps(settings.limits_frames ? settings.most_frames : 0);
    }

    void AppWindow::push_layer(std::unique_ptr<Layer> layer) {
        if (!layer->initialize()) {
            STAR_LOG_ERROR(LogCategory::Application, "The layer '{}' could not start", layer->name());
            return;
        }
        layer->on_attach();
        m_layers.push_layer(std::move(layer));
    }

    void AppWindow::push_overlay(std::unique_ptr<Layer> overlay) {
        if (!overlay->initialize()) {
            STAR_LOG_ERROR(LogCategory::Application, "The overlay '{}' could not start", overlay->name());
            return;
        }
        overlay->on_attach();
        m_layers.push_overlay(std::move(overlay));
    }

    void AppWindow::pop_layer(Layer* layer) {
        m_layers.pop_layer(layer);
    }

    void AppWindow::pop_overlay(Layer* overlay) {
        m_layers.pop_overlay(overlay);
    }

    void AppWindow::show() const {
        m_window->show();
    }

    void AppWindow::hide() const {
        m_window->hide();
    }

    void AppWindow::focus() const {
        m_window->focus();
    }

    void AppWindow::close() const {
        m_window->close();
    }

    bool AppWindow::is_open() const {
        return m_window && m_window->is_open();
    }

    bool AppWindow::is_focused() const {
        return m_window && m_window->is_focused();
    }

    Vector2 AppWindow::size() const {
        return m_window ? m_window->size() : Vector2::zero();
    }

    void AppWindow::resize(const u32 width, const u32 height) const {
        m_device->context()->resize(width, height);
        m_renderer->resize(width, height);
    }
} // namespace star::application
