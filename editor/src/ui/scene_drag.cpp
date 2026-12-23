#include "scene_drag.hpp"

#include <algorithm>
#include <functional>
#include <utility>

#include "../core/gltf_import.hpp"
#include "../core/visuals.hpp"
#include "../editor_window.hpp"
#include "../panels/scene_panel.hpp"
#include "dock.hpp"
#include "popups.hpp"
#include "star/core/text.hpp"
#include "star/project/project.hpp"
#include "star/resources/import/gltf_importer.hpp"
#include "star/resources/sound/sound.hpp"
#include "star/scene/raycast.hpp"
#include "star/scene/scene.hpp"
#include "star/ui/canvas.hpp"

namespace star::editor {
    constexpr Vector2 LABEL_OFFSET{14.0f, 16.0f};
    constexpr f32 LIFT_DISTANCE = 5.0f;

    class CarriedFile final : public Carried {
      public:
        CarriedFile(std::string hint, std::function<void()> use) : m_hint(std::move(hint)), m_use(std::move(use)) {}

        void hover(const Spot&) override {}

        std::optional<ecs::Entity> drop(CommandStack&) override {
            if (m_use)
                m_use();
            return ecs::Entity{};
        }

        [[nodiscard]] std::string hint() const override {
            return m_hint;
        }

      private:
        std::string m_hint;
        std::function<void()> m_use;
    };

    static bool is_over_itself(const Rml::Event& event) {
        auto* dragged = static_cast<Rml::Element*>(event.GetParameter<void*>("drag_element", nullptr));
        const auto mouse = ui::mouse_of(event);
        return dragged && dragged->IsPointWithinElement({mouse.x, mouse.y});
    }

    void SceneDrag::attach(Rml::Element& root, Rml::Element& label) {
        m_label = &label;
        ui::on(root, "dragstart", [this](Rml::Event& event) { grab(*event.GetTargetElement(), ui::mouse_of(event)); });
        ui::on(root, "drag", [this](Rml::Event& event) { m_mouse = ui::mouse_of(event); });
        for (const char* aimed : {"dragover", "dragdrop"})
            ui::on(
                root, aimed,
                [this](Rml::Event& event) {
                    const auto mouse = ui::mouse_of(event);
                    if (is_elsewhere(mouse) || is_over_itself(event) || (m_grabbed && !has_moved_to(mouse)))
                        event.StopPropagation();
                },
                ui::Phase::Capture);
        ui::on(root, "dragend", [this](Rml::Event& event) {
            m_mouse = ui::mouse_of(event);
            release();
        });
    }

    void SceneDrag::grab(Rml::Element& element, const Vector2& mouse) {
        Grabbed grabbed{.asset = element.GetAttribute<Rml::String>("asset", {}),
                        .entity = element.GetAttribute<Rml::String>("entity", {}),
                        .pressed = mouse};
        if (grabbed.asset.empty() && grabbed.entity.empty())
            return;
        m_grabbed = std::move(grabbed);
        m_mouse = mouse;
    }

    void SceneDrag::pick_up() {
        if (!m_grabbed->asset.empty()) {
            m_carried = carry_asset(m_grabbed->asset);
        } else if (const auto entity = m_editor.scene().world().entity(std::stoull(m_grabbed->entity));
                   entity.is_valid()) {
            const auto visual = visual_of(entity);
            fill_label(std::string{entity.name()}, visual.icon, visual.star_class);
        }
    }

    std::unique_ptr<Carried> SceneDrag::carry_asset(const std::string& asset) {
        const auto path = m_editor.projects().active()->resolve(asset);
        const auto extension = lowercase(path.extension().string());
        const bool is_folder = std::filesystem::is_directory(path);
        const auto visual = visual_of_file(asset, is_folder);
        const bool is_material = extension == project::layout::MATERIAL_EXTENSION;
        fill_label(path.stem().string(), visual.icon, visual.star_class,
                   is_material ? look_of_material(path) : std::string{});

        const auto open = [this, path] { m_editor.open_asset(path); };
        if (is_material) {
            if (const auto material = m_editor.load_material(asset); material.is_valid())
                return std::make_unique<CarriedMaterial>(material);
            return std::make_unique<CarriedFile>("This material can't be read", nullptr);
        }
        if (extension == ".glb" || extension == ".gltf")
            return carry_model(path);
        if (extension == project::layout::PREFAB_EXTENSION)
            return std::make_unique<CarriedEntity>(m_editor.scene().world(), m_editor.resources(),
                                                   [this, asset]() -> std::optional<ecs::Entity> {
                                                       return m_editor.spawn_prefab(asset, m_editor.scene().root());
                                                   });
        if (resources::is_sound(asset))
            return std::make_unique<CarriedEntity>(m_editor.scene().world(), m_editor.resources(),
                                                   [this, asset]() -> std::optional<ecs::Entity> {
                                                       return m_editor.spawn_sound(asset, m_editor.scene().root());
                                                   });
        if (extension == ".hdr")
            return std::make_unique<CarriedFile>("Use as the environment", open);
        if (extension == project::layout::SCENE_EXTENSION)
            return std::make_unique<CarriedFile>("Open this scene", open);
        return std::make_unique<CarriedFile>("This can't go in the scene", nullptr);
    }

