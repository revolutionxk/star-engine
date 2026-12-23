#include "dock.hpp"

#include <algorithm>
#include <array>
#include <ranges>
#include <utility>

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/ElementUtilities.h>
#include <RmlUi/Core/ID.h>
#include <RmlUi/Core/Property.h>

#include "layouts.hpp"
#include "popups.hpp"
#include "star/core/logger.hpp"
#include "star/core/text.hpp"
#include "star/ui/canvas.hpp"
#include "star/ui/dom.hpp"
#include "star/ui/ui.hpp"

namespace star::editor {
    constexpr f32 SPEED = 17.0f;
    constexpr f32 CARRY_SPEED = 42.0f;
    constexpr f32 LIFT_DISTANCE = 5.0f;
    constexpr f32 BAR_HOLD = 14.0f;
    constexpr f32 BAR_PADDING = 5.0f;
    constexpr f32 TAB_HEIGHT = 24.0f;
    constexpr f32 TAB_PADDING = 47.0f;
    constexpr f32 SMALLEST_TAB = 36.0f;
    constexpr f32 BADGE_WIDTH = 24.0f;
    constexpr Rect USUAL_AREA{{}, {1500.0f, 850.0f}};
    constexpr Rect WINDOW_MARGIN{{7.0f, 3.0f}, {14.0f, 10.0f}};
    constexpr Vector2 SMALLEST_WINDOW{280.0f, 220.0f};
    constexpr Vector2 LARGEST_NEW_WINDOW{1000.0f, 760.0f};
    constexpr f32 CLOSER_WIDTH = 34.0f;
    constexpr f32 CARRIED_OPACITY = 0.9f;

    struct SideName {
        Side side;
        const char* id;
        const char* label;
    };

    constexpr std::array SIDES{
        SideName{Side::Left, "left", "Left edge"},
        SideName{Side::Right, "right", "Right edge"},
        SideName{Side::Top, "top", "Top edge"},
        SideName{Side::Bottom, "bottom", "Bottom edge"},
    };

    static std::string model_name(const Panel& panel) {
        return lowercase(panel.title());
    }

    static std::vector<f32> fit(std::vector<f32> widths, f32 room) {
        std::vector<std::size_t> order(widths.size());
        std::ranges::iota(order, std::size_t{0});
        std::ranges::sort(order, {}, [&widths](const std::size_t i) { return widths[i]; });
        for (std::size_t done = 0; done < order.size(); ++done) {
            auto& width = widths[order[done]];
            width = std::max(std::min(width, room / static_cast<f32>(order.size() - done)), SMALLEST_TAB);
            room -= width;
        }
        return widths;
    }

    Dock::Dock(ui::Ui& ui, ui::Canvas& canvas, Popups& popups) : m_ui(ui), m_canvas(canvas), m_popups(popups) {
        m_surfaces.push_back(std::make_unique<Surface>(new_tree()));
    }

    DockTree Dock::new_tree() const {
        return DockTree{[this](const std::string& title) {
            const auto* found = find_entry(title);
            return found && found->panel->is_see_through();
        }};
    }

    const Dock::Entry* Dock::find_entry(const std::string& title) const {
        const auto it = std::ranges::find(m_entries, title, [](const auto& entry) { return entry->panel->title(); });
        return it != m_entries.end() ? it->get() : nullptr;
    }

    Dock::Entry& Dock::entry(const std::string& title) {
        return const_cast<Entry&>(*find_entry(title));
    }

    Dock::Surface* Dock::surface_of(const std::string& title) const {
        const auto it =
            std::ranges::find_if(m_surfaces, [&title](const auto& surface) { return surface->tree.find(title); });
        return it != m_surfaces.end() ? it->get() : nullptr;
    }

    Dock::Surface* Dock::surface_of(const u64 node) const {
        const auto it =
            std::ranges::find_if(m_surfaces, [node](const auto& surface) { return surface->tree.find(node); });
        return it != m_surfaces.end() ? it->get() : nullptr;
    }

    DockTree::Node* Dock::leaf_of(const std::string& title) const {
        const auto* surface = surface_of(title);
        return surface ? surface->tree.find(title) : nullptr;
    }

    void Dock::insert(std::unique_ptr<Panel> panel) {
        auto& added = *m_entries.emplace_back(std::make_unique<Entry>());
        added.panel = std::move(panel);
        added.panel->show_in(m_canvas.create_model(model_name(*added.panel)));
    }

