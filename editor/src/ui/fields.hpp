#pragma once

#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "slot.hpp"
#include "star/ui/dom.hpp"

namespace star::editor {
    class ColorPicker;
    class Popups;

    struct Edit {
        std::function<void()> begin;
        std::function<void()> commit;

        [[nodiscard]] static Edit untracked() {
            return {[] {}, [] {}};
        }
    };

    template<typename T>
    struct Binding {
        std::function<T()> get;
        std::function<void(const T&)> set;
        std::function<bool()> is_mixed{};

        [[nodiscard]] bool differs() const {
            return is_mixed && is_mixed();
        }
    };

    inline constexpr const char* MIXED = "\u2014";

    template<typename T>
    Binding<T> on_all(std::vector<Binding<T>> all) {
        if (all.size() == 1)
            return std::move(all.front());
        const auto bindings = std::make_shared<const std::vector<Binding<T>>>(std::move(all));
        return {.get = bindings->front().get,
                .set =
                    [bindings](const T& value) {
                        for (const auto& one : *bindings)
                            one.set(value);
                    },
                .is_mixed =
                    [bindings] {
                        const T first = bindings->front().get();
                        return std::ranges::any_of(*bindings | std::views::drop(1),
                                                   [&first](const auto& one) { return !(one.get() == first); });
                    }};
    }

    [[nodiscard]] inline std::function<std::string()> name_on_all(const Binding<std::string>& name) {
        return [name] { return name.differs() ? MIXED : name.get(); };
    }

    class Field {
      public:
        virtual ~Field() = default;

        Field(const Field&) = delete;
        Field& operator=(const Field&) = delete;

        virtual void refresh() = 0;

      protected:
        Field() = default;
    };

    struct NumberStyle {
        f32 step{0.1f};
        f32 min{0.0f};
        f32 max{0.0f};
        int decimals{2};
        std::string unit{};
        std::string axis{};
    };

    class NumberField final : public Field {
      public:
        NumberField(Rml::Element& parent, Binding<f32> binding, const NumberStyle& style, Edit edit);

        void refresh() override;

      private:
        Binding<f32> m_binding;
        Edit m_edit;
        Rml::Element& m_root;
        std::optional<f32> m_shown;
        bool m_is_mixed{false};
    };

    class SwitchField final : public Field {
      public:
        SwitchField(Rml::Element& parent, Binding<bool> binding, Edit edit);

        void refresh() override;

      private:
        Binding<bool> m_binding;
        Edit m_edit;
        Rml::Element& m_root;
    };

    class TextField final : public Field {
      public:
        TextField(Rml::Element& parent, Binding<std::string> binding, Edit edit);

        void refresh() override;

      private:
        void apply();

        Binding<std::string> m_binding;
        Edit m_edit;
        Rml::Element& m_input;
        std::optional<std::string> m_shown;
        bool m_is_mixed{false};
        bool m_is_focused{false};
    };

    class ChoiceField final : public Field {
      public:
        ChoiceField(Rml::Element& parent, Popups& popups, std::vector<std::string> options, Binding<int> binding,
                    Edit edit);

        void refresh() override;

      private:
        void open(Popups& popups);

        Binding<int> m_binding;
        Edit m_edit;
        std::vector<std::string> m_options;
        Rml::Element& m_root;
        Rml::Element& m_label;
        std::optional<int> m_shown;
        bool m_is_mixed{false};
    };

    class ColorField final : public Field {
      public:
        ColorField(Rml::Element& parent, ColorPicker& picker, Binding<Vector4> binding, bool has_alpha, Edit edit);

        void refresh() override;

      private:
        Binding<Vector4> m_binding;
        Rml::Element& m_root;
        Rml::Element& m_paint;
        Rml::Element& m_code;
        std::optional<Vector4> m_shown;
        bool m_is_mixed{false};
    };

    class AssetField final : public Field {
      public:
        AssetField(Rml::Element& parent, SlotHelper* helper, const std::string& icon, std::function<std::string()> name,
                   Slot slot);
        ~AssetField() override;

        void refresh() override;

      private:
        void listen();
        void add_helper();

        SlotHelper* m_helper;
        std::function<std::string()> m_name;
        Slot m_slot;
        bool m_is_aiming{false};
        Rml::Element& m_root;
        Rml::Element& m_label;
        std::optional<std::string> m_shown;
    };

    class ButtonField final : public Field {
      public:
        ButtonField(Rml::Element& parent, const std::string& label, std::function<void()> action);

        void refresh() override {}
    };
} // namespace star::editor
