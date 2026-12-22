#pragma once

#include <string_view>

#include "field_info.hpp"
#include "type_id.hpp"

namespace star::reflection {
    template<typename T>
    struct TypeInfo;

    template<typename T>
    concept Reflected = requires {
        { TypeInfo<T>::name } -> std::convertible_to<std::string_view>;
        { TypeInfo<T>::fields };
    };

    template<Reflected T>
    [[nodiscard]] constexpr std::string_view type_name() noexcept {
        return TypeInfo<T>::name;
    }

    template<Reflected T>
    [[nodiscard]] constexpr TypeId id_of() noexcept {
        return TypeId{TypeInfo<T>::name};
    }

    template<Reflected T>
    [[nodiscard]] constexpr const auto& type_fields() noexcept {
        return TypeInfo<T>::fields;
    }

    template<typename T>
    concept EcsComponent = Reflected<T> && requires { requires TypeInfo<T>::is_component; };
} // namespace star::reflection