    void Dock::attach(Rml::ElementDocument& shell, Rml::ElementDocument& overlay) {
        m_shell = &shell;
        m_overlay = &overlay;
        m_mark = overlay.GetElementById("drop-mark");
        auto& tabs = *overlay.GetElementById("tabs");
        for (const auto& owned : m_entries) {
            auto& added = *owned;
            const auto& title = added.panel->title();
            added.tab = &ui::append(tabs, "div", "tab");
            ui::append(*added.tab, "svg").SetAttribute("src", "/icons/" + added.panel->icon() + ".svg");
            ui::append(*added.tab, "div", "label", title);
            added.badge = &ui::append(*added.tab, "div", "alerts");
            ui::on(*added.tab, "mousedown", [this, title](Rml::Event& event) { press_tab(event, title); });
            ui::on(*added.tab, "dblclick", [this, title](Rml::Event&) { toggle_maximized(leaf_of(title)->id); });
            listen_to_drag(*added.tab, [title] { return std::vector{title}; });
            mount(added);
        }
    }

    void Dock::mount(Entry& mounted) {
        if (auto* old = std::exchange(mounted.body, nullptr))
            old->Close();
        const auto body = m_canvas.open_another("editor/panel.rml");
        if (!body) {
            STAR_LOG_ERROR(LogCategory::Editor, "{}", describe(body.error()));
            return;
        }
        const auto& panel = *mounted.panel;
        mounted.body = *body;
        mounted.body->SetClass("clear", panel.is_see_through());
        mounted.body->Show(Rml::ModalFlag::None, Rml::FocusFlag::None);
        mounted.panel->attach(
            ui::append_view(*mounted.body, "view", model_name(panel), "editor/panels/" + panel.view() + ".rml"));
    }

    void Dock::reload() {
        for (const auto& mounted : m_entries)
            mount(*mounted);
        m_is_new = true;
    }

    void Dock::press_tab(Rml::Event& event, const std::string& title) {
        const int button = event.GetParameter("button", 0);
        if (button == ui::MIDDLE_BUTTON) {
            close(title);
            return;
        }
        leaf_of(title)->active = title;
        if (button == ui::RIGHT_BUTTON)
            open_menu(event, title);
    }

    void Dock::open_menu(Rml::Event& event, const std::string& title) {
        const auto& surface = *surface_of(title);
        const auto& leaf = *surface.tree.find(title);
        std::vector<MenuItem> items{
            {.label = surface.maximized ? "Restore" : "Maximize",
             .action = [this, id = leaf.id] { toggle_maximized(id); },
             .icon = "maximize-2"},
        };
        if (surface.window)
            items.push_back({.label = "Move to the main window",
                             .action = [this, title] { bring_back(title); },
                             .icon = "panels-top-left"});
        else if (can_float())
            items.push_back(
                {.label = "Move to a new window", .action = [this, title] { float_out(title); }, .icon = "app-window"});

        std::vector<MenuItem> edges;
        for (const auto& [side, id, label] : SIDES)
            edges.push_back({.label = label, .action = [this, title, side = side] {
                                 auto& tree = surface_of(title)->tree;
                                 drop(tree, {.side = side}, {title}, tree.find(title)->rect.size);
                             }});
        items.push_back({.label = "Move to an edge", .icon = "move", .items = std::move(edges)});
        items.emplace_back();
        items.push_back({.label = "Close", .action = [this, title] { close(title); }, .icon = "x"});
        if (leaf.tabs.size() > 1)
            items.push_back({.label = "Close the others", .action = [this, title] {
                                 for (const auto& other : std::vector{leaf_of(title)->tabs})
                                     if (other != title)
                                         close(other);
                             }});
        m_popups.open_menu(ui::mouse_of(event), items);
    }

    void Dock::listen_to_drag(Rml::Element& handle, std::function<std::vector<std::string>()> tabs) {
        ui::on(handle, "dragstart",
               [this, tabs = std::move(tabs)](Rml::Event& event) { grab(tabs(), point_of(event)); });
        ui::on(handle, "drag", [this](Rml::Event& event) {
            if (!m_drag)
                return;
            m_drag->mouse = point_of(event);
            m_drag->desktop = to_desktop(*m_drag->home, m_drag->mouse);
        });
        ui::on(handle, "dragend", [this](Rml::Event&) { release(); });
    }

    void Dock::grab(std::vector<std::string> tabs, const Vector2& mouse) {
        auto& home = *surface_of(tabs.front());
        const auto& leaf = *home.tree.find(tabs.front());
        const auto grip = mouse - entry(tabs.front()).tab_place.shown.position;
        const auto active = std::ranges::contains(tabs, leaf.active) ? leaf.active : tabs.front();
        m_drag = Drag{.tabs = std::move(tabs),
                      .active = active,
                      .home = &home,
                      .pressed = mouse,
                      .mouse = mouse,
                      .desktop = to_desktop(home, mouse),
                      .grip = grip,
                      .size = leaf.rect.size};
    }

    void Dock::cancel_drag() {
        auto drag = std::exchange(m_drag, std::nullopt);
        if (!drag || !drag->carried_window)
            return;
        auto& window = drag->carried_window->window->window();
        if (drag->tree_before) {
            drag->home->tree = std::move(*drag->tree_before);
            drag->carried_window->tree = new_tree();
        } else {
            window.set_position(drag->window_home);
            window.set_opacity(1.0f);
        }
    }

