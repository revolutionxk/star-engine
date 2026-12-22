#pragma once

#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

#include "attributes.hpp"

namespace star::reflection {
    template<typename Owner, typename Value, typename... Attrs>
    struct FieldInfo {
        using owner_type = Owner;
        using value_type = Value;
        using attr_tuple = std::tuple<Attrs...>;

        std::string_view key;
        std::string_view label;
        Value Owner::* ptr;
        attr_tuple attributes{};

        template<typename A>
        [[nodiscard]] static constexpr bool has_attr() noexcept {
            return (std::is_same_v<A, Attrs> || ...);
        }

        [[nodiscard]] static constexpr bool has_enum_options() noexcept {
            return (attr::is_enum_options_v<Attrs> || ...);
        }

        template<typename Fn>
        constexpr void visit_enum_options(Fn&& fn) const {
            std::apply(
                [&fn]<typename... As>(const As&... a) {
                    (
                        [&fn, &a] {
                            if constexpr (attr::is_enum_options_v<std::decay_t<decltype(a)>>) {
                                fn(a);
                            }
                        }(),
                        ...);
                },
                attributes);
        }

        template<typename A>
            requires attr::Attribute<std::decay_t<A>>
        [[nodiscard]] constexpr auto operator|(this const FieldInfo& self, A&& a) noexcept {
            auto new_attrs = std::tuple_cat(self.attributes, std::make_tuple(std::forward<A>(a)));
            return FieldInfo<Owner, Value, Attrs..., std::decay_t<A>>{self.key, self.label, self.ptr,
                                                                      std::move(new_attrs)};
        }
    };

    template<typename Owner, typename Value>
    [[nodiscard]] constexpr auto field(const std::string_view key, const std::string_view label,
                                       Value Owner::* ptr) noexcept {
        return FieldInfo<Owner, Value>{key, label, ptr};
    }

    template<typename Owner, typename Value>
    [[nodiscard]] constexpr auto field(const std::string_view key, Value Owner::* ptr) noexcept {
        return field(key, key, ptr);
    }

} // namespace star::reflection
