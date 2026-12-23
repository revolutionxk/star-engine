#include "presence.hpp"

#include <algorithm>
#include <set>
#include <utility>

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/ElementText.h>
#include <RmlUi/Core/SystemInterface.h>

namespace star::ui {
    constexpr const char* INTRO = "intro";
    constexpr const char* OUTRO = "outro";
    constexpr double LONGEST_OUTRO = 10.0;

    static Presence* s_current{nullptr};

    static void take_away(Rml::Element& element) {
        if (auto* parent = element.GetParentNode())
            parent->RemoveChild(&element);
    }

    Presence::Presence() {
        s_current = this;
    }

    Presence::~Presence() {
        s_current = nullptr;
    }

    Presence* Presence::current() noexcept {
        return s_current;
    }

    void Presence::read(const std::string_view style) {
        m_has_intros |= style.contains(":intro");
        m_has_outros |= style.contains(":outro");
    }

    void Presence::remove(Rml::Element& element) {
        if (!m_has_outros || !element.GetContext() || rmlui_dynamic_cast<Rml::ElementText*>(&element)) {
            take_away(element);
            return;
        }
        if (std::ranges::contains(m_leaving, &element, &Leaving::element))
            return;
        element.SetPseudoClass(OUTRO, true);
        element.SetProperty(Rml::PropertyId::PointerEvents, Rml::Property{Rml::Style::PointerEvents::None});
        m_leaving.push_back({&element, Rml::GetSystemInterface()->GetElapsedTime() + LONGEST_OUTRO});
    }

    void Presence::update() {
        std::erase_if(m_entering, [](Rml::Element* element) {
            if (!element->GetContext())
                return false;
            element->SetPseudoClass(INTRO, false);
            return true;
        });

        const double now = Rml::GetSystemInterface()->GetElapsedTime();
        std::vector<Rml::Element*> gone;
        std::set<Rml::Context*> changed;
        for (const auto& leaving : m_leaving)
            if (!leaving.element->IsAnimating() || now > leaving.deadline) {
                gone.push_back(leaving.element);
                changed.insert(leaving.element->GetContext());
            }
        for (auto* element : gone)
            take_away(*element);
        for (auto* context : changed)
            if (context)
                context->Update();
    }

    void Presence::OnElementCreate(Rml::Element* element) {
        if (!m_has_intros)
            return;
        element->SetPseudoClass(INTRO, true);
        m_entering.push_back(element);
    }

    void Presence::OnElementDestroy(Rml::Element* element) {
        std::erase(m_entering, element);
        std::erase_if(m_leaving, [element](const Leaving& leaving) { return leaving.element == element; });
    }
} // namespace star::ui