    void Dock::release() {
        const auto drag = std::exchange(m_drag, std::nullopt);
        if (!drag || !drag->is_lifted)
            return;
        if (!drag->over) {
            if (drag->carried_window) {
                drag->carried_window->window->window().set_opacity(1.0f);
                drag->carried_window->window->window().focus();
            }
            return;
        }

        auto& from = *surface_of(drag->tabs.front());
        auto& to = *drag->over;
        if (drag->place->side)
            m_landing = Landing{drag->tabs.front(), m_mark_place.shown};
        if (&from != &to)
            for (const auto& tab : drag->tabs)
                from.tree.remove(tab);
        drop(to.tree, *drag->place, drag->tabs, drag->size);
        to.tree.find(drag->active)->active = drag->active;
        if (&from != &to)
            screen_of(to).window->focus();
    }

    const DockTree::Node* Dock::bar_under(const Surface& surface, const Vector2& point) const {
        for (const auto* leaf : surface.tree.leaves()) {
            auto bar = leaf->bar();
            if (m_drag->is_in_bar && m_drag->place && m_drag->place->leaf == leaf->id) {
                bar.position.y -= BAR_HOLD;
                bar.size.y += 2.0f * BAR_HOLD;
            }
            if (!leaf->tabs.empty() && bar.contains(point))
                return leaf;
        }
        return nullptr;
    }

    void Dock::find_place() {
        if (!m_drag)
            return;
        auto& drag = *m_drag;
        if (!drag.is_lifted) {
            drag.is_lifted = drag.mouse.distance_to(drag.pressed) > LIFT_DISTANCE;
            if (!drag.is_lifted)
                return;
            drag.home->maximized = 0;
        }

        const bool carries_home =
            drag.home->window && !drag.carried_window && drag.home->tree.root().tabs.size() == drag.tabs.size();
        if (carries_home) {
            drag.carried_window = drag.home;
            drag.window_home = drag.home->window->window().position();
        }

        drag.over = m_floats_dragged ? nullptr : surface_under(drag.desktop, drag.carried_window);
        drag.is_in_bar &= drag.over != nullptr;
        if (drag.over) {
            drag.point = from_desktop(*drag.over, drag.desktop);
            find_place_on(*drag.over);
        } else {
            drag.place.reset();
            if (can_float())
                carry_window(drag.desktop);
        }
        if (drag.carried_window)
            drag.carried_window->window->window().set_opacity(drag.over ? 0.0f : CARRIED_OPACITY);
    }

    Dock::Surface* Dock::surface_under(const Vector2& desktop, const Surface* ignored) const {
        for (const auto& surface : m_surfaces | std::views::reverse)
            if (surface.get() != ignored && screen_of(*surface).contains(from_desktop(*surface, desktop) * m_scale))
                return surface.get();
        return nullptr;
    }

    Vector2 Dock::follow(const Vector2& pressed, const Vector2& mouse) const {
        const auto home = std::ranges::find_if(
            m_surfaces, [&](const auto& surface) { return screen_of(*surface).contains(pressed); });
        if (home == m_surfaces.end())
            return mouse;
        const auto desktop = to_desktop(**home, mouse / m_scale);
        const auto* under = surface_under(desktop);
        return under ? from_desktop(*under, desktop) * m_scale : mouse;
    }

    void Dock::find_place_on(Surface& surface) {
        auto& drag = *m_drag;
        const auto* bar = bar_under(surface, drag.point);
        drag.is_in_bar = bar != nullptr;
        if (!bar) {
            drag.place = drop_at(surface.tree, drag.point);
            return;
        }

        std::size_t index = 0;
        f32 at = bar->rect.position.x + BAR_PADDING;
        for (const auto& title : bar->tabs) {
            if (is_carried(title))
                continue;
            const f32 width = entry(title).tab_place.target.size.x;
            index += drag.point.x > at + width * 0.5f ? 1 : 0;
            at += width;
        }
        drag.place = DockDrop{.leaf = bar->id, .index = index};
    }

    void Dock::carry_window(const Vector2& desktop) {
        auto& drag = *m_drag;
        if (!drag.carried_window) {
            drag.tree_before = drag.home->tree.copy();
            auto& opened = open_window(desktop, drag.size, false);
            for (const auto& tab : drag.tabs) {
                drag.home->tree.remove(tab);
                opened.tree.insert(opened.tree.root(), tab, opened.tree.root().tabs.size());
            }
            opened.tree.root().active = drag.active;
            drag.carried_window = &opened;
        }
        auto& surface = *drag.carried_window;
        measure(surface);
        const Vector2 tab = surface.area.position + Vector2{surface.lead + BAR_PADDING, BAR_PADDING} + drag.grip;
        const auto corner = screen_of(surface).origin / m_scale;
        surface.window->window().set_position(desktop - (to_desktop(surface, tab) - to_desktop(surface, corner)));
    }

