#include "fields.hpp"

#include <utility>

#include <RmlUi/Core/Input.h>
#include <spdlog/fmt/fmt.h>

#include "../core/asset_label.hpp"
#include "color_picker.hpp"
#include "popups.hpp"

namespace star::editor {
    static Vector2 below(Rml::Element& element) {
        const auto origin = ui::origin_of(element);
        return {origin.x, origin.y + ui::size_of(element).y + 3.0f * ui::scale_of(element)};
    }

    NumberField::NumberField(Rml::Element& parent, Binding<f32> binding, const NumberStyle& style, Edit edit)
        : m_binding(std::move(binding)), m_edit(std::move(edit)), m_root(ui::append(parent, "number")) {
        m_root.SetAttribute("step", style.step);
        m_root.SetAttribute("decimals", style.decimals);
        if (style.max > style.min) {
            m_root.SetAttribute("min", style.min);
            m_root.SetAttribute("max", style.max);
        }
        if (!style.unit.empty())
            m_root.SetAttribute("unit", style.unit);
        if (!style.axis.empty())
            m_root.SetAttribute("axis", style.axis);
        ui::on(m_root, "begin", [this](Rml::Event&) { m_edit.begin(); });
        ui::on(m_root, "commit", [this](Rml::Event&) { m_edit.commit(); });
        ui::on(m_root, "change", [this](Rml::Event& event) {
            if (event.GetTargetElement() == &m_root)
                m_binding.set(event.GetParameter("value", 0.0f));
        });
        refresh();
    }

    void NumberField::refresh() {
        const f32 value = m_binding.get();
        if (const bool is_mixed = m_binding.differs(); std::exchange(m_is_mixed, is_mixed) != is_mixed) {
            if (is_mixed)
                m_root.SetAttribute("mixed", "");
            else
                m_root.RemoveAttribute("mixed");
        }
        if (m_shown == value)
            return;
        m_shown = value;
        m_root.SetAttribute("value", value);
    }

    SwitchField::SwitchField(Rml::Element& parent, Binding<bool> binding, Edit edit)
        : m_binding(std::move(binding)), m_edit(std::move(edit)), m_root(ui::append(parent, "switch")) {
        ui::on(m_root, "change", [this](Rml::Event& event) {
            m_edit.begin();
            m_binding.set(event.GetParameter("value", false));
            m_edit.commit();
        });
        refresh();
    }

    void SwitchField::refresh() {
        const bool value = m_binding.get();
        m_root.SetClass("mixed", m_binding.differs());
        if (m_root.HasAttribute("checked") == value)
            return;
        if (value)
            m_root.SetAttribute("checked", "");
        else
            m_root.RemoveAttribute("checked");
    }

    TextField::TextField(Rml::Element& parent, Binding<std::string> binding, Edit edit)
        : m_binding(std::move(binding)), m_edit(std::move(edit)), m_input(ui::append(parent, "input", "text plain")) {
        m_input.SetAttribute("type", "text");
        ui::on(m_input, "focus", [this](Rml::Event&) { m_is_focused = true; });
        ui::on(m_input, "blur", [this](Rml::Event&) {
            m_is_focused = false;
            apply();
        });
        ui::on(m_input, "keydown", [this](Rml::Event& event) {
            const int key = event.GetParameter("key_identifier", 0);
            if (key == Rml::Input::KI_ESCAPE)
                m_input.SetAttribute("value", m_shown.value_or(""));
            if (key == Rml::Input::KI_ESCAPE || key == Rml::Input::KI_RETURN)
                m_input.Blur();
        });
        refresh();
    }

    void TextField::apply() {
        const auto text = m_input.GetAttribute<Rml::String>("value", {});
        if (text == m_shown)
            return;
        m_edit.begin();
        m_binding.set(text);
        m_edit.commit();
        m_shown.reset();
    }

    void TextField::refresh() {
        if (m_is_focused)
            return;
        const bool is_mixed = m_binding.differs();
        auto value = is_mixed ? std::string{} : m_binding.get();
        if (std::exchange(m_is_mixed, is_mixed) == is_mixed && m_shown == value)
            return;
        m_input.SetAttribute("placeholder", is_mixed ? MIXED : "");
        m_input.SetAttribute("value", value);
        m_shown = std::move(value);
    }

    ChoiceField::ChoiceField(Rml::Element& parent, Popups& popups, std::vector<std::string> options,
                             Binding<int> binding, Edit edit)
        : m_binding(std::move(binding)), m_edit(std::move(edit)), m_options(std::move(options)),
          m_root(ui::append(parent, "choice")), m_label(ui::append(m_root, "div")) {
        ui::append(m_root, "svg").SetAttribute("src", "/icons/chevron-down.svg");
        ui::on(m_root, "click", [this, &popups](Rml::Event&) { open(popups); });
        refresh();
    }

