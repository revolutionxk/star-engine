#include "properties.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <ranges>
#include <utility>

#include "../core/asset_kinds.hpp"
#include "../core/visuals.hpp"
#include "curve_fields.hpp"
#include "popups.hpp"
#include "star/core/text.hpp"
#include "star/project/project.hpp"
#include "star/resources/sound/sound.hpp"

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

    static NumberStyle axis_style(const RuntimeField& field) {
        auto style = style_of(field, 0.05f);
        style.decimals = std::min(style.decimals, 2);
        return style;
    }

    static MakeField make_axes(std::vector<Binding<f32>> parts, NumberStyle style, const Edit& edit,
                               const bool is_named = true) {
        return [parts = std::move(parts), style = std::move(style), edit, is_named](Rml::Element& parent) {
            constexpr std::array NAMES{"x", "y", "z", "w"};
            std::vector<std::unique_ptr<Field>> fields;
            for (std::size_t i = 0; i < parts.size(); ++i) {
                auto named = style;
                if (is_named)
                    named.axis = NAMES[i];
                fields.push_back(std::make_unique<NumberField>(parent, parts[i], named, edit));
            }
            return fields;
        };
    }

    template<typename T>
    static T& value_of(const RuntimeField& field, const PropertyData::One& data) {
        return *field.get_mut(data()).as<T>();
    }

    template<typename T>
    static Binding<f32> as_number(const RuntimeField& field, const PropertyData::One& data) {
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
    static Binding<T> as_is(const RuntimeField& field, const PropertyData::One& data) {
        return {.get = [&field, data] { return value_of<T>(field, data); },
                .set = [&field, data](const T& value) { value_of<T>(field, data) = value; }};
    }

    static Binding<int> as_choice(const RuntimeField& field, const PropertyData::One& data) {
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

    static Binding<int> as_choice_of(const std::vector<std::string>& names, const Binding<std::string>& text) {
        return {.get = [names, text] { return static_cast<int>(std::ranges::find(names, text.get()) - names.begin()); },
                .set = [names, text](const int& value) { text.set(names[static_cast<std::size_t>(value)]); },
                .is_mixed = text.is_mixed};
    }

    static Binding<Vector4> as_opaque(const Binding<Vector3>& rgb) {
        return {.get =
                    [rgb] {
                        const auto color = rgb.get();
                        return Vector4{color.x, color.y, color.z, 1.0f};
                    },
                .set = [rgb](const Vector4& color) { rgb.set({color.x, color.y, color.z}); }};
    }

    static Binding<Vector4> as_aligned(const Binding<PackedVector4>& packed) {
        return {.get = [packed] { return Vector4{packed.get()}; },
                .set = [packed](const Vector4& value) { packed.set(value); }};
    }

    template<typename Vector>
    static std::vector<Binding<f32>> parts_of(const Binding<Vector>& whole,
                                              const std::initializer_list<f32 Vector::*> members) {
        std::vector<Binding<f32>> parts;
        for (const auto member : members)
            parts.push_back({.get = [whole, member] { return whole.get().*member; },
                             .set =
                                 [whole, member](const f32& value) {
                                     auto changed = whole.get();
                                     changed.*member = value;
                                     whole.set(changed);
                                 }});
        return parts;
    }

    static std::vector<Binding<f32>> parts_of(const Binding<Vector3>& whole) {
        return parts_of<Vector3>(whole, {&Vector3::x, &Vector3::y, &Vector3::z});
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

    template<typename Bind>
    static auto bind_all(const PropertyData& data, const Bind& bind) {
        std::vector<decltype(bind(data.subjects.front()))> all;
        for (const auto& one : data.subjects)
            all.push_back(bind(one));
        return on_all(std::move(all));
    }

    template<typename Bind>
    static std::vector<Binding<f32>> bind_parts(const PropertyData& data, const Bind& bind) {
        std::vector<std::vector<Binding<f32>>> by_part;
        for (const auto& one : data.subjects) {
            const auto parts = bind(one);
            by_part.resize(parts.size());
            for (std::size_t i = 0; i < parts.size(); ++i)
                by_part[i].push_back(parts[i]);
        }
        std::vector<Binding<f32>> shared;
        for (auto& part : by_part)
            shared.push_back(on_all(std::move(part)));
        return shared;
    }

    template<typename T>
    static Binding<f32> numbers_of(const RuntimeField& field, const PropertyData& data) {
        return bind_all(data, [&field](const auto& one) { return as_number<T>(field, one); });
    }

    template<typename T>
    static Binding<T> values_of(const RuntimeField& field, const PropertyData& data) {
        return bind_all(data, [&field](const auto& one) { return as_is<T>(field, one); });
    }

    template<typename Ref>
    static MakeField make_asset(SlotHelper* helper, const std::string& icon, const RuntimeField& field,
                                const PropertyData& data, const Edit& edit,
                                std::function<std::string(const Ref&)> name_of,
                                std::function<Ref(const std::string&)> from, bool (*fits)(const std::string&)) {
        const auto names = bind_all(data, [&field, name_of](const auto& one) {
            return Binding<std::string>{.get = [&field, one, name_of] { return name_of(value_of<Ref>(field, one)); }};
        });
        const auto use = [refs = values_of<Ref>(field, data), edit](const Ref& ref) {
            edit.begin();
            refs.set(ref);
            edit.commit();
        };
        return make<AssetField>(helper, icon, name_on_all(names),
                                Slot{.accept = [use, from](const std::string& name) { use(from(name)); },
                                     .fits = fits,
                                     .clear = [use] { use({}); }});
    }

    static MakeField make_entity(SlotHelper* helper, const RuntimeField& field, const PropertyData& data,
                                 const Edit& edit, const PropertyOwner& owner) {
        const auto path_of = name_on_all(values_of<std::string>(field, data));
        const auto use = [&field, data, edit](const std::function<std::string(std::size_t)>& path) {
            edit.begin();
            for (std::size_t i = 0; i < data.subjects.size(); ++i)
                value_of<std::string>(field, data.subjects[i]) = path(i);
            edit.commit();
        };
        Slot slot{.accept =
                      [use, path_to = owner.path_to](const std::string& entity) {
                          use([&](const std::size_t subject) { return path_to(subject, std::stoull(entity)); });
                      },
                  .clear = [use] { use([](std::size_t) { return std::string{}; }); },
                  .kind = Slot::Kind::Entity};
        if (owner.go_to)
            slot.show = [path_of, go_to = owner.go_to] { go_to(path_of()); };
        return make<AssetField>(helper, std::string{"circle-dashed"}, path_of, slot);
    }

    static bool is_sound_name(const std::string& name) {
        return resources::is_sound(name);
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

    Property& PropertyList::add_vector(std::string label, const Binding<Vector4>& binding, const std::size_t numbers,
                                       NumberStyle style, const Edit& edit) {
        std::vector<Binding<f32>> parts;
        for (f32 Vector4::* part : {&Vector4::x, &Vector4::y, &Vector4::z, &Vector4::w})
            if (parts.size() < numbers)
                parts.push_back({.get = [binding, part] { return binding.get().*part; },
                                 .set =
                                     [binding, part](const f32& value) {
                                         auto whole = binding.get();
                                         whole.*part = value;
                                         binding.set(whole);
                                     }});
        if (parts.size() == 1)
            return add_number(std::move(label), std::move(parts.front()), std::move(style), edit);
        auto& property = add(std::move(label), make_axes(std::move(parts), std::move(style), edit));
        property.is_vector = true;
        return property;
    }

    Property& PropertyList::add_color(std::string label, Binding<Vector4> binding, const bool has_alpha, Edit edit) {
        return add(std::move(label),
                   make<ColorField>(std::ref(m_tools.colors), std::move(binding), has_alpha, std::move(edit)));
    }

    Property& PropertyList::add_asset(std::string label, std::string icon, std::function<std::string()> name,
                                      Slot slot) {
        const auto clear = slot.clear;
        const auto has_value = [name] { return !name().empty(); };
        auto& property =
            add(std::move(label), make<AssetField>(m_tools.slots, std::move(icon), std::move(name), std::move(slot)));
        if (clear) {
            property.is_changed = has_value;
            property.reset = clear;
        }
        return property;
    }

    Property& PropertyList::add_switch(std::string label, Binding<bool> binding) {
        return add(std::move(label), make<SwitchField>(std::move(binding), Edit::untracked()));
    }

    Property& PropertyList::add_choice(std::string label, std::vector<std::string> options, Binding<int> binding,
                                       Edit edit) {
        return add(std::move(label), make<ChoiceField>(std::ref(m_tools.popups), std::move(options), std::move(binding),
                                                       std::move(edit)));
    }

    void PropertyList::add_note(const std::string& text) {
        add({}, [text](Rml::Element& parent) {
            ui::append(parent, "div", "note", text);
            return std::vector<std::unique_ptr<Field>>{};
        }).is_wide = true;
    }

    void PropertyList::add_button(std::string label, std::function<void()> action) {
        add({}, make<ButtonField>(std::move(label), std::move(action))).is_wide = true;
    }

    void PropertyList::add_fields(const reflection::RuntimeTypeInfo& type, const Data& data, const Edit& edit,
                                  const std::string_view skipped, const PropertyOwner& owner) {
        for (const auto& field : type.fields) {
            if (field.has_attr<attr::HideInEditor>() || field.has_attr<attr::GameOnly>() || field.key == skipped)
                continue;
            if (const auto group = field.find_attr<attr::Group>())
                add_group(std::string{group->name});
            add_field(type, field, data, edit, owner);
        }
    }

    void PropertyList::add_field(const reflection::RuntimeTypeInfo& type, const RuntimeField& field, const Data& data,
                                 const Edit& edit, const PropertyOwner& owner) {
        const std::string label{field.label};
        const auto kind = field.value_type;
        const auto whole_number = [&](Binding<f32> binding) {
            auto style = style_of(field, 0.1f);
            style.decimals = 0;
            return make<NumberField>(std::move(binding), std::move(style), edit);
        };

        MakeField maker;
        if (!field.enum_labels.empty())
            maker = make<ChoiceField>(
                std::ref(m_tools.popups), std::vector<std::string>{field.enum_labels.begin(), field.enum_labels.end()},
                bind_all(data, [&field](const auto& one) { return as_choice(field, one); }), edit);
        else if (kind == typeid(f32))
            maker = make<NumberField>(numbers_of<f32>(field, data), style_of(field, 0.1f), edit);
        else if (kind == typeid(f64))
            maker = make<NumberField>(numbers_of<f64>(field, data), style_of(field, 0.1f), edit);
        else if (kind == typeid(i32))
            maker = whole_number(numbers_of<i32>(field, data));
        else if (kind == typeid(u32))
            maker = whole_number(numbers_of<u32>(field, data));
        else if (kind == typeid(u8) && field.has_attr<attr::CollisionLayer>() && owner.names_for)
            maker =
                make<ChoiceField>(std::ref(m_tools.popups), owner.names_for(field.key),
                                  bind_all(data, [&field](const auto& one) { return as_choice(field, one); }), edit);
        else if (kind == typeid(u8))
            maker = whole_number(numbers_of<u8>(field, data));
        else if (kind == typeid(bool))
            maker = make<SwitchField>(values_of<bool>(field, data), edit);
        else if (kind == typeid(std::string) && field.has_attr<attr::EntityPath>())
            maker = make_entity(m_tools.slots, field, data, edit, owner);
        else if (kind == typeid(resources::PrefabRef))
            maker = make_asset<resources::PrefabRef>(
                m_tools.slots, "package", field, data, edit,
                [](const resources::PrefabRef& ref) { return ref.prefab.name; },
                [resolve = owner.resolve](const std::string& name) {
                    return resources::PrefabRef{resolve({.name = name})};
                },
                is_prefab);
        else if (kind == typeid(resources::SoundRef))
            maker = make_asset<resources::SoundRef>(
                m_tools.slots, "volume-2", field, data, edit,
                [](const resources::SoundRef& ref) { return ref.sound.name; },
                [resolve = owner.resolve](const std::string& name) {
                    return resources::SoundRef{resolve({.name = name})};
                },
                is_sound_name);
        else if (kind == typeid(resources::PrefabKey))
            maker = make_asset<resources::PrefabKey>(
                m_tools.slots, "package", field, data, edit,
                [resolve = owner.resolve](const resources::PrefabKey& key) { return resolve({key.uuid, {}}).name; },
                [resolve = owner.resolve](const std::string& name) {
                    return resources::PrefabKey{resolve({.name = name}).uuid};
                },
                is_prefab);
        else if (kind == typeid(std::string)) {
            const auto text = values_of<std::string>(field, data);
            if (const auto names = owner.names_for ? owner.names_for(field.key) : std::vector<std::string>{};
                !names.empty()) {
                auto shown = names;
                std::ranges::replace(shown, std::string{}, std::string{"None"});
                maker = make<ChoiceField>(std::ref(m_tools.popups), shown, as_choice_of(names, text), edit);
            } else
                maker = make<TextField>(text, edit);
        } else if (kind == typeid(Vector3) && field.has_attr<attr::Color>())
            maker = make<ColorField>(
                std::ref(m_tools.colors),
                bind_all(data, [&field](const auto& one) { return as_opaque(as_is<Vector3>(field, one)); }), false,
                edit);
        else if (kind == typeid(Vector4) && field.has_attr<attr::Color>())
            maker = make<ColorField>(std::ref(m_tools.colors), values_of<Vector4>(field, data), true, edit);
        else if (kind == typeid(PackedVector4) && field.has_attr<attr::Color>())
            maker = make<ColorField>(
                std::ref(m_tools.colors),
                bind_all(data, [&field](const auto& one) { return as_aligned(as_is<PackedVector4>(field, one)); }),
                true, edit);
        else if (kind == typeid(Curve))
            maker = make<CurveField>(std::ref(m_tools.popups), label, values_of<Curve>(field, data), edit);
        else if (kind == typeid(Gradient))
            maker = make<GradientField>(std::ref(m_tools.colors), label, values_of<Gradient>(field, data), edit);
        else if (kind == typeid(Vector2))
            maker = make_axes(bind_parts(data,
                                         [&field](const auto& one) {
                                             return parts_of<Vector2>(as_is<Vector2>(field, one),
                                                                      {&Vector2::x, &Vector2::y});
                                         }),
                              field.has_attr<attr::Between>() ? style_of(field, 0.05f) : axis_style(field), edit,
                              !field.has_attr<attr::Between>());
        else if (kind == typeid(Vector3))
            maker =
                make_axes(bind_parts(data, [&field](const auto& one) { return parts_of(as_is<Vector3>(field, one)); }),
                          axis_style(field), edit);
        else if (kind == typeid(PackedVector4))
            maker = make_axes(bind_parts(data,
                                         [&field](const auto& one) {
                                             return parts_of<PackedVector4>(as_is<PackedVector4>(field, one),
                                                                            {&PackedVector4::x, &PackedVector4::y,
                                                                             &PackedVector4::z, &PackedVector4::w});
                                         }),
                              axis_style(field), edit);
        else if (kind == typeid(Quaternion))
            maker = make_axes(
                bind_parts(data,
                           [&field](const auto& one) { return parts_of(as_degrees(as_is<Quaternion>(field, one))); }),
                {.step = 0.5f, .decimals = 1}, edit);
        else
            return;
        auto& property = add(label, std::move(maker));
        property.tip = field.find_attr<attr::Tooltip>().value_or(attr::Tooltip{}).text;
        property.is_wide = kind == typeid(Curve) || kind == typeid(Gradient);
        property.is_vector = kind == typeid(Quaternion) ||
                             ((kind == typeid(Vector2) || kind == typeid(Vector3) || kind == typeid(PackedVector4)) &&
                              !field.has_attr<attr::Color>() && !field.has_attr<attr::Between>());

        if (const auto enabled_by = field.find_attr<attr::EnabledBy>())
            if (const auto toggle = std::ranges::find(type.fields, enabled_by->key, &RuntimeField::key);
                toggle != type.fields.end())
                property.is_enabled = [&toggle = *toggle, shown = data.subjects.front()] {
                    return value_of<bool>(toggle, shown);
                };
        if (type.defaults) {
            const auto defaults = [own = owner.defaults, kept = type.defaults](const std::size_t subject) {
                const void* from_owner = own ? own(subject) : nullptr;
                return from_owner ? from_owner : kept.get();
            };
            property.is_changed = [&field, data, defaults] {
                for (std::size_t i = 0; i < data.subjects.size(); ++i)
                    if (!field.is_same(data.subjects[i](), defaults(i)))
                        return true;
                return false;
            };
            property.reset = [&field, data, edit, defaults] {
                edit.begin();
                for (std::size_t i = 0; i < data.subjects.size(); ++i)
                    field.copy(data.subjects[i](), defaults(i));
                edit.commit();
            };
        }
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
        model.show("search", m_search);
        const auto section_at = [this](const int index) -> Section* {
            const auto place = static_cast<std::size_t>(index);
            return place < m_sections.size() ? &m_sections[place] : nullptr;
        };
        model.on("fold", [this](const std::string& title) { fold(title); });
        model.on("reset", [this](const int section, const int row) { reset(section, row); });
        model.on("toggle", [section_at](Rml::Event& event, const int index) {
            event.StopPropagation();
            const auto* section = section_at(index);
            if (!section || !section->toggle)
                return;
            const auto& [binding, edit] = *section->toggle;
            edit.begin();
            binding.set(!binding.get());
            edit.commit();
        });
        model.on("section_menu", [section_at](Rml::Event& event, const int index) {
            event.StopPropagation();
            if (const auto* section = section_at(index); section && section->open_menu)
                section->open_menu(ui::mouse_of(event));
        });
    }

    void PropertySheet::reset(const int section, const int row) {
        const auto place = static_cast<std::size_t>(section);
        if (place >= m_sections.size())
            return;
        const auto& properties = m_sections[place].properties.all();
        if (static_cast<std::size_t>(row) < properties.size() && properties[static_cast<std::size_t>(row)].reset)
            properties[static_cast<std::size_t>(row)].reset();
    }

    void PropertySheet::forget_keys() {
        for (const int key : std::exchange(m_keys, {}))
            m_tools.instancer.forget(key);
    }

    int PropertySheet::keep(MakeField make) {
        return m_keys.emplace_back(m_tools.instancer.keep(std::move(make)));
    }

    void PropertySheet::clear() {
        forget_keys();
        m_sections.clear();
    }

    PropertySheet::Section& PropertySheet::add_section(std::string title, std::string icon, std::string color,
                                                       std::function<void(const Vector2&)> open_menu) {
        return m_sections.emplace_back(std::move(title), "/icons/" + icon + ".svg", std::move(color),
                                       std::move(open_menu), std::nullopt, PropertyList{m_tools});
    }

    void PropertySheet::add_type(Section& section, const reflection::RuntimeTypeInfo& type,
                                 const PropertyList::Data& data, const Edit& edit, const PropertyOwner& owner) {
        const auto toggle = std::ranges::find_if(type.fields, [](const RuntimeField& field) {
            return field.value_type == typeid(bool) && (field.key == "enabled" || field.key == "visible");
        });
        if (toggle != type.fields.end())
            section.toggle =
                Toggle{bind_all(data, [&field = *toggle](const auto& one) { return as_is<bool>(field, one); }), edit};
        section.properties.add_fields(type, data, edit, toggle != type.fields.end() ? toggle->key : "", owner);
    }

    void PropertySheet::add_groups(const reflection::RuntimeTypeInfo& type, const PropertyList::Data& data,
                                   const Edit& edit) {
        const auto& fields = type.fields;
        for (auto first = fields.begin(); first != fields.end();) {
            const auto last = std::find_if(first + 1, fields.end(),
                                           [](const auto& field) { return field.template has_attr<attr::Group>(); });
            const std::string title{first->find_attr<attr::Group>().value_or(attr::Group{type.name}).name};
            const auto visual = visual_of_group(title);
            auto& section = add_section(title, visual.icon, visual.star_class);

            const bool is_switch =
                first->value_type == typeid(bool) && std::all_of(first + 1, last, [first](const auto& field) {
                    return field.template has_attr<attr::EnabledBy>();
                });
            if (is_switch)
                section.toggle = Toggle{
                    bind_all(data, [&field = *first](const auto& one) { return as_is<bool>(field, one); }), edit};
            for (auto field = is_switch ? first + 1 : first; field != last; ++field)
                section.properties.add_field(type, *field, data, edit);
            first = last;
        }
    }

    void PropertySheet::search(std::string text) {
        m_search = std::move(text);
    }

    void PropertySheet::fold(const std::string& title) {
        if (std::erase(m_folded, title) == 0)
            m_folded.push_back(title);
        refresh();
    }

    void PropertySheet::publish() {
        std::vector<ShownSection> shown;
        for (auto& section : m_sections) {
            std::vector<Row> rows;
            for (const auto& property : section.properties.all())
                rows.push_back({.key = keep(property.make),
                                .label = property.label,
                                .tip = property.tip,
                                .group = property.group,
                                .is_wide = property.is_wide,
                                .is_vector = property.is_vector});
            shown.push_back({.title = section.title,
                             .icon = section.icon,
                             .color = section.color,
                             .has_menu = section.open_menu != nullptr,
                             .has_toggle = section.toggle.has_value(),
                             .rows = std::move(rows)});
        }
        m_shown = std::move(shown);
        refresh();
    }

    void PropertySheet::refresh() {
        auto shown = *m_shown;
        const bool is_searching = !m_search->empty();
        for (std::size_t s = 0; s < shown.size(); ++s) {
            auto& section = shown[s];
            const auto& toggle = m_sections[s].toggle;
            section.is_on = !toggle || toggle->binding.get();
            section.is_folded = !is_searching && std::ranges::contains(m_folded, section.title);

            const bool is_named = is_searching && contains_ignoring_case(section.title, *m_search);
            const auto& properties = m_sections[s].properties.all();
            for (std::size_t p = 0; p < properties.size(); ++p) {
                auto& row = section.rows[p];
                row.is_enabled = section.is_on && (!properties[p].is_enabled || properties[p].is_enabled());
                row.is_changed = properties[p].is_changed && properties[p].is_changed();
                row.is_shown = !is_searching || is_named || contains_ignoring_case(row.label, *m_search);
            }
            section.is_shown = !is_searching || is_named || std::ranges::any_of(section.rows, &Row::is_shown);
        }
        m_shown = std::move(shown);
    }
} // namespace star::editor
