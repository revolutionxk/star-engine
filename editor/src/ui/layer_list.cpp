#include "layer_list.hpp"

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace star::editor {
    class LayerField final : public Field {
      public:
        LayerField(Rml::Element& parent, const LayerEdit& edit, const std::size_t layer)
            : m_edit(edit), m_layer(layer), m_root(ui::append(parent, "div", "layer")),
              m_name(ui::append(m_root, "div", "line"), name(), {.begin = [] {}, .commit = m_edit.save}) {
            if (layer != physics::DEFAULT_LAYER) {
                auto& remove = ui::append(*m_root.GetFirstChild(), "div", "tool");
                ui::append(remove, "svg").SetAttribute("src", "/icons/trash-2.svg");
                remove.SetAttribute("tip", "Remove this layer. What used it touches everything again");
                ui::on(remove, "click", [this](Rml::Event&) {
                    m_edit.layers().remove(m_layer);
                    m_edit.save();
                    m_edit.show_again();
                });
            }
            auto& chips = ui::append(m_root, "div", "chips");
            ui::append(chips, "div", "caption", "Touches");
            const auto& names = m_edit.layers().names();
            for (std::size_t other = 0; other < names.size(); ++other)
                if (m_edit.layers().is_used(other))
                    add_chip(chips, other, names[other]);
            refresh();
        }

        void refresh() override {
            m_name.refresh();
            for (const auto& [chip, other] : m_chips)
                chip->SetClass("on", m_edit.layers().are_colliding(m_layer, other));
        }

      private:
        [[nodiscard]] Binding<std::string> name() const {
            return {.get =
                        [this] {
                            const auto& layers = m_edit.layers();
                            return layers.is_used(m_layer) ? layers.names()[m_layer] : std::string{};
                        },
                    .set =
                        [this](const std::string& text) {
                            m_edit.layers().rename(m_layer, text);
                            m_edit.show_again();
                        }};
        }

        void add_chip(Rml::Element& chips, const std::size_t other, const std::string& name) {
            auto& chip = ui::append(chips, "div", "chip", name);
            ui::on(chip, "click", [this, other](Rml::Event&) {
                auto& layers = m_edit.layers();
                layers.set_colliding(m_layer, other, !layers.are_colliding(m_layer, other));
                m_edit.save();
            });
            m_chips.emplace_back(&chip, other);
        }

        LayerEdit m_edit;
        std::size_t m_layer;
        Rml::Element& m_root;
        TextField m_name;
        std::vector<std::pair<Rml::Element*, std::size_t>> m_chips;
    };

    static std::string free_name(const physics::CollisionLayers& layers) {
        std::string name = "New layer";
        for (int number = 2; layers.find(name) >= 0; ++number)
            name = "New layer " + std::to_string(number);
        return name;
    }

    void add_collision_layers(PropertyList& list, const LayerEdit& edit) {
        const auto& layers = edit.layers();
        for (std::size_t layer = 0; layer < layers.names().size(); ++layer) {
            if (!layers.is_used(layer))
                continue;
            list.add({},
                     [edit, layer](Rml::Element& parent) {
                         std::vector<std::unique_ptr<Field>> fields;
                         fields.push_back(std::make_unique<LayerField>(parent, edit, layer));
                         return fields;
                     })
                .is_wide = true;
        }
        list.add_button("Add a layer", [edit] {
            if (edit.layers().add(free_name(edit.layers()))) {
                edit.save();
                edit.show_again();
            }
        });
    }
} // namespace star::editor
