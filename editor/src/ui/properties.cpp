#include "properties.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <utility>

#include "../core/light_aim.hpp"
#include "popups.hpp"

namespace star::editor {
    using reflection::RuntimeField;
    namespace attr = reflection::attr;

    template<typename T, typename... Args>
    static MakeField make(Args... args) {
        return [args...](Rml::Element& parent) {
            std::vector<std::unique_ptr<Field>> fields;
            fields.push_back(std::make_unique<T>(parent, args...));
            return fields;
        };
    }

    static int decimals_for(const f32 step) {
        return std::clamp(static_cast<int>(std::ceil(-std::log10(std::max(step, 0.0001f)))) + 1, 1, 4);
    }

    static NumberStyle style_of(const RuntimeField& field, const f32 default_step) {
        const auto range = field.find_attr<attr::Range>().value_or(attr::Range{});
        const f32 step = field.find_attr<attr::Speed>().value_or(attr::Speed{default_step}).value;
        return {.step = step, .min = range.min, .max = range.max, .decimals = decimals_for(step)};
    }

    static MakeField make_axes(std::vector<Binding<f32>> parts, NumberStyle style, const Edit& edit) {
        return [parts = std::move(parts), style = std::move(style), edit](Rml::Element& parent) {
            constexpr std::array NAMES{"x", "y", "z", "w"};
            std::vector<std::unique_ptr<Field>> fields;
            for (std::size_t i = 0; i < parts.size(); ++i) {
                auto named = style;
                named.axis = NAMES[i];
                fields.push_back(std::make_unique<NumberField>(parent, parts[i], named, edit));
            }
            return fields;
        };
    }

    template<typename T>
    static T& value_of(const RuntimeField& field, const PropertyList::Data& data) {
        return *field.get_mut(data()).as<T>();
    }

    template<typename T>
    static Binding<f32> as_number(const RuntimeField& field, const PropertyList::Data& data) {
        return {.get = [&field, data] { return static_cast<f32>(value_of<T>(field, data)); },
                .set =
                    [&field, data](const f32& value) {
                        if constexpr (std::is_unsigned_v<T>)
                            value_of<T>(field, data) = static_cast<T>(std::lround(std::max(value, 0.0f)));
                        else if constexpr (std::is_integral_v<T>)
                            value_of<T>(field, data) = static_cast<T>(std::lround(value));
                        else
                            value_of<T>(field, data) = static_cast<T>(value);
                    }};
    }

    template<typename T>
    static Binding<T> as_is(const RuntimeField& field, const PropertyList::Data& data) {
        return {.get = [&field, data] { return value_of<T>(field, data); },
                .set = [&field, data](const T& value) { value_of<T>(field, data) = value; }};
    }

    static Binding<int> as_choice(const RuntimeField& field, const PropertyList::Data& data) {
        return {.get =
                    [&field, data] {
                        int value = 0;
                        std::memcpy(&value, field.get_mut(data()).data, std::min(field.size, sizeof(value)));
                        return value;
                    },
                .set =
                    [&field, data](const int& value) {
                        std::memcpy(field.get_mut(data()).data, &value, std::min(field.size, sizeof(value)));
                    }};
    }

    static Binding<Vector4> as_opaque(const Binding<Vector3>& rgb) {
        return {.get =
                    [rgb] {
                        const auto color = rgb.get();
                        return Vector4{color.x, color.y, color.z, 1.0f};
                    },
                .set = [rgb](const Vector4& color) { rgb.set({color.x, color.y, color.z}); }};
    }

    static std::vector<Binding<f32>> parts_of(const Binding<Vector3>& whole) {
        std::vector<Binding<f32>> parts;
        for (const std::size_t i : {0u, 1u, 2u})
            parts.push_back({.get = [whole, i] { return whole.get().data[i]; },
                             .set =
                                 [whole, i](const f32& value) {
                                     auto changed = whole.get();
                                     changed.data[i] = value;
                                     whole.set(changed);
                                 }});
        return parts;
    }

    static Binding<Vector3> as_degrees(const Binding<Quaternion>& rotation) {
        struct Angles {
            Quaternion rotation{};
            Vector3 degrees{};
        };

        const auto start = rotation.get();
        const auto shown = std::make_shared<Angles>(start, start.to_euler() * math::Constantsf::rad_to_deg);
        return {.get =
                    [rotation, shown] {
                        if (const auto current = rotation.get(); current != shown->rotation)
                            *shown = {current, current.to_euler() * math::Constantsf::rad_to_deg};
                        return shown->degrees;
                    },
                .set =
                    [rotation, shown](const Vector3& degrees) {
                        *shown = {Quaternion::from_euler(radians(degrees.x), radians(degrees.y), radians(degrees.z)),
                                  degrees};
                        rotation.set(shown->rotation);
                    }};
    }