    bool Dock::is_carried(const std::string& title) const {
        return is_dragging() && m_drag->over && std::ranges::contains(m_drag->tabs, title);
    }

    bool Dock::can_float() const {
        return m_canvas.window().native_handle() != nullptr;
    }

    ui::Screen Dock::screen_of(const Surface& surface) const {
        return surface.window ? surface.window->screen() : m_canvas.screen_at({});
    }

    Vector2 Dock::to_desktop(const Surface& surface, const Vector2& point) const {
        const auto screen = screen_of(surface);
        return screen.window->position() + screen.to_window(point * m_scale) / screen.window->pixel_density();
    }

    Vector2 Dock::from_desktop(const Surface& surface, const Vector2& desktop) const {
        const auto screen = screen_of(surface);
        return screen.from_window((desktop - screen.window->position()) * screen.window->pixel_density()) / m_scale;
    }

    Dock::Surface& Dock::open_window(const Vector2& position, const Vector2& size, const bool takes_focus) {
        auto& surface = *m_surfaces.emplace_back(std::make_unique<Surface>(new_tree()));
        surface.window = std::make_unique<ui::SideWindow>(
            m_ui, m_canvas,
            platform::WindowConfiguration{
                .title = "Star Engine",
                .video_mode = {.size = {std::max(size.x, SMALLEST_WINDOW.x), std::max(size.y, SMALLEST_WINDOW.y)}},
                .title_bar = platform::TitleBar::Custom,
                .position = position,
                .takes_focus = takes_focus});
        auto& window = surface.window->window();
        window.set_drag_test([this, &surface](const Vector2& pixel) {
            return !m_popups.is_open() && is_title(surface, screen_of(surface).from_window(pixel));
        });
        window.set_on_top(m_are_on_top);
        if (!window.has_system_buttons()) {
            surface.closer = &ui::append(*m_overlay->GetElementById("tabs"), "div", "closer");
            ui::append(*surface.closer, "svg").SetAttribute("src", "/icons/x.svg");
            ui::on(*surface.closer, "click", [&window](Rml::Event&) { window.request_close(); });
        }
        measure(surface);
        return surface;
    }

    bool Dock::is_title(const Surface& surface, const Vector2& pixel) const {
        const auto* element = m_canvas.context().GetElementAtPoint({pixel.x, pixel.y});
        return element && element->IsClassSet("handle") && pixel.y / m_scale < surface.area.position.y + DockTree::BAR;
    }

    void Dock::close_empty_windows() {
        for (const auto& surface : m_surfaces | std::views::drop(1))
            if (!surface->window->window().is_open())
                for (const auto* leaf : surface->tree.leaves())
                    for (const auto& title : std::vector{leaf->tabs})
                        close(title);

        std::erase_if(m_surfaces, [this](const auto& surface) {
            const bool is_gone = surface->window && surface->tree.is_empty();
            if (is_gone && surface->closer)
                surface->closer->GetParentNode()->RemoveChild(surface->closer);
            return is_gone;
        });
    }

    void Dock::close_windows() {
        m_drag.reset();
        m_surfaces.resize(1);
    }

    void Dock::keep_windows_on_top() {
        bool is_active = m_canvas.window().is_focused();
        for (std::size_t i = 1; i < m_surfaces.size(); ++i) {
            if (!m_surfaces[i]->window->window().is_focused())
                continue;
            is_active = true;
            if (!m_drag)
                std::rotate(m_surfaces.begin() + static_cast<std::ptrdiff_t>(i),
                            m_surfaces.begin() + static_cast<std::ptrdiff_t>(i) + 1, m_surfaces.end());
            break;
        }
        if (is_active == m_are_on_top)
            return;
        m_are_on_top = is_active;
        for (const auto& surface : m_surfaces | std::views::drop(1))
            surface->window->window().set_on_top(is_active);
    }

    void Dock::float_out(const std::string& title) {
        auto& from = *surface_of(title);
        const auto rect = from.tree.find(title)->rect;
        auto& opened = open_window(to_desktop(from, rect.position), rect.size, true);
        from.tree.remove(title);
        opened.tree.insert(opened.tree.root(), title, 0);
    }

    void Dock::bring_back(const std::string& title) {
        surface_of(title)->tree.remove(title);
        put_on_main(title);
    }

    void Dock::put_on_main(const std::string& title) {
        auto& tree = main().tree;
        if (tree.put_back(title, entry(title).spot))
            return;
        for (const auto& layout : layouts()) {
            auto usual = new_tree();
            static_cast<void>(usual.load(layout.tree, [](const std::string&) { return true; }));
            usual.arrange(USUAL_AREA);
            const auto* place = usual.find(title);
            if (!place || !tree.put_back(title, usual.spot_of(title)))
                continue;
            auto& leaf = *tree.find(title);
            if (leaf.parent && place->parent && leaf.parent->is_row == place->parent->is_row)
                leaf.size = std::max(leaf.size, place->size);
            return;
        }
        tree.insert(*tree.leaves().back(), title, 0);
    }