    void ChoiceField::open(Popups& popups) {
        std::vector<MenuItem> items;
        const int shown = m_binding.differs() ? -1 : m_binding.get();
        for (int i = 0; i < static_cast<int>(m_options.size()); ++i)
            if (!m_options[static_cast<std::size_t>(i)].empty())
                items.push_back({.label = m_options[static_cast<std::size_t>(i)],
                                 .action =
                                     [this, i, shown] {
                                         if (i == shown)
                                             return;
                                         m_edit.begin();
                                         m_binding.set(i);
                                         m_edit.commit();
                                     },
                                 .checked = i == shown});
        m_root.SetClass("open", true);
        popups.open_menu(below(m_root), items, [&root = m_root] { root.SetClass("open", false); });
    }

    void ChoiceField::refresh() {
        const int value = m_binding.get();
        const bool is_mixed = m_binding.differs();
        if (std::exchange(m_is_mixed, is_mixed) == is_mixed && m_shown == value)
            return;
        m_shown = value;
        const bool is_known = value >= 0 && value < static_cast<int>(m_options.size()) &&
                              !m_options[static_cast<std::size_t>(value)].empty();
        ui::set_text(m_label, is_mixed ? MIXED : is_known ? m_options[static_cast<std::size_t>(value)] : "Unknown");
    }

    ColorField::ColorField(Rml::Element& parent, ColorPicker& picker, Binding<Vector4> binding, const bool has_alpha,
                           Edit edit)
        : m_binding(std::move(binding)), m_root(ui::append(parent, "swatch")),
          m_paint(ui::append(m_root, "div", "paint")), m_code(ui::append(m_root, "div", "code")) {
        ui::on(m_root, "click", [this, &picker, has_alpha, edit = std::move(edit)](Rml::Event&) {
            edit.begin();
            picker.open(below(m_root), m_binding, has_alpha, edit.commit);
        });
        refresh();
    }

    void ColorField::refresh() {
        const auto value = m_binding.get();
        const bool is_mixed = m_binding.differs();
        if (std::exchange(m_is_mixed, is_mixed) == is_mixed && m_shown == value)
            return;
        m_shown = value;
        m_paint.SetProperty("background-color", ui::css_color({value.x, value.y, value.z, 1.0f}));
        ui::set_text(m_code, is_mixed ? MIXED : ui::css_color(value).substr(0, 7));
    }

    AssetField::AssetField(Rml::Element& parent, SlotHelper* helper, const std::string& icon,
                           std::function<std::string()> name, Slot slot)
        : m_helper(helper), m_name(std::move(name)), m_slot(std::move(slot)), m_root(ui::append(parent, "asset-slot")),
          m_label((ui::append(m_root, "svg").SetAttribute("src", "/icons/" + icon + ".svg"),
                   ui::append(m_root, "div", "grow"))) {
        if (m_slot.accept)
            listen();
        if (m_slot.accept && m_helper)
            add_helper();
        refresh();
    }

    AssetField::~AssetField() {
        if (m_helper)
            m_helper->leave(this);
    }

    void AssetField::listen() {
        const auto dropped = [this](const Rml::Event& event) {
            return ui::dragged(event, m_slot.kind == Slot::Kind::Entity ? "entity" : "asset");
        };
        ui::on(m_root, "dragover",
               [this, dropped](Rml::Event& event) { m_root.SetClass("drop", m_slot.takes(dropped(event))); });
        ui::on(m_root, "dragout", [this](Rml::Event&) { m_root.SetClass("drop", false); });
        ui::on(m_root, "dragdrop", [this, dropped](Rml::Event& event) {
            m_root.SetClass("drop", false);
            if (const auto name = dropped(event); m_slot.takes(name))
                m_slot.accept(name);
        });
    }

    void AssetField::add_helper() {
        m_root.SetClass("open-to-choose", true);
        if (m_slot.kind == Slot::Kind::Entity) {
            auto& aim = ui::append(m_root, "div", "aim");
            aim.SetAttribute("tip", "Click it in the scene or in the hierarchy");
            ui::append(aim, "svg").SetAttribute("src", "/icons/crosshair.svg");
            ui::on(aim, "click", [this](Rml::Event& event) {
                event.StopPropagation();
                m_helper->aim(this, m_slot);
            });
        }
        ui::append(m_root, "svg", "more").SetAttribute("src", "/icons/chevron-down.svg");
        ui::on(m_root, "click", [this](Rml::Event&) { m_helper->open(this, below(m_root), m_slot, m_name()); });
        ui::on(m_root, "mousedown", [this](Rml::Event& event) {
            if (event.GetParameter("button", 0) == ui::RIGHT_BUTTON)
                m_helper->open_menu(this, ui::mouse_of(event), m_slot, m_name());
        });
    }

    void AssetField::refresh() {
        const bool is_aiming = m_helper && m_helper->is_aiming_for(this);
        auto name = m_name();
        if (m_shown == name && m_is_aiming == is_aiming)
            return;
        m_is_aiming = is_aiming;
        m_root.SetClass("aiming", is_aiming);
        ui::set_text(m_label, is_aiming ? "Click it" : name.empty() ? "None" : asset_label(name));
        m_root.SetAttribute("tip", name);
        m_shown = std::move(name);
    }

    ButtonField::ButtonField(Rml::Element& parent, const std::string& label, std::function<void()> action) {
        ui::on(ui::append(parent, "button", {}, label), "click",
               [action = std::move(action)](Rml::Event&) { action(); });
    }
} // namespace star::editor
