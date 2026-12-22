#include <cmath>
#include <memory>
#include <string>

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/DataModelHandle.h>

#include "star/application/app_window.hpp"
#include "star/application/application.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/platform/input/input.hpp"
#include "star/platform/system.hpp"
#include "star/rendering/components/atmosphere.hpp"
#include "star/rendering/components/light.hpp"
#include "star/rendering/renderer.hpp"
#include "star/rendering/viewport.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/scene_manager.hpp"
#include "star/ui/components/ui_screen.hpp"
#include "star/ui/ui.hpp"

using namespace star;

struct Hud {
    f32 hull{0.82f};
    f32 fuel{0.46f};
    f32 distance{1840.0f};
    f32 music{70.0f};
    std::string quality{"high"};
    std::string pilot;
    bool subtitles{true};
    bool paused{true};
};

class UiWindow final : public application::AppWindow {
  public:
    UiWindow() : AppWindow("Star Engine - UI Sample") {}

  protected:
    [[nodiscard]] bool uses_imgui() const override {
        return false;
    }

    bool on_initialize() override {
        m_viewport = std::make_unique<rendering::Viewport>(device());
        m_view = renderer().add_view({.viewport = m_viewport.get()});

        ui().mount("screens", platform::base_path() / "screens");
        bind_hud();
        build_scene(scenes().create_scene("UiSample"));

        application::Application::instance().input().add_key_listener([this](const platform::KeyEvent& event) {
            if (event.key != platform::KeyCode::Escape || event.action != platform::InputAction::Press)
                return false;
            m_hud.paused = !m_hud.paused;
            m_model.DirtyVariable("paused");
            return true;
        });
        return true;
    }

    void on_shutdown() override {
        renderer().remove_view(m_view);
        m_viewport.reset();
    }

    void on_update(const f32 delta_time) override {
        m_viewport->resize(static_cast<u32>(size().x), static_cast<u32>(size().y));
        if (m_hud.paused)
            return;

        m_hud.distance = std::max(m_hud.distance - delta_time * 40.0f, 0.0f);
        m_hud.fuel = std::max(m_hud.fuel - delta_time * 0.01f, 0.0f);
        m_model.DirtyVariable("distance");
        m_model.DirtyVariable("fuel");
    }

  private:
    void bind_hud() {
        auto model = ui().game().context().CreateDataModel("hud");
        model.Bind("hull", &m_hud.hull);
        model.Bind("fuel", &m_hud.fuel);
        model.Bind("distance", &m_hud.distance);
        model.Bind("music", &m_hud.music);
        model.Bind("quality", &m_hud.quality);
        model.Bind("pilot", &m_hud.pilot);
        model.Bind("subtitles", &m_hud.subtitles);
        model.Bind("paused", &m_hud.paused);
        model.BindEventCallback("resume", [this](Rml::DataModelHandle handle, Rml::Event&, const Rml::VariantList&) {
            m_hud.paused = false;
            handle.DirtyVariable("paused");
        });
        model.BindEventCallback("quit", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
            application::Application::instance().quit();
        });
        m_model = model.GetModelHandle();
    }

    void build_scene(scene::Scene& scene) const {
        scene.create_entity("Camera")
            .set<components::Transform>({.position = {0.0f, 40.0f, 0.0f}})
            .set<components::Camera>({})
            .add<components::PrimaryCamera>();
        scene.create_entity("Sky").set<components::Atmosphere>({});
        scene.create_entity("Sun")
            .set<components::Transform>({.rotation = Quaternion::looking_along({0.35f, -0.12f, 1.0f})})
            .set<components::Light>({});
        scene.create_entity("Hud").set<components::UiScreen>({.document = "screens/hud.rml"});
    }

    std::unique_ptr<rendering::Viewport> m_viewport;
    rendering::ViewId m_view{rendering::INVALID_VIEW};
    Hud m_hud;
    Rml::DataModelHandle m_model;
};

class UiApp final : public application::Application {
  public:
    explicit UiApp(const application::CommandLineArgs& args) : Application(args) {}

  protected:
    bool on_initialize() override {
        return create_window<UiWindow>() != nullptr;
    }
};

STAR_RUN_APPLICATION(UiApp);