    Vector2 Dock::point_of(const Rml::Event& event) const {
        return ui::mouse_of(event) / m_scale;
    }

    void Dock::put(Rml::Element& element, const Rect& rect) const {
        const auto pixel = [this](const f32 value) { return std::round(value * m_scale); };
        const auto set = [&element](const Rml::PropertyId id, const f32 value) {
            const auto* current = element.GetLocalProperty(id);
            if (!current || current->unit != Rml::Unit::PX || current->Get<f32>() != value)
                element.SetProperty(id, Rml::Property{value, Rml::Unit::PX});
        };
        const f32 left = pixel(rect.position.x);
        const f32 top = pixel(rect.position.y);
        set(Rml::PropertyId::Left, left);
        set(Rml::PropertyId::Top, top);
        set(Rml::PropertyId::Width, std::max(pixel(rect.right()) - left, 0.0f));
        set(Rml::PropertyId::Height, std::max(pixel(rect.bottom()) - top, 0.0f));
    }

    void Dock::measure() {
        m_scale = ui::scale_of(*m_shell->GetElementById("workspace"));
        for (const auto& surface : m_surfaces)
            measure(*surface);
        for (const auto& measured : m_entries) {
            measured->shown_alerts = measured->panel->alerts();
            measured->tab_width =
                static_cast<f32>(Rml::ElementUtilities::GetStringWidth(measured->tab, measured->panel->title())) /
                    m_scale +
                TAB_PADDING + (measured->shown_alerts > 0 ? BADGE_WIDTH : 0.0f);
        }
    }

    void Dock::measure(Surface& surface) {
        Rect area;
        if (surface.window) {
            const auto screen = surface.window->screen();
            const Rect whole = Rect{screen.origin, screen.size}.scaled(1.0f / m_scale);
            area = {whole.position + WINDOW_MARGIN.position, whole.size - WINDOW_MARGIN.size};
            const f32 buttons = screen.window->system_buttons_width() / screen.scale / m_scale;
            surface.lead = std::max(buttons - WINDOW_MARGIN.position.x, 0.0f);
            surface.trail = surface.closer ? CLOSER_WIDTH : 0.0f;
        } else {
            auto& space = *m_shell->GetElementById("workspace");
            area = Rect{ui::origin_of(space), ui::size_of(space)}.scaled(1.0f / m_scale);
        }
        surface.share = area != surface.area || m_pull ? 1.0f : m_share;
        surface.area = area;
        surface.tree.arrange(area);
    }

    Dock::Pane& Dock::pane_of(const Node& leaf) {
        auto [it, is_new] = m_panes.try_emplace(leaf.id);
        auto& pane = it->second;
        pane.is_used = true;
        if (!is_new)
            return pane;

        const auto id = leaf.id;
        pane.frame = &ui::append(*m_shell->GetElementById("frames"), "div", "pane");
        ui::append(*pane.frame, "div", "fill");
        auto& handle = ui::append(*pane.frame, "div", "handle");
        pane.pill = &ui::append(*pane.frame, "div", "pill");
        pane.rim = &ui::append(*m_overlay->GetElementById("rims"), "div", "rim");
        listen_to_drag(handle, [this, id] { return surface_of(id)->tree.find(id)->tabs; });
        ui::on(handle, "dblclick", [this, id](Rml::Event&) { toggle_maximized(id); });
        ui::on(handle, "mousedown", [this, id](Rml::Event& event) {
            if (event.GetParameter("button", 0) == ui::RIGHT_BUTTON)
                open_menu(event, surface_of(id)->tree.find(id)->active);
        });
        pane.place.target = leaf.rect;
        pane.place.jump();
        if (m_landing && std::ranges::contains(leaf.tabs, m_landing->tab))
            pane.place.shown = m_landing->rect;
        return pane;
    }

    void Dock::remove_unused_panes() {
        std::erase_if(m_panes, [](const auto& item) {
            const auto& pane = item.second;
            if (pane.is_used)
                return false;
            pane.frame->GetParentNode()->RemoveChild(pane.frame);
            pane.rim->GetParentNode()->RemoveChild(pane.rim);
            return true;
        });
    }

    void Dock::lay_out(Surface& surface) {
        if (surface.maximized != 0 && !surface.tree.find(surface.maximized))
            surface.maximized = 0;
        for (const auto* leaf : surface.tree.leaves())
            if (!leaf->tabs.empty())
                lay_out_pane(surface, *leaf);
        if (surface.closer) {
            const auto& area = surface.area;
            put(*surface.closer, {{area.right() - CLOSER_WIDTH, area.position.y}, {CLOSER_WIDTH, DockTree::BAR}});
        }
    }

