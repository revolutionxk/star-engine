#pragma once

#include <concepts>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <RmlUi/Core/ElementInstancer.h>

#include "fields.hpp"
#include "star/core/reflection/type_registry.hpp"
#include "star/resources/source/asset_id.hpp"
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
        std::function<bool()> is_changed;
        std::function<void()> reset;
        MakeField make;
    };

    struct Toggle {
        Binding<bool> binding;
        Edit edit;
    };

    struct PropertyOwner {
        std::function<const void*(std::size_t subject)> defaults;
        std::function<std::string(std::size_t subject, u64 entity)> path_to;
        std::function<resources::AssetId(const resources::AssetId& id)> resolve;
        std::function<std::vector<std::string>(std::string_view field)> names_for;
    };

    struct PropertyData {
        using One = std::function<void*()>;

        template<std::invocable F>
        PropertyData(F only) : subjects{std::move(only)} {}

        explicit PropertyData(std::vector<One> all) : subjects(std::move(all)) {}

        std::vector<One> subjects;
    };

    class PropertyList {
      public:
        using Data = PropertyData;

        PropertyList(Popups& popups, ColorPicker& colors) : m_popups(popups), m_colors(colors) {}

        Property& add(std::string label, MakeField make);
        void add_group(std::string name);
        void add_fields(const reflection::RuntimeTypeInfo& type, const Data& data, const Edit& edit,
                        std::string_view skipped = {}, const PropertyOwner& owner = {});

        Property& add_number(std::string label, Binding<f32> binding, NumberStyle style, Edit edit);
        Property& add_vector(std::string label, const Binding<Vector4>& binding, std::size_t numbers, NumberStyle style,
                             const Edit& edit);
        Property& add_color(std::string label, Binding<Vector4> binding, bool has_alpha, Edit edit);
        Property& add_asset(std::string label, std::string icon, std::function<std::string()> name,
                            AssetField::Accept accept);
        Property& add_switch(std::string label, Binding<bool> binding);
        Property& add_choice(std::string label, std::vector<std::string> options, Binding<int> binding, Edit edit);
        void add_note(const std::string& text);
        void add_button(std::string label, std::function<void()> action);

        [[nodiscard]] std::vector<Property>& all() noexcept {
            return m_properties;
        }

      private:
        friend class PropertySheet;

        void add_field(const reflection::RuntimeTypeInfo& type, const reflection::RuntimeField& field, const Data& data,
                       const Edit& edit, const PropertyOwner& owner = {});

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
            std::optional<Toggle> toggle;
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
        Section& add_section(std::string title, std::string icon, std::string color,
                             std::function<void(const Vector2&)> open_menu = {});
        void add_type(Section& section, const reflection::RuntimeTypeInfo& type, const PropertyList::Data& data,
                      const Edit& edit, const PropertyOwner& owner = {});
        void add_groups(const reflection::RuntimeTypeInfo& type, const PropertyList::Data& data, const Edit& edit);
        void publish();
        void refresh();
        void search(std::string text);

      private:
        struct Row {
            int key{0};
            std::string label;
            std::string tip;
            std::string group;
            bool is_wide{false};
            bool is_vector{false};
            bool is_enabled{true};
            bool is_changed{false};
            bool is_shown{true};

            bool operator==(const Row&) const = default;

            static void describe(auto&& member) {
                member("key", &Row::key);
                member("label", &Row::label);
                member("tip", &Row::tip);
                member("group", &Row::group);
                member("is_wide", &Row::is_wide);
                member("is_vector", &Row::is_vector);
                member("is_enabled", &Row::is_enabled);
                member("is_changed", &Row::is_changed);
                member("is_shown", &Row::is_shown);
            }
        };

        struct ShownSection {
            std::string title;
            std::string icon;
            std::string color;
            bool is_folded{false};
            bool is_shown{true};
            bool has_menu{false};
            bool has_toggle{false};
            bool is_on{true};
            std::vector<Row> rows;

            bool operator==(const ShownSection&) const = default;

            static void describe(auto&& member) {
                member("title", &ShownSection::title);
                member("icon", &ShownSection::icon);
                member("color", &ShownSection::color);
                member("is_folded", &ShownSection::is_folded);
                member("is_shown", &ShownSection::is_shown);
                member("has_menu", &ShownSection::has_menu);
                member("has_toggle", &ShownSection::has_toggle);
                member("is_on", &ShownSection::is_on);
                member("rows", &ShownSection::rows);
            }
        };

        void fold(const std::string& title);
        void reset(int section, int row);
        void forget_keys();

        PropertyInstancer& m_instancer;
        Popups& m_popups;
        ColorPicker& m_colors;
        std::vector<Section> m_sections;
        std::vector<int> m_keys;
        std::vector<std::string> m_folded;
        ui::Value<std::vector<ShownSection>> m_shown;
        ui::Value<std::string> m_search;
    };
} // namespace star::editor
