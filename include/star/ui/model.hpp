#pragma once

#include <functional>
#include <string>
#include <tuple>
#include <type_traits>
#include <typeindex>
#include <unordered_set>
#include <utility>
#include <vector>

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/Variant.h>

#include "star/core/reflection/reflect.hpp"
#include "star/math/math.hpp"

namespace Rml {
    class Context;
} // namespace Rml

namespace star::ui {
    class Model;

    template<typename T>
    class Value {
      public:
        Value() = default;

        Value(T initial) : m_value(std::move(initial)) {}

        Value(const Value&) = delete;

        Value& operator=(const Value& other) {
            return *this = other.m_value;
        }

        Value& operator=(T value);

        [[nodiscard]] const T& operator*() const noexcept {
            return m_value;
        }

        [[nodiscard]] const T* operator->() const noexcept {
            return &m_value;
        }

      private:
        friend class Model;

        T m_value{};
        Model* m_model{nullptr};
        std::string m_name;
    };

    using KnownTypes = std::unordered_set<std::type_index>;

    class Model {
      public:
        Model(Rml::Context& context, std::string name, KnownTypes& known_types);
        ~Model();

        Model(const Model&) = delete;
        Model& operator=(const Model&) = delete;

        template<typename T>
        void show(const std::string& name, Value<T>& value) {
            show(name, value.m_value);
            value.m_model = this;
            value.m_name = name;
        }

        template<typename T>
        void show(const std::string& name, T& value) {
            learn<T>();
            m_constructor.Bind(name, &value);
        }

        template<typename Handler>
        void on(const std::string& name, Handler handler) {
            bind(name, std::function{std::move(handler)});
        }

        void changed(const std::string& name);
        void changed();

        [[nodiscard]] const std::string& name() const noexcept {
            return m_name;
        }

      private:
        template<typename T>
        struct List : std::false_type {};

        template<typename T>
        struct List<std::vector<T>> : std::true_type {};

        template<typename T>
        static T argument(const Rml::VariantList& arguments, const std::size_t index) {
            return index < arguments.size() ? arguments[index].Get<T>() : T{};
        }

        template<typename... Args>
        void bind(const std::string& name, std::function<void(Rml::Event&, Args...)> handler) {
            m_constructor.BindEventCallback(name,
                                            [handler = std::move(handler)](Rml::DataModelHandle, Rml::Event& event,
                                                                           const Rml::VariantList& arguments) {
                                                [&]<std::size_t... I>(std::index_sequence<I...>) {
                                                    handler(event, argument<std::decay_t<Args>>(arguments, I)...);
                                                }(std::index_sequence_for<Args...>{});
                                            });
        }

        template<typename... Args>
        void bind(const std::string& name, std::function<void(Args...)> handler) {
            bind(name, std::function<void(Rml::Event&, Args...)>{
                           [handler = std::move(handler)](Rml::Event&, Args... arguments) { handler(arguments...); }});
        }

        [[nodiscard]] bool is_new(std::type_index type);

        template<typename T>
        void learn() {
            if constexpr (std::is_enum_v<T>) {
                if (is_new(typeid(T)))
                    m_constructor.RegisterScalar<T>(
                        [](const T& value, Rml::Variant& shown) { shown = static_cast<int>(value); },
                        [](T& value, const Rml::Variant& typed) { value = static_cast<T>(typed.Get<int>()); });
            } else if constexpr (List<T>::value) {
                learn<typename T::value_type>();
                if (is_new(typeid(T)))
                    m_constructor.RegisterArray<T>();
            } else if constexpr (std::is_class_v<T> && !std::is_same_v<T, std::string>) {
                if (is_new(typeid(T)))
                    learn_members<T>();
            }
        }

        template<typename T>
        void learn_members() {
            std::vector<std::function<void(Rml::StructHandle<T>&)>> members;
            const auto member = [this, &members]<typename M>(const std::string_view name, M T::* pointer) {
                learn<M>();
                members.push_back([name = std::string{name}, pointer](Rml::StructHandle<T>& type) {
                    type.RegisterMember(name, pointer);
                });
            };
            if constexpr (reflection::Reflected<T>) {
                reflection::for_each_field_desc<T>([&](const auto& field) { member(field.key, field.ptr); });
            } else if constexpr (requires { &T::x; }) {
                member("x", &T::x);
                member("y", &T::y);
                if constexpr (requires { &T::z; })
                    member("z", &T::z);
                if constexpr (requires { &T::w; })
                    member("w", &T::w);
            } else {
                T::describe(member);
            }

            auto type = m_constructor.RegisterStruct<T>();
            for (const auto& add : members)
                add(type);
        }

        Rml::Context& m_context;
        std::string m_name;
        KnownTypes& m_known_types;
        Rml::DataModelConstructor m_constructor;
    };

    template<typename T>
    Value<T>& Value<T>::operator=(T value) {
        if (!(m_value == value)) {
            m_value = std::move(value);
            if (m_model)
                m_model->changed(m_name);
        }
        return *this;
    }
} // namespace star::ui