    void Dock::lay_out_pane(const Surface& surface, const Node& leaf) {
        auto& pane = pane_of(leaf);
        const bool is_shown = !surface.is_hidden(leaf);
        pane.frame->SetClass("shown", is_shown);
        pane.rim->SetClass("shown", is_shown);
        pane.place.target = surface.place_of(leaf);
        pane.place.step(is_shown ? surface.share : 1.0f);

        auto& active = entry(leaf.active);
        pane.frame->SetClass("clear", active.panel->is_see_through());
        const auto& place = pane.place.shown;
        constexpr Vector2 GAP{DockTree::GAP, DockTree::GAP};
        put(*pane.frame, place);
        put(*pane.rim, {place.position - GAP, place.size + GAP * 2.0f});

        lay_out_tabs(surface, leaf);
        const auto& tab = active.tab_place.target;
        pane.pill->SetClass("shown", !is_carried(leaf.active));
        pane.pill_place.target = {tab.position - pane.place.target.position, tab.size};
        pane.pill_place.step(pane.pill_place.shown.size.x > 0.0f ? surface.share : 1.0f);
        put(*pane.pill, pane.pill_place.shown);

        constexpr Vector2 BAR{0.0f, DockTree::BAR};
        for (const auto& title : leaf.tabs) {
            auto& tenant = entry(title);
            const bool is_visible = is_shown && title == leaf.active;
            tenant.panel->set_visible(is_visible);
            tenant.settled_size = pane.place.target.size - BAR;
            tenant.area = {place.position + BAR, {place.size.x, std::max(place.size.y - DockTree::BAR, 0.0f)}};
            tenant.body->SetClass("shown", is_visible);
            tenant.body->SetClass("lifted", is_carried(title));
            if (is_visible)
                put(*tenant.body, tenant.area);
        }
    }

    void Dock::lay_out_tabs(const Surface& surface, const Node& leaf) {
        std::vector<std::string> row;
        for (const auto& title : leaf.tabs)
            if (!is_carried(title))
                row.push_back(title);
        if (is_dragging() && m_drag->is_in_bar && m_drag->place->leaf == leaf.id)
            row.insert(row.begin() + static_cast<std::ptrdiff_t>(m_drag->place->index), m_drag->tabs.begin(),
                       m_drag->tabs.end());

        const Rect home = surface.place_of(leaf);
        const bool is_on_top = home.position.y <= surface.area.position.y;
        const f32 lead = is_on_top && home.position.x <= surface.area.position.x ? surface.lead : 0.0f;
        const f32 trail = is_on_top && home.right() >= surface.area.right() - 1.0f ? surface.trail : 0.0f;
        std::vector<f32> widths;
        for (const auto& title : row)
            widths.push_back(entry(title).tab_width);
        widths = fit(std::move(widths), home.size.x - 2.0f * BAR_PADDING - lead - trail);

        f32 at = home.position.x + BAR_PADDING + lead;
        for (std::size_t i = 0; i < row.size(); ++i) {
            auto& tab = entry(row[i]);
            if (!is_carried(row[i])) {
                const bool was_shown = tab.tab_place.shown.size.x > 0.0f;
                tab.tab_place.target = {{at, home.position.y + BAR_PADDING}, {widths[i], TAB_HEIGHT}};
                tab.tab_place.step(was_shown ? surface.share : 1.0f);
            }
            at += widths[i];
        }
        for (const auto& title : leaf.tabs) {
            entry(title).tab->SetClass("shown", !surface.is_hidden(leaf));
            entry(title).tab->SetClass("active", title == leaf.active);
        }
    }

    void Dock::lay_out_dragged_tabs() {
        if (!is_dragging() || !m_drag->over)
            return;
        auto& drag = *m_drag;
        const auto* bar = drag.is_in_bar ? drag.over->tree.find(drag.place->leaf) : nullptr;
        f32 total = 0.0f;
        for (const auto& title : drag.tabs)
            total += entry(title).tab_width;

        Vector2 at = drag.point - drag.grip;
        if (bar) {
            const f32 first = bar->rect.position.x + BAR_PADDING;
            at = {std::clamp(at.x, first, std::max(bar->rect.right() - BAR_PADDING - total, first)),
                  bar->rect.position.y + BAR_PADDING};
        }
        for (const auto& title : drag.tabs) {
            auto& tab = entry(title);
            tab.tab->SetClass("shown", true);
            tab.tab_place.target = {at, {tab.tab_width, TAB_HEIGHT}};
            tab.tab_place.step(std::max(m_share, m_carry_share));
            at.x += tab.tab_width;
        }
    }