    Property& PropertyList::add(std::string label, MakeField make) {
        return m_properties.emplace_back(Property{.label = std::move(label),
                                                  .tip = {},
                                                  .group = std::exchange(m_next_group, {}),
                                                  .is_enabled = {},
                                                  .make = std::move(make)});
    }

    void PropertyList::add_group(std::string name) {
        m_next_group = std::move(name);
    }

    Property& PropertyList::add_number(std::string label, Binding<f32> binding, NumberStyle style, Edit edit) {
        return add(std::move(label), make<NumberField>(std::move(binding), std::move(style), std::move(edit)));
    }

    Property& PropertyList::add_color(std::string label, Binding<Vector4> binding, const bool has_alpha, Edit edit) {
        return add(std::move(label),
                   make<ColorField>(std::ref(m_colors), std::move(binding), has_alpha, std::move(edit)));
    }

    Property& PropertyList::add_asset(std::string label, std::string icon, std::function<std::string()> name,
                                      AssetField::Accept accept) {
        return add(std::move(label), make<AssetField>(std::move(icon), std::move(name), std::move(accept)));
    }

    void PropertyList::add_direction(const Binding<Vector3>& binding, const Edit& edit) {
        const auto angle = [&binding](f32 Vector2::* part) {
            return Binding<f32>{.get = [binding, part] { return sky_angles_of(binding.get()).*part; },
                                .set =
                                    [binding, part](const f32& value) {
                                        auto angles = sky_angles_of(binding.get());
                                        angles.*part = value;
                                        binding.set(light_direction_of(angles));
                                    }};
        };
        const std::string degrees = "\u00b0";
        add_number("Elevation", angle(&Vector2::x),
                   {.step = 0.25f, .min = -89.9f, .max = 89.9f, .decimals = 1, .unit = degrees}, edit);
        add_number("Azimuth", angle(&Vector2::y),
                   {.step = 0.5f, .min = -180.0f, .max = 180.0f, .decimals = 1, .unit = degrees}, edit);
    }

    void PropertyList::add_button(std::string label, std::function<void()> action) {
        add({}, make<ButtonField>(std::move(label), std::move(action))).is_wide = true;
    }

    void PropertyList::add_fields(const reflection::RuntimeTypeInfo& type, const Data& data, const Edit& edit) {
        for (const auto& field : type.fields) {
            if (field.has_attr<attr::HideInEditor>())
                continue;
            if (const auto group = field.find_attr<attr::Group>())
                add_group(std::string{group->name});

            const auto first = m_properties.size();
            add_field(field, data, edit);

            const auto enabled_by = field.find_attr<attr::EnabledBy>();
            const auto toggle =
                enabled_by ? std::ranges::find(type.fields, enabled_by->key, &RuntimeField::key) : type.fields.end();
            if (toggle == type.fields.end())
                continue;
            for (std::size_t i = first; i < m_properties.size(); ++i)
                m_properties[i].is_enabled = [&toggle = *toggle, data] { return value_of<bool>(toggle, data); };
        }
    }

    void PropertyList::add_field(const RuntimeField& field, const Data& data, const Edit& edit) {
        const std::string label{field.label};
        const auto type = field.value_type;
        const auto whole_number = [&](Binding<f32> binding) {
            auto style = style_of(field, 0.1f);
            style.decimals = 0;
            return make<NumberField>(std::move(binding), std::move(style), edit);
        };

        MakeField maker;
        if (type == typeid(Vector3) && field.has_attr<attr::Normalized>()) {
            add_direction(as_is<Vector3>(field, data), edit);
            return;
        }
        if (!field.enum_labels.empty())
            maker = make<ChoiceField>(std::ref(m_popups), field.enum_labels, as_choice(field, data), edit);
        else if (type == typeid(f32))
            maker = make<NumberField>(as_number<f32>(field, data), style_of(field, 0.1f), edit);
        else if (type == typeid(f64))
            maker = make<NumberField>(as_number<f64>(field, data), style_of(field, 0.1f), edit);
        else if (type == typeid(i32))
            maker = whole_number(as_number<i32>(field, data));
        else if (type == typeid(u32))
            maker = whole_number(as_number<u32>(field, data));
        else if (type == typeid(u8))
            maker = whole_number(as_number<u8>(field, data));
        else if (type == typeid(bool))
            maker = make<SwitchField>(as_is<bool>(field, data), edit);
        else if (type == typeid(std::string))
            maker = make<TextField>(as_is<std::string>(field, data), edit);
        else if (type == typeid(Vector3) && field.has_attr<attr::Color>())
            maker = make<ColorField>(std::ref(m_colors), as_opaque(as_is<Vector3>(field, data)), false, edit);
        else if (type == typeid(Vector4) && field.has_attr<attr::Color>())
            maker = make<ColorField>(std::ref(m_colors), as_is<Vector4>(field, data), true, edit);
        else if (type == typeid(Vector3)) {
            auto style = style_of(field, 0.05f);
            style.decimals = std::min(style.decimals, 2);
            maker = make_axes(parts_of(as_is<Vector3>(field, data)), std::move(style), edit);
        } else if (type == typeid(Quaternion))
            maker =
                make_axes(parts_of(as_degrees(as_is<Quaternion>(field, data))), {.step = 0.5f, .decimals = 1}, edit);
        else
            return;
        auto& property = add(label, std::move(maker));
        property.tip = field.find_attr<attr::Tooltip>().value_or(attr::Tooltip{}).text;
        property.is_vector = type == typeid(Quaternion) || (type == typeid(Vector3) && !field.has_attr<attr::Color>());
    }

