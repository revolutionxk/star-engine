#pragma once

#include <concepts>
#include <type_traits>
#include <utility>

#include "../type_info.hpp"

namespace star::reflection {

    template<Reflected T, typename V>
    constexpr void for_each_field(T& obj, V&& visitor) {
        std::apply([&obj, &visitor](const auto&... info) { (visitor(info, obj.*info.ptr), ...); }, TypeInfo<T>::fields);
    }

    template<Reflected T, typename V>
    constexpr void for_each_field(const T& obj, V&& visitor) {
        std::apply([&obj, &visitor](const auto&... info) { (visitor(info, obj.*info.ptr), ...); }, TypeInfo<T>::fields);
    }

    template<Reflected T, typename V>
    constexpr void for_each_field_desc(V&& visitor) {
        std::apply([&visitor](const auto&... info) { (visitor(info), ...); }, TypeInfo<T>::fields);
    }

} // namespace star::reflection