    Rml::Element& Dock::divider(const std::size_t index) {
        if (index < m_divider_elements.size())
            return *m_divider_elements[index];
        auto& element = ui::append(*m_overlay->GetElementById("dividers"), "div", "divider");
        ui::append(element, "div", "grip");
        const auto split_of = [this, index]() -> Node* {
            const auto* surface = surface_of(m_dividers[index].split);
            return surface ? surface->tree.find(m_dividers[index].split) : nullptr;
        };
        ui::on(element, "dragstart", [this, index, split_of](Rml::Event& event) {
            if (const auto* split = split_of())
                m_pull = Pull{split->id, m_dividers[index].index, DockTree::sizes_of(*split), point_of(event)};
        });
        ui::on(element, "drag", [this](Rml::Event& event) {
            const auto* surface = m_pull ? surface_of(m_pull->split) : nullptr;
            if (!surface)
                return;
            auto& split = *surface->tree.find(m_pull->split);
            const auto way = point_of(event) - m_pull->pressed;
            DockTree::move_divider(split, m_pull->index, m_pull->sizes, split.is_row ? way.x : way.y);
        });
        ui::on(element, "dragend", [this](Rml::Event&) { m_pull.reset(); });
        ui::on(element, "dblclick", [split_of](Rml::Event&) {
            if (auto* split = split_of())
                DockTree::equalize(*split);
        });
        return *m_divider_elements.emplace_back(&element);
    }

    void Dock::lay_out_dividers() {
        m_dividers.clear();
        for (const auto& surface : m_surfaces) {
            if (surface->maximized != 0)
                continue;
            for (const auto& [split, index, rect] : surface->tree.dividers()) {
                auto& element = divider(m_dividers.size());
                element.SetClass("shown", true);
                element.SetClass("vertical", split->is_row);
                put(element, rect);
                m_dividers.push_back({surface.get(), split->id, index});
            }
        }
        for (std::size_t i = m_dividers.size(); i < m_divider_elements.size(); ++i)
            m_divider_elements[i]->SetClass("shown", false);
    }

    void Dock::lay_out_mark() {
        const bool is_shown = is_dragging() && m_drag->place && !m_drag->is_in_bar;
        if (is_shown) {
            m_mark_place.target = landing_of(m_drag->over->tree, *m_drag->place, m_drag->tabs, m_drag->size);
            if (!m_mark->IsClassSet("shown"))
                m_mark_place.shown = entry(m_drag->tabs.front()).tab_place.shown;
            m_mark_place.step(m_share);
            put(*m_mark, m_mark_place.shown);
        }
        m_mark->SetClass("shown", is_shown);
    }

    void Dock::place_panels() {
        for (const auto& placed : m_entries) {
            auto& tab = *placed->tab;
            if (!is_open(*placed->panel)) {
                tab.SetClass("shown", false);
                placed->body->SetClass("shown", false);
                placed->panel->set_visible(false);
                placed->tab_place.shown = {};
                continue;
            }
            tab.SetClass("lifted", is_carried(placed->panel->title()));
            put(tab, placed->tab_place.shown);

            const auto alerts = placed->shown_alerts > 0 ? std::to_string(placed->shown_alerts) : std::string{};
            if (placed->badge->GetInnerRML() != alerts)
                ui::set_text(*placed->badge, alerts);
            placed->badge->SetClass("shown", !alerts.empty());

            if (placed->panel->is_visible())
                placed->panel->place(placed->area.scaled(m_scale), placed->settled_size * m_scale);
        }
    }

    void Dock::update(const f32 delta_time) {
        if (m_shell) {
            const bool is_still = m_is_new || m_canvas.context().IsThemeActive("still");
            m_share = is_still ? 1.0f : 1.0f - std::exp(-delta_time * SPEED);
            m_carry_share = 1.0f - std::exp(-delta_time * CARRY_SPEED);
            if (!m_is_new)
                reopen_windows();
            close_empty_windows();
            keep_windows_on_top();
            measure();
            find_place();

            for (auto& [id, pane] : m_panes)
                pane.is_used = false;
            for (const auto& surface : m_surfaces)
                lay_out(*surface);
            remove_unused_panes();
            lay_out_dragged_tabs();
            lay_out_dividers();
            lay_out_mark();
            place_panels();
            m_landing.reset();
            m_is_new = main().area.size.x <= 0.0f;
            m_shell->GetElementById("no-panels")->SetClass("shown", main().tree.is_empty());
        }
        for (const auto& updated : m_entries)
            updated->panel->update(delta_time);
    }

    void Dock::show(const Panel& panel) {
        const auto& title = panel.title();
        if (!is_open(panel))
            put_on_main(title);
        auto& surface = *surface_of(title);
        auto& leaf = *surface.tree.find(title);
        leaf.active = title;
        if (surface.is_hidden(leaf))
            surface.maximized = 0;
        if (surface.window)
            surface.window->window().focus();
    }

    void Dock::close(const Panel& panel) {
        close(panel.title());
    }

    void Dock::close(const std::string& title) {
        auto& tree = surface_of(title)->tree;
        entry(title).spot = tree.spot_of(title);
        tree.remove(title);
    }

