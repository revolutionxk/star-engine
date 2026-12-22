#include "ui_functions.hpp"

#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/ElementText.h>
#include <RmlUi/Core/Elements/ElementFormControlSelect.h>
#include <RmlUi/Core/EventListener.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/FileInterface.h>
#include <RmlUi/Core/Input.h>
#include <RmlUi/Core/StyleSheetContainer.h>
#include <spdlog/fmt/fmt.h>

#include "star/core/logger.hpp"
#include "star/ui/canvas.hpp"

namespace star::scripting {
    constexpr const char* EMPTY_SCREEN = "<rml><head/><body/></rml>";
    constexpr const char* ENGINE_STYLES[] = {"engine/themes.rcss", "engine/controls.rcss"};

    struct WaitingEvent {
        u64 body{0};
        u64 element{0};
        std::string name;
        std::string value;
        std::string key;
        Vector2 mouse;
        i32 button{0};
        i32 modifiers{0};
    };

    static ui::Canvas* s_canvas{nullptr};
    static std::unordered_map<u64, Rml::ElementPtr> s_loose;
    static std::unordered_map<u64, std::vector<std::string>> s_styles;
    static std::vector<WaitingEvent> s_events;
    static bool s_is_drawing{false};

    class Drawing {
      public:
        Drawing() : m_was_drawing(std::exchange(s_is_drawing, true)) {}

        ~Drawing() {
            s_is_drawing = m_was_drawing;
        }

        Drawing(const Drawing&) = delete;
        Drawing& operator=(const Drawing&) = delete;

      private:
        bool m_was_drawing;
    };

    static Rml::Element* element_of(const u64 handle) {
        return reinterpret_cast<Rml::Element*>(handle);
    }

    static Rml::ElementDocument* document_of(const u64 body) {
        return static_cast<Rml::ElementDocument*>(element_of(body));
    }

    static u64 keep(Rml::ElementPtr element) {
        const auto handle = reinterpret_cast<u64>(element.get());
        s_loose[handle] = std::move(element);
        return handle;
    }

    static std::string name_of_key(const int key) {
        using namespace Rml::Input;
        if (key >= KI_A && key <= KI_Z)
            return {static_cast<char>('a' + key - KI_A)};
        if (key >= KI_0 && key <= KI_9)
            return {static_cast<char>('0' + key - KI_0)};
        switch (key) {
            case KI_RETURN:
            case KI_NUMPADENTER:
                return "Enter";
            case KI_ESCAPE:
                return "Escape";
            case KI_TAB:
                return "Tab";
            case KI_SPACE:
                return " ";
            case KI_BACK:
                return "Backspace";
            case KI_DELETE:
                return "Delete";
            case KI_LEFT:
                return "ArrowLeft";
            case KI_RIGHT:
                return "ArrowRight";
            case KI_UP:
                return "ArrowUp";
            case KI_DOWN:
                return "ArrowDown";
            default:
                return "Unidentified";
        }
    }

    static bool is_within(const Rml::Element* element, const Rml::Element* owner) {
        while (element && element != owner)
            element = element->GetParentNode();
        return element != nullptr;
    }

    static bool is_mouse_event(const std::string_view name) {
        return name == "click" || name == "dblclick" || name.starts_with("mouse") || name.starts_with("drag");
    }

    static std::string type_of(const Rml::Element& input) {
        return input.GetTagName() == "input" ? input.GetAttribute<Rml::String>("type", "text") : input.GetTagName();
    }

    static bool is_text_field(const Rml::Element& input) {
        const auto type = type_of(input);
        return type == "text" || type == "password" || type == "textarea";
    }

    static std::string value_in(const Rml::Event& event) {
        const auto& parameters = event.GetParameters();
        if (type_of(*event.GetTargetElement()) == "checkbox")
            return event.GetParameter("checked", false) ? "true" : "false";
        const auto value = parameters.find("value");
        if (value == parameters.end())
            return {};
        return value->second.GetType() == Rml::Variant::FLOAT ? fmt::format("{}", value->second.Get<float>())
                                                              : value->second.Get<Rml::String>();
    }

    class ScreenListener final : public Rml::EventListener {
      public:
        ScreenListener(const u64 body, const u64 element, std::string name)
            : m_name(std::move(name)), m_body(body), m_element(element) {}

