#pragma once

#include <any>
#include <functional>
#include <memory>
#include <optional>
#include <ranges>
#include <set>
#include <string>
#include <string_view>
#include <typeindex>
#include <unordered_map>
#include <vector>

#include "visitors/visitor.hpp"

namespace star::reflection {
    struct AnyAttr {
        std::type_index type;
        std::any value;

        template<typename A>
        [[nodiscard]] static AnyAttr from(const A& a) {
            return {typeid(A), a};
        }

        template<typename A>
        [[nodiscard]] std::optional<A> as() const {
            if (type != typeid(A))
                return std::nullopt;
            return std::any_cast<A>(value);
        }

        template<typename A>
        [[nodiscard]] bool is() const noexcept {
            return type == typeid(A);
        }
    };

    struct AnyRef {
        void* data{};
        std::type_index type;
        bool is_const{false};

        template<typename T>
        [[nodiscard]] T* as() noexcept {
            if (is_const || type != typeid(T))
                return nullptr;
            return static_cast<T*>(data);
        }

        template<typename T>
        [[nodiscard]] const T* as() const noexcept {
            if (type != typeid(T))
                return nullptr;
            return static_cast<const T*>(data);
        }

        [[nodiscard]] bool is_valid() const noexcept {
            return data != nullptr;
        }
    };

    struct RuntimeField {
        std::string_view key;
        std::string_view label;
        std::type_index value_type{typeid(void)};
        std::size_t size{0};
        std::vector<AnyAttr> attributes;
        std::vector<std::string_view> enum_labels;

        std::function<AnyRef(void*)> get_mut;
        std::function<AnyRef(const void*)> get;
        std::function<bool(const void*, const void*)> is_same;
        std::function<void(void*, const void*)> copy;

        template<typename A>
        [[nodiscard]] bool has_attr() const noexcept {
            return std::ranges::any_of(attributes, [](const AnyAttr& a) { return a.type == typeid(A); });
        }

        template<typename A>
        [[nodiscard]] std::optional<A> find_attr() const noexcept {
            auto it = std::ranges::find_if(attributes, [](const AnyAttr& a) { return a.type == typeid(A); });
            return it != attributes.end() ? it->template as<A>() : std::nullopt;
        }
    };

    struct RuntimeTypeInfo {
        std::string_view name;
        TypeId id;
        std::size_t size{0};
        bool is_plain{false};
        std::vector<RuntimeField> fields;
        std::unordered_map<std::type_index, std::any> extensions;

        std::shared_ptr<const void> defaults;
        std::function<std::any(const void*)> clone;
        std::function<bool(void*, const std::any&)> restore;
    };

    class TypeRegistry {
      public:
        static TypeRegistry& instance() {
            static TypeRegistry s;
            return s;
        }

        TypeRegistry(const TypeRegistry&) = delete;
        TypeRegistry& operator=(const TypeRegistry&) = delete;

        template<Reflected T>
        void register_type() {
            constexpr TypeId id = id_of<T>();
            if (m_types.contains(id))
                return;

            RuntimeTypeInfo info{
                .name = type_name<T>(), .id = id, .size = sizeof(T), .is_plain = std::is_trivially_copyable_v<T>};

            for_each_field_desc<T>([&info]<typename T0>(const T0& field_desc) {
                using FD = std::decay_t<T0>;
                using ValueT = FD::value_type;

                RuntimeField rf;
                rf.key = field_desc.key;
                rf.label = field_desc.label;

                rf.value_type = typeid(ValueT);
                rf.size = sizeof(ValueT);

                rf.get_mut = [ptr = field_desc.ptr](void* obj) -> AnyRef {
                    auto& val = static_cast<T*>(obj)->*ptr;
                    return {&val, typeid(ValueT), false};
                };
                rf.get = [ptr = field_desc.ptr](const void* obj) -> AnyRef {
                    const auto& val = static_cast<const T*>(obj)->*ptr;
                    return {const_cast<ValueT*>(&val), typeid(ValueT), true};
                };
                rf.is_same = [ptr = field_desc.ptr](const void* a, const void* b) {
                    if constexpr (requires(const ValueT& value) { value == value; })
                        return static_cast<const T*>(a)->*ptr == static_cast<const T*>(b)->*ptr;
                    else
                        return true;
                };
                rf.copy = [ptr = field_desc.ptr](void* to, const void* from) {
                    static_cast<T*>(to)->*ptr = static_cast<const T*>(from)->*ptr;
                };
                std::apply([&rf](const auto&... a) { (rf.attributes.emplace_back(AnyAttr::from(a)), ...); },
                           field_desc.attributes);

                field_desc.visit_enum_options([&rf]<std::size_t N>(const attr::EnumOptions<N>& opts) {
                    rf.enum_labels.reserve(N);
                    for (std::size_t i = 0; i < N; ++i)
                        rf.enum_labels.push_back(opts.labels[i]);
                });

                info.fields.emplace_back(std::move(rf));
            });

            if constexpr (std::is_default_constructible_v<T>)
                info.defaults = std::make_shared<T>();
            info.clone = [](const void* obj) -> std::any { return std::any{*static_cast<const T*>(obj)}; };
            info.restore = [](void* obj, const std::any& boxed) -> bool {
                const T* source = std::any_cast<T>(&boxed);
                if (!source)
                    return false;
                *static_cast<T*>(obj) = *source;
                return true;
            };

            register_type(std::move(info));
        }

        const RuntimeTypeInfo& register_type(RuntimeTypeInfo info) {
            const TypeId id = info.id;
            return m_types[id] = std::move(info);
        }

        void remove(const TypeId id) {
            m_types.erase(id);
        }

        [[nodiscard]] const RuntimeTypeInfo* find(const TypeId id) const noexcept {
            const auto it = m_types.find(id);
            return it != m_types.end() ? &it->second : nullptr;
        }

        [[nodiscard]] const RuntimeTypeInfo* find(const std::string_view name) const noexcept {
            return find(TypeId{name});
        }

        template<Reflected T>
        [[nodiscard]] const RuntimeTypeInfo* find() const noexcept {
            return find(id_of<T>());
        }

        [[nodiscard]] auto all_types() const noexcept {
            return m_types | std::views::values;
        }

        [[nodiscard]] std::string_view keep(const std::string_view text) {
            return *m_texts.emplace(text).first;
        }

        template<typename Ext>
        void extend(const TypeId id, Ext ext) {
            const auto it = m_types.find(id);
            if (it == m_types.end())
                return;
            it->second.extensions[typeid(Ext)] = std::move(ext);
        }

        template<typename Ext>
        [[nodiscard]] const Ext* extension(const TypeId id) const noexcept {
            const auto it = m_types.find(id);
            if (it == m_types.end())
                return nullptr;
            auto ext_it = it->second.extensions.find(typeid(Ext));
            if (ext_it == it->second.extensions.end())
                return nullptr;
            return std::any_cast<Ext>(&ext_it->second);
        }

        template<typename Ext, Reflected T>
        [[nodiscard]] const Ext* extension() const noexcept {
            return extension<Ext>(id_of<T>());
        }

      private:
        TypeRegistry() = default;

        std::unordered_map<TypeId, RuntimeTypeInfo> m_types;
        std::set<std::string, std::less<>> m_texts;
    };
} // namespace star::reflection

#define STAR_META_CONCAT_IMPL(a, b) a##b
#define STAR_META_CONCAT(a, b) STAR_META_CONCAT_IMPL(a, b)
