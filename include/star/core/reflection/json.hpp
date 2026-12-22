#pragma once

#include <algorithm>
#include <string>

#include <nlohmann/json.hpp>

#include "attributes.hpp"
#include "visitors/visitor.hpp"

namespace star::reflection {
    class JsonWriteVisitor {
      public:
        explicit JsonWriteVisitor(nlohmann::json& out) : m_out{out} {}

        template<typename Field, typename Value>
        void operator()(const Field& field, const Value& value) const {
            if constexpr (Field::template has_attr<attr::Transient>())
                return;

            auto& out = m_out[std::string{field.key}];
            if constexpr (std::is_enum_v<Value>)
                field.visit_enum_options(
                    [&](const auto& options) { out = options.labels.at(static_cast<std::size_t>(value)); });
            else
                out = value;
        }

      private:
        nlohmann::json& m_out;
    };

    template<typename Report>
    class JsonReadVisitor {
      public:
        JsonReadVisitor(const nlohmann::json& in, Report& report) : m_in{in}, m_report{report} {}

        template<typename Field, typename Value>
        void operator()(const Field& field, Value& value) const {
            if constexpr (Field::template has_attr<attr::Transient>())
                return;

            const auto it = m_in.find(field.key);
            if (it == m_in.end())
                return;

            try {
                if constexpr (std::is_enum_v<Value>)
                    read_enum(field, *it, value);
                else
                    it->get_to(value);
            } catch (const nlohmann::json::exception& error) {
                m_report("'" + std::string{field.key} + "' was ignored, " + error.what());
            }
        }

      private:
        template<typename Field, typename Value>
        void read_enum(const Field& field, const nlohmann::json& in, Value& value) const {
            static_assert(Field::has_enum_options(), "Enum fields need EnumOptions to be saved by name");
            field.visit_enum_options([&](const auto& options) {
                const auto& labels = options.labels;
                const auto index =
                    in.is_number_integer()
                        ? in.get<std::size_t>()
                        : static_cast<std::size_t>(std::ranges::find(labels, in.get<std::string>()) - labels.begin());
                if (index < labels.size())
                    value = static_cast<Value>(index);
                else
                    m_report("'" + std::string{field.key} + "' was ignored, " + in.dump() +
                             " is not one of its options");
            });
        }

        const nlohmann::json& m_in;
        Report& m_report;
    };

    template<Reflected T>
    [[nodiscard]] nlohmann::json write_json(const T& value) {
        nlohmann::json j = nlohmann::json::object();
        for_each_field(value, JsonWriteVisitor{j});
        return j;
    }

    template<Reflected T, typename Report>
    void read_json(const nlohmann::json& j, T& value, Report report) {
        if (j.is_object())
            for_each_field(value, JsonReadVisitor<Report>{j, report});
    }
} // namespace star::reflection