    void Dock::toggle_maximized(const Panel& panel) {
        if (const auto* leaf = leaf_of(panel.title()))
            toggle_maximized(leaf->id);
    }

    void Dock::toggle_maximized(const u64 leaf) {
        auto& surface = *surface_of(leaf);
        surface.maximized = surface.maximized == 0 ? leaf : 0;
    }

    bool Dock::is_open(const Panel& panel) const {
        return surface_of(panel.title()) != nullptr;
    }

    std::vector<const Panel*> Dock::panels() const {
        std::vector<const Panel*> panels;
        for (const auto& listed : m_entries)
            panels.push_back(listed->panel.get());
        return panels;
    }

    const Panel* Dock::panel_at(const Vector2& pixel) const {
        const auto point = pixel / m_scale;
        for (const auto& surface : m_surfaces)
            for (const auto* leaf : surface->tree.leaves())
                if (!surface->is_hidden(*leaf) && !leaf->tabs.empty() && surface->place_of(*leaf).contains(point))
                    return find_entry(leaf->active)->panel.get();
        return nullptr;
    }

    Panel* Dock::focused() const {
        const auto* element = m_canvas.context().GetFocusElement();
        const auto* document = element ? element->GetOwnerDocument() : nullptr;
        const auto it = std::ranges::find_if(m_entries, [document](const auto& entry) {
            return document && entry->body == document && entry->panel->is_visible();
        });
        return it != m_entries.end() ? (*it)->panel.get() : nullptr;
    }

    static nlohmann::json write(const DockTree::Spot& spot) {
        nlohmann::json written{{"mates", spot.mates}, {"size", spot.size}};
        if (spot.side)
            written["side"] = std::ranges::find(SIDES, *spot.side, &SideName::side)->id;
        return written;
    }

    static DockTree::Spot read_spot(const nlohmann::json& saved) {
        DockTree::Spot spot;
        if (!saved.is_object())
            return spot;
        if (const auto mates = saved.find("mates"); mates != saved.end() && mates->is_array())
            for (const auto& mate : *mates)
                if (mate.is_string())
                    spot.mates.push_back(mate.get<std::string>());
        if (const auto size = saved.find("size"); size != saved.end() && size->is_number())
            spot.size = size->get<f32>();
        if (const auto side = saved.find("side"); side != saved.end() && side->is_string())
            if (const auto it = std::ranges::find(SIDES, side->get<std::string>(), &SideName::id); it != SIDES.end())
                spot.side = it->side;
        return spot;
    }

    nlohmann::json Dock::layout() const {
        auto closed = nlohmann::json::object();
        for (const auto& saved : m_entries)
            if (!is_open(*saved->panel))
                closed[saved->panel->title()] = write(saved->spot);
        auto windows = nlohmann::json::array();
        for (const auto& surface : m_surfaces | std::views::drop(1)) {
            const auto position = surface->window->window().position();
            const auto size = surface->window->window().size() / surface->window->window().pixel_density();
            windows.push_back({{"x", position.x},
                               {"y", position.y},
                               {"width", size.x},
                               {"height", size.y},
                               {"tree", surface->tree.save()}});
        }
        return {{"tree", main().tree.save()}, {"closed", closed}, {"windows", windows}};
    }

    void Dock::use(const nlohmann::json& tree) {
        close_windows();
        main().maximized = 0;
        static_cast<void>(
            main().tree.load(tree, [this](const std::string& title) { return find_entry(title) != nullptr; }));
    }

    void Dock::restore(const nlohmann::json& layout) {
        const auto exists = [this](const std::string& title) { return find_entry(title) != nullptr; };
        const auto part = [&layout](const char* name) {
            return layout.is_object() && layout.contains(name) ? layout[name] : nlohmann::json{};
        };
        close_windows();
        if (!main().tree.load(part("tree"), exists)) {
            use(layouts().front().tree);
            return;
        }
        for (const auto& [title, spot] : part("closed").items())
            if (exists(title))
                entry(title).spot = read_spot(spot);
        m_saved_windows = part("windows");
    }

    void Dock::reopen_windows() {
        const auto saved = std::exchange(m_saved_windows, {});
        if (!saved.is_array() || !can_float())
            return;
        const auto is_free = [this](const std::string& title) { return find_entry(title) && !surface_of(title); };
        for (const auto& window : saved) {
            const auto number = [&window](const char* name) {
                return window.is_object() && window.contains(name) && window[name].is_number() ? window[name].get<f32>()
                                                                                               : 0.0f;
            };
            auto tree = new_tree();
            if (!window.is_object() || !window.contains("tree") || !tree.load(window["tree"], is_free))
                continue;
            open_window({number("x"), number("y")}, {number("width"), number("height")}, false).tree = std::move(tree);
        }
    }
} // namespace star::editor