        void ProcessEvent(Rml::Event& event) override {
            if (s_is_drawing || is_stopped(event))
                return;
            if (event == Rml::EventId::Change || m_name == "change")
                tell_change(event);
            else
                tell(event, {});
        }

        void OnAttach(Rml::Element*) override {
            ++m_uses;
        }

        void OnDetach(Rml::Element*) override {
            if (--m_uses == 0)
                delete this;
        }

      private:
        [[nodiscard]] bool is_stopped(const Rml::Event& event) const {
            const auto stop = "stop-" + event.GetType();
            for (const auto* element = event.GetTargetElement(); element && element != element_of(m_element);
                 element = element->GetParentNode())
                if (element->HasAttribute(stop))
                    return true;
            return false;
        }

        void tell_change(const Rml::Event& event) {
            const auto& input = *event.GetTargetElement();
            if (m_name == "input" || !is_text_field(input)) {
                if (event == Rml::EventId::Change &&
                    (type_of(input) != "radio" || event.GetParameter("checked", false)))
                    tell(event, value_in(event));
                return;
            }
            if (event == Rml::EventId::Change && !event.GetParameter("linebreak", false))
                m_has_typed = true;
            else if (std::exchange(m_has_typed, false))
                tell(event, input.GetAttribute<Rml::String>("value", {}));
        }

        void tell(const Rml::Event& event, std::string value) const {
            const auto pressed = [&event](const char* key, const i32 bit) {
                return event.GetParameter(key, 0) != 0 ? bit : 0;
            };
            s_events.push_back({.body = m_body,
                                .element = m_element,
                                .name = m_name,
                                .value = std::move(value),
                                .key = name_of_key(event.GetParameter("key_identifier", 0)),
                                .mouse = {event.GetParameter("mouse_x", 0.0f), event.GetParameter("mouse_y", 0.0f)},
                                .button = event.GetParameter("button", 0),
                                .modifiers = pressed("shift_key", 1) | pressed("ctrl_key", 2) | pressed("alt_key", 4)});
        }

        std::string m_name;
        u64 m_body;
        u64 m_element;
        i32 m_uses{0};
        bool m_has_typed{false};
    };

    static void forget_events_in(const u64 owner) {
        for (auto& event : s_events)
            if (event.element != 0 && is_within(element_of(event.element), element_of(owner)))
                event.element = 0;
    }

    static void add_style(Rml::ElementDocument& document, const std::string& file) {
        std::string source;
        if (!Rml::GetFileInterface()->LoadFile(file, source))
            return;
        const auto style = Rml::Factory::InstanceStyleSheetFile(file);
        const auto* current = document.GetStyleSheetContainer();
        if (!style)
            STAR_LOG_ERROR(LogCategory::Ui, "The style '{}' is damaged", file);
        else
            document.SetStyleSheetContainer(current ? current->CombineStyleSheetContainer(*style) : style);
    }

    static void insert_option(Rml::ElementFormControlSelect& select, Rml::ElementPtr option, const u64 before) {
        i32 place = 0;
        while (place < select.GetNumOptions() && select.GetOption(place) != element_of(before))
            ++place;
        select.Add(std::move(option), place);
        if (select.GetSelection() < 0)
            select.SetSelection(0);
    }

    void show_screens_on(ui::Canvas* canvas) {
        s_canvas = canvas;
        s_events.clear();
        s_loose.clear();
        s_styles.clear();
    }

    void read_screen_styles_again() {
        if (!s_canvas)
            return;
        Rml::Factory::ClearStyleSheetCache();
        for (const auto& [body, files] : s_styles) {
            document_of(body)->SetStyleSheetContainer(nullptr);
            for (const auto& file : files)
                add_style(*document_of(body), file);
        }
    }

    void tell_screens(TellScreen* tell) {
        const auto count = static_cast<std::ptrdiff_t>(s_events.size());
        for (std::ptrdiff_t i = 0; i < count; ++i) {
            if (s_events[i].element == 0)
                continue;
            const auto event = s_events[i];
            const ScreenEvent told{event.body,        event.element, event.name.c_str(), event.value.c_str(),
                                   event.key.c_str(), event.mouse,   event.button,       event.modifiers};
            tell(&told);
        }
        s_events.erase(s_events.begin(), s_events.begin() + count);
    }