    class PropertyElement final : public Rml::Element {
      public:
        PropertyElement(const Rml::String& tag, const PropertyInstancer& instancer)
            : Element(tag), m_instancer(instancer) {}

      protected:
        void OnAttributeChange(const Rml::ElementAttributes& changed) override {
            Element::OnAttributeChange(changed);
            m_is_stale |= changed.count("key") > 0;
        }

        void OnUpdate() override {
            Element::OnUpdate();
            if (std::exchange(m_is_stale, false)) {
                m_fields.clear();
                ui::clear(*this);
                if (const auto* make = m_instancer.find(GetAttribute("key", 0)))
                    m_fields = (*make)(*this);
            }
            if (m_instancer.find(GetAttribute("key", 0)))
                for (const auto& field : m_fields)
                    field->refresh();
        }

      private:
        const PropertyInstancer& m_instancer;
        std::vector<std::unique_ptr<Field>> m_fields;
        bool m_is_stale{false};
    };

    int PropertyInstancer::keep(MakeField make) {
        m_makers.emplace(m_next, std::move(make));
        return m_next++;
    }

    void PropertyInstancer::forget(const int key) {
        m_makers.erase(key);
    }

    const MakeField* PropertyInstancer::find(const int key) const {
        const auto it = m_makers.find(key);
        return it != m_makers.end() ? &it->second : nullptr;
    }

    Rml::ElementPtr PropertyInstancer::InstanceElement(Rml::Element*, const Rml::String& tag,
                                                       const Rml::XMLAttributes&) {
        return Rml::ElementPtr(new PropertyElement(tag, *this));
    }

    void PropertyInstancer::ReleaseElement(Rml::Element* element) {
        delete element;
    }

    PropertySheet::~PropertySheet() {
        forget_keys();
    }

    void PropertySheet::show_in(ui::Model& model) {
        model.show("sections", m_shown);
        model.on("fold", [this](const std::string& title) { fold(title); });
        model.on("section_menu", [this](Rml::Event& event, const int index) {
            event.StopPropagation();
            if (index < static_cast<int>(m_sections.size()) && m_sections[static_cast<std::size_t>(index)].open_menu)
                m_sections[static_cast<std::size_t>(index)].open_menu(ui::mouse_of(event));
        });
    }

    void PropertySheet::forget_keys() {
        for (const int key : std::exchange(m_keys, {}))
            m_instancer.forget(key);
    }

    int PropertySheet::keep(MakeField make) {
        return m_keys.emplace_back(m_instancer.keep(std::move(make)));
    }

    void PropertySheet::clear() {
        forget_keys();
        m_sections.clear();
    }

    PropertyList& PropertySheet::add_section(std::string title, std::string icon, std::string color,
                                             std::function<void(const Vector2&)> open_menu) {
        return m_sections
            .emplace_back(std::move(title), "/icons/" + icon + ".svg", std::move(color), std::move(open_menu),
                          PropertyList{m_popups, m_colors})
            .properties;
    }

    void PropertySheet::fold(const std::string& title) {
        if (std::erase(m_folded, title) == 0)
            m_folded.push_back(title);
        auto shown = *m_shown;
        for (auto& section : shown)
            section.is_folded = std::ranges::contains(m_folded, section.title);
        m_shown = std::move(shown);
    }

    void PropertySheet::publish() {
        std::vector<ShownSection> shown;
        for (auto& section : m_sections) {
            std::vector<Row> rows;
            for (const auto& property : section.properties.all()) {
                rows.push_back({.key = keep(property.make),
                                .label = property.label,
                                .tip = property.tip,
                                .group = property.group,
                                .is_wide = property.is_wide,
                                .is_vector = property.is_vector});
            }
            shown.push_back({.title = section.title,
                             .icon = section.icon,
                             .color = section.color,
                             .is_folded = std::ranges::contains(m_folded, section.title),
                             .has_menu = section.open_menu != nullptr,
                             .rows = std::move(rows)});
        }
        m_shown = std::move(shown);
        refresh();
    }

    void PropertySheet::refresh() {
        auto shown = *m_shown;
        for (std::size_t s = 0; s < m_sections.size(); ++s) {
            const auto& properties = m_sections[s].properties.all();
            for (std::size_t p = 0; p < properties.size(); ++p)
                shown[s].rows[p].is_enabled = !properties[p].is_enabled || properties[p].is_enabled();
        }
        m_shown = std::move(shown);
    }
} // namespace star::editor