    std::unique_ptr<Carried> SceneDrag::carry_model(const std::filesystem::path& path) {
        struct Loading {
            std::optional<resources::ImportedModel> model;
            bool is_over{false};
        };

        const auto loading = std::make_shared<Loading>();
        m_editor.load_model(path, [loading](const resources::ImportedModel* model) {
            loading->is_over = true;
            if (model)
                loading->model = *model;
        });
        return std::make_unique<CarriedEntity>(
            m_editor.scene().world(), m_editor.resources(), [this, loading]() -> std::optional<ecs::Entity> {
                if (!loading->is_over)
                    return std::nullopt;
                auto& scene = m_editor.scene();
                return loading->model ? instantiate_model(scene, *loading->model, scene.root()) : ecs::Entity{};
            });
    }

    void SceneDrag::update(const bool is_held) {
        if (m_landing)
            land(std::move(m_landing));
        if (!m_grabbed)
            return;
        if (!is_held)
            return cancel();
        hover();
        if (is_active())
            show_label();
    }

    void SceneDrag::hover() {
        if (!m_grabbed->is_lifted) {
            if (!has_moved_to(m_mouse))
                return;
            m_grabbed->is_lifted = true;
            pick_up();
        }

        const auto point = m_dock.follow(m_grabbed->pressed, m_mouse);
        const bool was_over = std::exchange(m_is_over, m_scene.contains(point) && !m_popups.is_open());
        if (!m_carried)
            return;
        if (!m_is_over) {
            if (was_over)
                m_carried->leave();
            return;
        }
        const auto ray = m_scene.ray_through(point);
        const auto hit =
            scene::raycast(m_editor.scene().world(), m_editor.resources(), ray, {.ignored = m_carried->entity()});
        m_carried->hover({.surface = hit.value_or(ground_under(ray)), .step = m_scene.move_step()});
    }

    bool SceneDrag::is_elsewhere(const Vector2& mouse) const {
        return m_grabbed && m_dock.follow(m_grabbed->pressed, mouse).distance_to(mouse) > 1.0f;
    }

    bool SceneDrag::has_moved_to(const Vector2& mouse) const {
        return m_grabbed->is_lifted || mouse.distance_to(m_grabbed->pressed) >= LIFT_DISTANCE * ui::scale_of(*m_label);
    }

    void SceneDrag::release() {
        if (!m_grabbed)
            return;
        hover();
        if (m_carried && m_is_over)
            land(std::move(m_carried));
        cancel();
    }

    void SceneDrag::land(std::unique_ptr<Carried> carried) {
        const auto dropped = carried->drop(m_editor.commands());
        if (!dropped)
            m_landing = std::move(carried);
        else if (dropped->is_valid())
            m_editor.selection().select(*dropped);
    }

    void SceneDrag::cancel() {
        m_carried.reset();
        m_grabbed.reset();
        m_is_over = false;
        m_label->SetClass("shown", false);
    }

    void SceneDrag::fill_label(const std::string& name, const std::string& icon, const std::string& color,
                               const std::string& look) {
        ui::clear(*m_label);
        if (look.empty())
            ui::append(*m_label, "svg", color).SetAttribute("src", "/icons/" + icon + ".svg");
        else
            ui::append(*m_label, "div", "ball").SetProperty("decorator", look);
        ui::append(*m_label, "div", "title", name);
        m_hint = &ui::append(*m_label, "div", "about");
        m_shown_hint.clear();
    }

    void SceneDrag::show_label() {
        const auto hint = m_carried && m_is_over ? m_carried->hint() : std::string{};
        if (hint != m_shown_hint)
            ui::set_text(*m_hint, m_shown_hint = hint);
        const bool shows_itself = m_carried && m_is_over && hint.empty();
        const auto offset = LABEL_OFFSET * ui::scale_of(*m_label);
        const auto point = m_dock.follow(m_grabbed->pressed, m_mouse);
        const auto screen = m_canvas.screen_at(point);
        const auto farthest = screen.origin + screen.size - ui::size_of(*m_label) - Vector2{offset.x, offset.x};
        const Vector2 place{std::min(point.x + offset.x, farthest.x), std::min(point.y + offset.y, farthest.y)};
        m_label->SetProperty(Rml::PropertyId::Left, Rml::Property{place.x, Rml::Unit::PX});
        m_label->SetProperty(Rml::PropertyId::Top, Rml::Property{place.y, Rml::Unit::PX});
        m_label->SetClass("shown", !shows_itself);
    }
} // namespace star::editor