    u64 ui_open() {
        if (!s_canvas)
            return 0;
        auto* document = s_canvas->context().LoadDocumentFromMemory(EMPTY_SCREEN, "Code/");
        const auto body = reinterpret_cast<u64>(static_cast<Rml::Element*>(document));
        for (const auto* file : ENGINE_STYLES)
            ui_add_style(body, file);
        document->Show(Rml::ModalFlag::None, Rml::FocusFlag::None);
        return body;
    }

    void ui_close(const u64 body) {
        if (body == 0)
            return;
        const Drawing drawing;
        forget_events_in(body);
        s_styles.erase(body);
        document_of(body)->Close();
    }

    void ui_show(const u64 body, const u8 is_visible) {
        if (body == 0)
            return;
        if (is_visible)
            document_of(body)->Show(Rml::ModalFlag::None, Rml::FocusFlag::None);
        else
            document_of(body)->Hide();
    }

    void ui_add_style(const u64 body, const char* file) {
        if (body == 0)
            return;
        s_styles[body].emplace_back(file);
        add_style(*document_of(body), file);
    }

    u64 ui_element(const u64 body, const char* tag) {
        return body != 0 ? keep(document_of(body)->CreateElement(tag)) : 0;
    }

    u64 ui_text(const u64 body, const char* text) {
        return body != 0 ? keep(document_of(body)->CreateTextNode(text)) : 0;
    }

    void ui_set_text(const u64 element, const char* text) {
        if (auto* node = rmlui_dynamic_cast<Rml::ElementText*>(element_of(element)))
            node->SetText(text);
    }

    i32 ui_markup(const u64 body, const char* markup, u64* elements, const i32 capacity) {
        if (body == 0)
            return 0;
        const auto holder = document_of(body)->CreateElement("div");
        holder->SetInnerRML(markup);
        i32 count = 0;
        while (auto* child = holder->GetFirstChild()) {
            auto taken = holder->RemoveChild(child);
            if (count < capacity)
                elements[count++] = keep(std::move(taken));
        }
        return count;
    }

    void ui_insert(const u64 parent, const u64 element, const u64 before) {
        if (parent == 0 || element == 0)
            return;
        auto* place = element_of(parent);
        auto* owner = element_of(element)->GetParentNode();
        if (owner == place && element_of(element)->GetNextSibling() == element_of(before))
            return;

        const Drawing drawing;
        auto* focus = s_canvas->context().GetFocusElement();
        const bool has_focus = owner && is_within(focus, element_of(element));
        Rml::ElementPtr moved;
        if (auto loose = s_loose.extract(element))
            moved = std::move(loose.mapped());
        else if (owner)
            moved = owner->RemoveChild(element_of(element));
        if (!moved)
            return;
        if (auto* select = rmlui_dynamic_cast<Rml::ElementFormControlSelect*>(place))
            insert_option(*select, std::move(moved), before);
        else if (before != 0)
            place->InsertBefore(std::move(moved), element_of(before));
        else
            place->AppendChild(std::move(moved));
        if (has_focus)
            focus->Focus();
    }

    void ui_remove(const u64 element) {
        if (element == 0)
            return;
        const Drawing drawing;
        forget_events_in(element);
        if (s_loose.erase(element) > 0)
            return;
        if (auto* owner = element_of(element)->GetParentNode())
            owner->RemoveChild(element_of(element));
    }

    void ui_set_attribute(const u64 element, const char* name, const char* value) {
        if (element == 0)
            return;
        const Drawing drawing;
        auto& target = *element_of(element);
        if (value)
            target.SetAttribute(name, Rml::String{value});
        else
            target.RemoveAttribute(name);
        if (target.GetTagName() == "input" && std::string_view{name} == "class")
            target.SetClass(type_of(target), true);
    }

    void ui_listen(const u64 body, const u64 element, const char* event) {
        if (element == 0)
            return;
        const std::string name{event};
        auto* listener = new ScreenListener{body, element, name};
        element_of(element)->AddEventListener(name == "input" ? "change" : name, listener);
        if (name == "change")
            element_of(element)->AddEventListener("blur", listener);
        if (is_mouse_event(name))
            element_of(element)->SetPseudoClass("listening", true);
    }
} // namespace star::scripting
