#include "popups.hpp"

#include <algorithm>
#include <cmath>
#include <ranges>

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Input.h>

#include "star/platform/system.hpp"
#include "star/platform/window.hpp"
#include "star/ui/canvas.hpp"

namespace star::editor {
    static std::string pixels(const f32 value) {
        return std::to_string(static_cast<int>(std::ceil(value))) + "px";
    }

    static void widen_to_entries(Rml::Element& menu) {
        menu.SetClass("measured", true);
        menu.GetContext()->Update();
        f32 widest = 0.0f;
        for (int i = 0; i < menu.GetNumChildren(); ++i)
            if (auto* last = menu.GetChild(i)->GetLastChild())
                widest = std::max(widest, ui::origin_of(*last).x + ui::size_of(*last).x - ui::origin_of(menu).x);
        constexpr f32 RIGHT_PADDING = 15.0f;
        menu.SetProperty("width", pixels(widest + RIGHT_PADDING * ui::scale_of(menu)));
    }

    std::vector<MenuItem> Popups::with_icon_files(std::vector<MenuItem> items) {
        static const auto folder = platform::base_path() / "assets/icons/lucide";
        for (auto& item : items) {
            if (!item.icon.empty())
                item.icon = (folder / (item.icon + ".svg")).string();
            item.items = with_icon_files(std::move(item.items));
        }
        return items;
    }

    Rml::Element* Popups::add_shade(const std::string& classes) {
        auto& shade = ui::append(*m_root, "div", classes);
        ui::on(shade, "mousedown", [this, depth = m_open.size()](Rml::Event&) {
            if (depth < m_open.size() && m_open[depth].can_dismiss)
                close_above(depth);
        });
        return &shade;
    }

    void Popups::close_on_escape(Rml::Element& body) {
        ui::on(body, "keydown", [this](Rml::Event& event) {
            m_wants_to_close |= event.GetParameter("key_identifier", 0) == Rml::Input::KI_ESCAPE;
        });
    }

    Rml::Element& Popups::open_view(const std::string& name, const Vector2& at, Closed closed) {
        auto* shade = add_shade("shade");
        auto& body = ui::append_view(*m_root, "popup " + name, name, "editor/popups/" + name + ".rml");
        m_open.push_back({.shade = shade, .body = &body, .closed = std::move(closed)});
        close_on_escape(body);
        place(body, at);
        return body;
    }

    Rml::Element& Popups::open_sheet(const std::string& name, const bool can_dismiss, Closed closed) {
        auto* shade = add_shade("shade dark");
        auto& body = ui::append_view(*m_root, "sheet", name, "editor/popups/" + name + ".rml");
        body.SetId(name);
        m_open.push_back({.shade = shade, .body = &body, .closed = std::move(closed), .can_dismiss = can_dismiss});
        close_on_escape(body);
        return body;
    }

    void Popups::open_menu(const Vector2& at, const std::vector<MenuItem>& items, Closed closed) {
        const auto screen = m_canvas.screen_at(at);
        if (screen.window->has_system_menus()) {
            screen.window->show_menu(with_icon_files(items), screen.to_window(at), std::move(closed));
            return;
        }
        auto* shade = add_shade("shade");
        auto& menu = ui::append(*m_root, "div", "popup");
        m_open.push_back({.shade = shade, .body = &menu, .closed = std::move(closed)});
        fill_menu(menu, items, m_open.size());
        widen_to_entries(menu);
        place(menu, at);
    }

    void Popups::fill_menu(Rml::Element& menu, const std::vector<MenuItem>& items, const std::size_t depth) {
        const bool has_marks = std::ranges::any_of(items, &MenuItem::checked);
        for (const auto& item : items) {
            if (item.label.empty()) {
                ui::append(menu, "div", "entry-gap");
                continue;
            }

            auto& entry = ui::append(menu, "div", item.enabled ? "entry" : "entry off");
            if (!item.icon.empty())
                ui::append(entry, "svg").SetAttribute("src", "/icons/" + item.icon + ".svg");
            else if (item.checked)
                ui::append(entry, "svg", "mark").SetAttribute("src", "/icons/check.svg");
            else if (has_marks)
                ui::append(entry, "div", "mark");
            ui::append(entry, "div", "label", item.label);
            if (const auto keys = platform::describe(item.shortcut); !keys.empty())
                ui::append(entry, "div", "keys", keys);

            if (item.items.empty()) {
                ui::on(entry, "mouseover", [this, depth](Rml::Event&) { close_above(depth); });
                ui::on(entry, "click", [this, action = item.action](Rml::Event&) {
                    close_all();
                    if (action)
                        action();
                });
                continue;
            }

            ui::append(entry, "svg", "more").SetAttribute("src", "/icons/chevron-right.svg");
            ui::on(entry, "mouseover", [this, &entry, depth, children = item.items](Rml::Event&) {
                if (entry.IsClassSet("open"))
                    return;
                close_above(depth);
                entry.SetClass("open", true);
                auto& child = ui::append(*m_root, "div", "popup");
                m_open.push_back({.body = &child, .closed = [&entry] { entry.SetClass("open", false); }});
                fill_menu(child, children, depth + 1);
                widen_to_entries(child);
                const auto origin = ui::origin_of(entry);
                place(child, {origin.x + ui::size_of(entry).x, origin.y - 5.0f * ui::scale_of(entry)});
            });
        }
    }

    void Popups::place(Rml::Element& popup, const Vector2& at) const {
        popup.GetContext()->Update();
        const auto size = ui::size_of(popup);
        const auto screen = m_canvas.screen_at(at);
        const f32 margin = 6.0f * ui::scale_of(popup);
        const auto last = screen.origin + screen.size - size - Vector2{margin, margin};
        popup.SetProperty("left", pixels(std::max(std::min(at.x, last.x), screen.origin.x + margin)));
        popup.SetProperty("top", pixels(std::max(std::min(at.y, last.y), screen.origin.y + margin)));
        popup.SetClass("measured", false);
    }

    void Popups::close_above(const std::size_t depth) {
        while (m_open.size() > depth) {
            auto popup = std::move(m_open.back());
            m_open.pop_back();
            for (auto* element : {popup.body, popup.shade}) {
                if (!element)
                    continue;
                element->SetProperty("display", "none");
                m_leaving.push_back(element);
            }
            if (popup.closed)
                popup.closed();
        }
    }

    void Popups::close_top() {
        if (!m_open.empty())
            close_above(m_open.size() - 1);
    }

    void Popups::update() {
        if (std::exchange(m_wants_to_close, false) && can_dismiss_top())
            close_top();
        for (auto* element : m_leaving)
            m_root->RemoveChild(element);
        m_leaving.clear();

        const auto window = m_root->GetContext()->GetDimensions();
        for (const auto& popup : m_open) {
            if (!popup.body->IsClassSet("sheet"))
                continue;
            const auto size = ui::size_of(*popup.body);
            popup.body->SetProperty("left", pixels((static_cast<f32>(window.x) - size.x) * 0.5f));
            const auto height = static_cast<f32>(window.y);
            popup.body->SetProperty(
                "top", pixels(popup.body->GetId() == "palette" ? height * 0.14f : (height - size.y) * 0.5f));
        }
    }
} // namespace star::editor
