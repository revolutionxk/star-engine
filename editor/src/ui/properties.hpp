#pragma once

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <RmlUi/Core/ElementInstancer.h>

#include "fields.hpp"
#include "star/core/reflection/type_registry.hpp"
#include "star/ui/model.hpp"

namespace star::editor {
    using MakeField = std::function<std::vector<std::unique_ptr<Field>>(Rml::Element& parent)>;

    struct Property {
        std::string label;
        std::string tip;
        std::string group;
        bool is_wide{false};
        bool is_vector{false};
        std::function<bool()> is_enabled;
        MakeField make;
    };

    class PropertyList {
      public:
        using Data = std::function<void*()>;

        PropertyList(Popups& popups, ColorPicker& colors) : m_popups(popups), m_colors(colors) {}

        Property& add(std::string label, MakeField make);
        void add_group(std::string name);
        void add_fields(const reflection::RuntimeTypeInfo& type, const Data& data, const Edit& edit);

        Property& add_number(std::string label, Binding<f32> binding, NumberStyle style, Edit edit);
        Property& add_color(std::string label, Binding<Vector4> binding, bool has_alpha, Edit edit);
        Property& add_asset(std::string label, std::string icon, std::function<std::string()> name,
                            AssetField::Accept accept);
        void add_direction(const Binding<Vector3>& binding, const Edit& edit);
        void add_button(std::string label, std::function<void()> action);

        [[nodiscard]] std::vector<Property>& all() noexcept {
            return m_properties;
        }

      private:
        void add_field(const reflection::RuntimeField& field, const Data& data, const Edit& edit);

        Popups& m_popups;
        ColorPicker& m_colors;
        std::vector<Property> m_properties;
        std::string m_next_group;
    };

    class PropertyInstancer final : public Rml::ElementInstancer {
      public:
        [[nodiscard]] int keep(MakeField make);
        void forget(int key);
        [[nodiscard]] const MakeField* find(int key) const;

        Rml::ElementPtr InstanceElement(Rml::Element* parent, const Rml::String& tag,
                                        const Rml::XMLAttributes& attributes) override;
        void ReleaseElement(Rml::Element* element) override;

      private:
        std::unordered_map<int, MakeField> m_makers;
        int m_next{1};
    };

    class PropertySheet {
      public:
        struct Section {
            std::string title;
            std::string icon;
            std::string color;
            std::function<void(const Vector2&)> open_menu;
            PropertyList properties;
        };

        PropertySheet(PropertyInstancer& instancer, Popups& popups, ColorPicker& colors)
            : m_instancer(instancer), m_popups(popups), m_colors(colors) {}

        ~PropertySheet();

        PropertySheet(const PropertySheet&) = delete;
        PropertySheet& operator=(const PropertySheet&) = delete;

        void show_in(ui::Model& model);
        void clear();
        [[nodiscard]] int keep(MakeField make);
        PropertyList& add_section(std::string title, std::string icon, std::string color,
                                  std::function<void(const Vector2&)> open_menu = {});
        void publish();
        void refresh();

      private:
        struct Row {
            int key{0};
            std::string label;
            std::string tip;
            std::string group;
            bool is_wide{false};
            bool is_vector{false};
            bool is_enabled{true};

            bool operator==(const Row&) const = default;

            static void describe(auto&& member) {
                member("key", &Row::key);
                member("label", &Row::label);
                member("tip", &Row::tip);
                member("group", &Row::group);
                member("is_wide", &Row::is_wide);
                member("is_vector", &Row::is_vector);
                member("is_enabled", &Row::is_enabled);
            }
        };

        struct ShownSection {
            std::string title;
            std::string icon;
            std::string color;
            bool is_folded{false};
            bool has_menu{false};
            std::vector<Row> rows;

            bool operator==(const ShownSection&) const = default;

            static void describe(auto&& member) {
                member("title", &ShownSection::title);
                member("icon", &ShownSection::icon);
                member("color", &ShownSection::color);
                member("is_folded", &ShownSection::is_folded);
                member("has_menu", &ShownSection::has_menu);
                member("rows", &ShownSection::rows);
            }
        };

        void fold(const std::string& title);
        void forget_keys();

        PropertyInstancer& m_instancer;
        Popups& m_popups;
        ColorPicker& m_colors;
        std::vector<Section> m_sections;
        std::vector<int> m_keys;
        std::vector<std::string> m_folded;
        ui::Value<std::vector<ShownSection>> m_shown;
    };
} // namespace star::editor
