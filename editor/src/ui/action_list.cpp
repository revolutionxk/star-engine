#include "action_list.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace star::editor {
    class ActionField final : public Field {
      public:
        ActionField(Rml::Element& parent, const ActionEdit& edit, const std::size_t index)
            : m_edit(edit), m_index(index), m_root(ui::append(parent, "div", "layer")),
              m_name(ui::append(m_root, "div", "line"), name(), {.begin = [] {}, .commit = m_edit.save}),
              m_chips(ui::append(m_root, "div", "chips")) {
            auto& remove = ui::append(*m_root.GetFirstChild(), "div", "tool");
            ui::append(remove, "svg").SetAttribute("src", "/icons/trash-2.svg");
            remove.SetAttribute("tip", "Remove this action");
            ui::on(remove, "click", [this](Rml::Event&) {
                auto& actions = m_edit.actions();
                actions.erase(actions.begin() + static_cast<std::ptrdiff_t>(m_index));
                m_edit.save();
                m_edit.show_again();
            });
            refresh();
        }

        void refresh() override {
            if (m_index >= m_edit.actions().size())
                return;
            m_name.refresh();
            if (m_is_listening)
                listen();
            if (const auto& bindings = action().bindings; !m_adder || bindings != m_shown)
                show(bindings);
        }

      private:
        [[nodiscard]] platform::GameAction& action() const {
            return m_edit.actions()[m_index];
        }

        [[nodiscard]] Binding<std::string> name() const {
            return {.get = [this] { return m_index < m_edit.actions().size() ? action().name : std::string{}; },
                    .set =
                        [this](const std::string& text) {
                            if (!text.empty() && !platform::find_action(m_edit.actions(), text))
                                action().name = text;
                        }};
        }

        void show(const std::vector<platform::InputBinding>& bindings) {
            m_shown = bindings;
            ui::clear(m_chips);
            for (const auto& binding : bindings) {
                auto& chip = ui::append(m_chips, "div", "chip on key");
                ui::append(chip, "span", {}, name_of(binding, m_edit.input.gamepad_style()));
                ui::append(chip, "svg").SetAttribute("src", "/icons/x.svg");
                chip.SetAttribute("tip", binding.device == platform::InputBinding::Device::Gamepad
                                             ? "On the gamepad. Click to remove"
                                             : "Click to remove");
                ui::on(chip, "click", [this, binding](Rml::Event&) {
                    std::erase(action().bindings, binding);
                    m_edit.save();
                });
            }
            m_adder = &ui::append(m_chips, "div", "chip", "Add");
            ui::on(*m_adder, "click", [this](Rml::Event&) {
                if (std::exchange(m_is_listening, true))
                    return;
                m_adder->SetClass("listening", true);
                ui::set_text(*m_adder, "Press a key, a gamepad button, or click here");
            });
        }

        void listen() {
            const auto pressed = platform::find_just_pressed(m_edit.input);
            if (!pressed)
                return;
            m_is_listening = false;
            m_adder->SetClass("listening", false);
            ui::set_text(*m_adder, "Add");
            const bool is_elsewhere =
                pressed->device == platform::InputBinding::Device::Mouse && !m_adder->IsPseudoClassSet("hover");
            if (is_elsewhere || std::ranges::contains(action().bindings, *pressed))
                return;
            action().bindings.push_back(*pressed);
            m_edit.save();
        }

        ActionEdit m_edit;
        std::size_t m_index;
        Rml::Element& m_root;
        TextField m_name;
        Rml::Element& m_chips;
        Rml::Element* m_adder{nullptr};
        std::vector<platform::InputBinding> m_shown;
        bool m_is_listening{false};
    };

    static std::string free_name(const platform::GameActions& actions) {
        std::string name = "New action";
        for (int number = 2; platform::find_action(actions, name); ++number)
            name = "New action " + std::to_string(number);
        return name;
    }

    void add_input_actions(PropertyList& list, const ActionEdit& edit) {
        for (std::size_t index = 0; index < edit.actions().size(); ++index)
            list.add({},
                     [edit, index](Rml::Element& parent) {
                         std::vector<std::unique_ptr<Field>> fields;
                         fields.push_back(std::make_unique<ActionField>(parent, edit, index));
                         return fields;
                     })
                .is_wide = true;
        list.add_button("Add an action", [edit] {
            edit.actions().push_back({.name = free_name(edit.actions()), .bindings = {}});
            edit.save();
            edit.show_again();
        });
    }
} // namespace star::editor
