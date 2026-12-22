#include "dock.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/ElementUtilities.h>
#include <RmlUi/Core/ID.h>
#include <RmlUi/Core/Property.h>

#include <nlohmann/json.hpp>

#include "layouts.hpp"
#include "popups.hpp"
#include "star/core/text.hpp"
#include "star/ui/canvas.hpp"
#include "star/ui/dom.hpp"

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

    Dock::Dock(ui::Canvas& canvas, Popups& popups) : m_canvas(canvas), m_popups(popups), m_tree(new_tree()) {}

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

    void Dock::insert(std::unique_ptr<Panel> panel) {
        auto& added = *m_entries.emplace_back(std::make_unique<Entry>());
        added.panel = std::move(panel);
        added.panel->show_in(m_canvas.create_model(model_name(*added.panel)));
    }

    void Dock::attach(Rml::ElementDocument& document) {
        m_document = &document;
        m_mark = document.GetElementById("drop-mark");
        auto& tabs = *document.GetElementById("tabs");
        for (const auto& owned : m_entries) {
            auto& added = *owned;
            const auto& title = added.panel->title();
            added.tab = &ui::append(tabs, "div", "tab");
            ui::append(*added.tab, "svg").SetAttribute("src", "/icons/" + added.panel->icon() + ".svg");
            ui::append(*added.tab, "div", "label", title);
            added.badge = &ui::append(*added.tab, "div", "alerts");
            ui::on(*added.tab, "mousedown", [this, title](Rml::Event& event) { press_tab(event, title); });
            ui::on(*added.tab, "dblclick", [this, title](Rml::Event&) { toggle_maximized(m_tree.find(title)->id); });
            listen_to_drag(*added.tab, [title] { return std::vector{title}; });
            mount(added);
        }
    }

    void Dock::mount(Entry& mounted) {
        if (auto* old = std::exchange(mounted.body, nullptr))
            old->GetParentNode()->RemoveChild(old);
        const auto& panel = *mounted.panel;
        mounted.body =
            &ui::append_view(*m_document->GetElementById("bodies"), panel.is_see_through() ? "panel clear" : "panel",
                             model_name(panel), "editor/panels/" + panel.view() + ".rml");
        mounted.panel->attach(*mounted.body);
    }

    void Dock::reload() {
        for (const auto& mounted : m_entries)
            mount(*mounted);
        m_is_new = true;
    }

    void Dock::press_tab(Rml::Event& event, const std::string& title) {
        const int button = event.GetParameter("button", 0);
        if (button == ui::MIDDLE_BUTTON)
            close(title);
        else
            m_tree.find(title)->active = title;
        if (button == ui::RIGHT_BUTTON)
            open_menu(event, title);
    }

    void Dock::open_menu(Rml::Event& event, const std::string& title) {
        const auto& leaf = *m_tree.find(title);
        std::vector<MenuItem> edges;
        for (const auto& [side, id, label] : SIDES)
            edges.push_back({.label = label, .action = [this, title, side = side] {
                                 drop(m_tree, {.side = side}, {title}, m_tree.find(title)->rect.size);
                             }});
        std::vector<MenuItem> items{
            {.label = m_maximized ? "Restore" : "Maximize",
             .action = [this, id = leaf.id] { toggle_maximized(id); },
             .icon = "maximize-2"},
            {.label = "Move to", .icon = "move", .items = std::move(edges)},
            {},
            {.label = "Close", .action = [this, title] { close(title); }, .icon = "x"},
        };
        if (leaf.tabs.size() > 1)
            items.push_back({.label = "Close the others", .action = [this, title] {
                                 for (const auto& other : std::vector{m_tree.find(title)->tabs})
                                     if (other != title)
                                         close(other);
                             }});
        m_popups.open_menu(ui::mouse_of(event), items);
    }

    void Dock::listen_to_drag(Rml::Element& handle, std::function<std::vector<std::string>()> tabs) {
        ui::on(handle, "dragstart",
               [this, tabs = std::move(tabs)](Rml::Event& event) { grab(tabs(), point_of(event)); });
        ui::on(handle, "drag", [this](Rml::Event& event) {
            if (m_drag)
                m_drag->mouse = point_of(event);
        });
        ui::on(handle, "dragend", [this](Rml::Event&) { release(); });
    }

    void Dock::grab(std::vector<std::string> tabs, const Vector2& mouse) {
        const auto grip = mouse - entry(tabs.front()).tab_place.shown.position;
        const auto size = m_tree.find(tabs.front())->rect.size;
        m_drag = Drag{.tabs = std::move(tabs), .pressed = mouse, .mouse = mouse, .grip = grip, .size = size};
    }

    void Dock::cancel_drag() {
        m_drag.reset();
    }

    void Dock::release() {
        const auto drag = std::exchange(m_drag, std::nullopt);
        if (!drag || !drag->is_lifted || !drag->place)
            return;
        if (drag->place->side)
            m_landing = Landing{drag->tabs.front(), m_mark_place.shown};
        drop(m_tree, *drag->place, drag->tabs, drag->size);
    }

    const DockTree::Node* Dock::bar_under(const Vector2& mouse) const {
        for (const auto* leaf : m_tree.leaves()) {
            auto bar = leaf->bar();
            if (m_drag->is_in_bar && m_drag->place && m_drag->place->leaf == leaf->id) {
                bar.position.y -= BAR_HOLD;
                bar.size.y += 2.0f * BAR_HOLD;
            }
            if (!leaf->tabs.empty() && bar.contains(mouse))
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
            m_maximized = 0;
        }

        const auto* bar = bar_under(drag.mouse);
        drag.is_in_bar = bar != nullptr;
        if (!bar) {
            const auto window = m_canvas.context().GetDimensions();
            const Rect screen{{}, Vector2{static_cast<f32>(window.x), static_cast<f32>(window.y)} / m_scale};
            drag.place = screen.contains(drag.mouse) ? drop_at(m_tree, drag.mouse) : std::nullopt;
            return;
        }

        std::size_t index = 0;
        f32 at = bar->rect.position.x + BAR_PADDING;
        for (const auto& title : bar->tabs) {
            if (is_carried(title))
                continue;
            const f32 width = entry(title).tab_place.target.size.x;
            index += drag.mouse.x > at + width * 0.5f ? 1 : 0;
            at += width;
        }
        drag.place = DockDrop{.leaf = bar->id, .index = index};
    }

    bool Dock::is_carried(const std::string& title) const {
        return is_dragging() && std::ranges::contains(m_drag->tabs, title);
    }

    bool Dock::is_hidden(const Node& leaf) const {
        return m_maximized != 0 && leaf.id != m_maximized;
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
        auto& space = *m_document->GetElementById("workspace");
        const f32 scale = ui::scale_of(space);
        const Rect area{ui::origin_of(space) / scale, ui::size_of(space) / scale};
        if (area != m_area || scale != m_scale || m_pull)
            m_share = 1.0f;
        m_area = area;
        m_scale = scale;

        for (const auto& measured : m_entries) {
            measured->shown_alerts = measured->panel->alerts();
            measured->tab_width =
                static_cast<f32>(Rml::ElementUtilities::GetStringWidth(measured->tab, measured->panel->title())) /
                    scale +
                TAB_PADDING + (measured->shown_alerts > 0 ? BADGE_WIDTH : 0.0f);
        }
    }

    Dock::Pane& Dock::pane_of(const Node& leaf) {
        auto [it, is_new] = m_panes.try_emplace(leaf.id);
        auto& pane = it->second;
        pane.is_used = true;
        if (!is_new)
            return pane;

        const auto id = leaf.id;
        pane.frame = &ui::append(*m_document->GetElementById("frames"), "div", "pane");
        ui::append(*pane.frame, "div", "fill");
        auto& bar = ui::append(*pane.frame, "div", "handle");
        pane.pill = &ui::append(*pane.frame, "div", "pill");
        pane.rim = &ui::append(*m_document->GetElementById("rims"), "div", "rim");
        listen_to_drag(bar, [this, id] { return m_tree.find(id)->tabs; });
        ui::on(bar, "dblclick", [this, id](Rml::Event&) { toggle_maximized(id); });
        ui::on(bar, "mousedown", [this, id](Rml::Event& event) {
            if (event.GetParameter("button", 0) == ui::RIGHT_BUTTON)
                open_menu(event, m_tree.find(id)->active);
        });
        pane.place.target = leaf.rect;
        pane.place.jump();
        if (m_landing && std::ranges::contains(leaf.tabs, m_landing->tab))
            pane.place.shown = m_landing->rect;
        return pane;
    }

    void Dock::lay_out_panes() {
        if (m_maximized != 0 && !m_tree.find(m_maximized))
            m_maximized = 0;
        for (auto& [id, pane] : m_panes)
            pane.is_used = false;
        for (const auto* leaf : m_tree.leaves())
            if (!leaf->tabs.empty())
                lay_out_pane(*leaf);
        std::erase_if(m_panes, [](const auto& item) {
            const auto& pane = item.second;
            if (pane.is_used)
                return false;
            pane.frame->GetParentNode()->RemoveChild(pane.frame);
            pane.rim->GetParentNode()->RemoveChild(pane.rim);
            return true;
        });
    }

    void Dock::lay_out_pane(const Node& leaf) {
        auto& pane = pane_of(leaf);
        const bool is_shown = !is_hidden(leaf);
        pane.frame->SetClass("shown", is_shown);
        pane.rim->SetClass("shown", is_shown);
        pane.place.target = leaf.id == m_maximized ? m_area : leaf.rect;
        pane.place.step(is_shown ? m_share : 1.0f);

        auto& active = entry(leaf.active);
        pane.frame->SetClass("clear", active.panel->is_see_through());
        put(*pane.frame, pane.place.shown);
        const auto& place = pane.place.shown;
        constexpr Vector2 GAP{DockTree::GAP, DockTree::GAP};
        put(*pane.rim, {place.position - GAP, place.size + GAP * 2.0f});

        lay_out_tabs(leaf);
        const auto& tab = active.tab_place.target;
        pane.pill->SetClass("shown", !is_carried(leaf.active));
        pane.pill_place.target = {tab.position - pane.place.target.position, tab.size};
        pane.pill_place.step(pane.pill_place.shown.size.x > 0.0f ? m_share : 1.0f);
        put(*pane.pill, pane.pill_place.shown);

        for (const auto& title : leaf.tabs) {
            auto& tenant = entry(title);
            const bool was_visible = tenant.panel->is_visible();
            const bool is_visible = is_shown && title == leaf.active;
            tenant.panel->set_visible(is_visible);
            constexpr Vector2 BAR{0.0f, DockTree::BAR};
            tenant.settled_size = pane.place.target.size - BAR;
            tenant.area = {place.position + BAR, {place.size.x, std::max(place.size.y - DockTree::BAR, 0.0f)}};
            tenant.body->SetClass("shown", is_visible);
            tenant.body->SetClass("lifted", is_carried(title));
            if (is_visible || was_visible)
                put(*tenant.body, tenant.area);
        }
    }

    void Dock::lay_out_tabs(const Node& leaf) {
        std::vector<std::string> row;
        for (const auto& title : leaf.tabs)
            if (!is_carried(title))
                row.push_back(title);
        if (is_dragging() && m_drag->is_in_bar && m_drag->place->leaf == leaf.id)
            row.insert(row.begin() + static_cast<std::ptrdiff_t>(m_drag->place->index), m_drag->tabs.begin(),
                       m_drag->tabs.end());

        const Rect home = leaf.id == m_maximized ? m_area : leaf.rect;
        std::vector<f32> widths;
        for (const auto& title : row)
            widths.push_back(entry(title).tab_width);
        widths = fit(std::move(widths), home.size.x - 2.0f * BAR_PADDING);

        f32 at = home.position.x + BAR_PADDING;
        for (std::size_t i = 0; i < row.size(); ++i) {
            auto& tab = entry(row[i]);
            if (!is_carried(row[i]))
                tab.tab_place.target = {{at, home.position.y + BAR_PADDING}, {widths[i], TAB_HEIGHT}};
            at += widths[i];
        }
        for (const auto& title : leaf.tabs) {
            entry(title).tab->SetClass("shown", !is_hidden(leaf));
            entry(title).tab->SetClass("active", title == leaf.active);
        }
    }

    void Dock::lay_out_dragged_tabs() {
        if (!is_dragging())
            return;
        auto& drag = *m_drag;
        const auto* bar = drag.is_in_bar ? m_tree.find(drag.place->leaf) : nullptr;
        f32 total = 0.0f;
        for (const auto& title : drag.tabs)
            total += entry(title).tab_width;

        Vector2 at = drag.mouse - drag.grip;
        if (bar) {
            const f32 first = bar->rect.position.x + BAR_PADDING;
            at = {std::clamp(at.x, first, std::max(bar->rect.right() - BAR_PADDING - total, first)),
                  bar->rect.position.y + BAR_PADDING};
        }
        for (const auto& title : drag.tabs) {
            auto& tab = entry(title);
            tab.tab_place.target = {at, {tab.tab_width, TAB_HEIGHT}};
            at.x += tab.tab_width;
        }
    }

    Rml::Element& Dock::divider(const std::size_t index) {
        if (index < m_divider_elements.size())
            return *m_divider_elements[index];
        auto& element = ui::append(*m_document->GetElementById("dividers"), "div", "divider");
        ui::append(element, "div", "grip");
        ui::on(element, "dragstart", [this, index](Rml::Event& event) {
            const auto& pulled = m_dividers[index];
            m_pull = Pull{pulled.split, pulled.index, DockTree::sizes_of(*pulled.split), point_of(event)};
        });
        ui::on(element, "drag", [this](Rml::Event& event) {
            if (!m_pull)
                return;
            const auto way = point_of(event) - m_pull->pressed;
            DockTree::move_divider(*m_pull->split, m_pull->index, m_pull->sizes, m_pull->split->is_row ? way.x : way.y);
        });
        ui::on(element, "dragend", [this](Rml::Event&) { m_pull.reset(); });
        ui::on(element, "dblclick", [this, index](Rml::Event&) { DockTree::equalize(*m_dividers[index].split); });
        return *m_divider_elements.emplace_back(&element);
    }

    void Dock::lay_out_dividers() {
        m_dividers = m_tree.dividers();
        const std::size_t count = m_maximized == 0 ? m_dividers.size() : 0;
        for (std::size_t i = 0; i < std::max(count, m_divider_elements.size()); ++i) {
            auto& element = divider(i);
            element.SetClass("shown", i < count);
            if (i >= count)
                continue;
            element.SetClass("vertical", m_dividers[i].split->is_row);
            put(element, m_dividers[i].rect);
        }
    }

    void Dock::lay_out_mark() {
        const bool is_shown = is_dragging() && m_drag->place && !m_drag->is_in_bar;
        if (is_shown) {
            m_mark_place.target = landing_of(m_tree, *m_drag->place, m_drag->tabs, m_drag->size);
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
            const bool is_open = m_tree.find(placed->panel->title()) != nullptr;
            const bool was_shown = placed->tab_place.shown.size.x > 0.0f;
            const bool is_lifted = is_carried(placed->panel->title());
            if (!is_open) {
                tab.SetClass("shown", false);
                placed->body->SetClass("shown", false);
                placed->panel->set_visible(false);
                placed->tab_place.shown = {};
                continue;
            }
            tab.SetClass("lifted", is_lifted);
            const f32 carry = m_drag && is_lifted ? std::max(m_share, m_carry_share) : m_share;
            placed->tab_place.step(was_shown ? carry : 1.0f);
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
        if (m_document) {
            const bool is_still = m_is_new || m_canvas.context().IsThemeActive("still");
            m_share = is_still ? 1.0f : 1.0f - std::exp(-delta_time * SPEED);
            m_carry_share = 1.0f - std::exp(-delta_time * CARRY_SPEED);
            measure();
            m_tree.arrange(m_area);
            find_place();
            lay_out_panes();
            lay_out_dragged_tabs();
            lay_out_dividers();
            lay_out_mark();
            place_panels();
            m_landing.reset();
            m_is_new = m_area.size.x <= 0.0f;
            m_document->GetElementById("no-panels")->SetClass("shown", m_tree.is_empty());
        }
        for (const auto& updated : m_entries)
            updated->panel->update(delta_time);
    }

    void Dock::show(const Panel& panel) {
        const auto& title = panel.title();
        if (!is_open(panel)) {
            auto usual = new_tree();
            static_cast<void>(usual.load(layouts().front().tree, [](const std::string&) { return true; }));
            usual.arrange(USUAL_AREA);
            if (!m_tree.put_back(title, entry(title).spot) && !m_tree.put_back(title, usual.spot_of(title)))
                m_tree.insert(*m_tree.leaves().back(), title, 0);
        }
        auto& leaf = *m_tree.find(title);
        leaf.active = title;
        if (is_hidden(leaf))
            m_maximized = 0;
    }

    void Dock::close(const Panel& panel) {
        close(panel.title());
    }

    void Dock::close(const std::string& title) {
        entry(title).spot = m_tree.spot_of(title);
        m_tree.remove(title);
    }

    void Dock::toggle_maximized(const Panel& panel) {
        if (const auto* leaf = m_tree.find(panel.title()))
            toggle_maximized(leaf->id);
    }

    void Dock::toggle_maximized(const u64 leaf) {
        m_maximized = m_maximized == 0 ? leaf : 0;
    }

    bool Dock::is_open(const Panel& panel) const {
        return m_tree.find(panel.title()) != nullptr;
    }

    std::vector<const Panel*> Dock::panels() const {
        std::vector<const Panel*> panels;
        for (const auto& listed : m_entries)
            panels.push_back(listed->panel.get());
        return panels;
    }

    const Panel* Dock::panel_at(const Vector2& pixel) const {
        const auto point = pixel / m_scale;
        for (const auto* leaf : m_tree.leaves())
            if (!is_hidden(*leaf) && !leaf->tabs.empty() &&
                (leaf->id == m_maximized ? m_area : leaf->rect).contains(point))
                return find_entry(leaf->active)->panel.get();
        return nullptr;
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
        return {{"tree", m_tree.save()}, {"closed", closed}};
    }

    void Dock::use(const nlohmann::json& tree) {
        m_maximized = 0;
        static_cast<void>(m_tree.load(tree, [this](const std::string& title) { return find_entry(title) != nullptr; }));
    }

    void Dock::restore(const nlohmann::json& layout) {
        const auto exists = [this](const std::string& title) { return find_entry(title) != nullptr; };
        const auto tree = layout.is_object() ? layout.find("tree") : layout.end();
        if (tree == layout.end() || !m_tree.load(*tree, exists)) {
            use(layouts().front().tree);
            return;
        }
        const auto closed = layout.find("closed");
        if (closed == layout.end() || !closed->is_object())
            return;
        for (const auto& [title, spot] : closed->items())
            if (exists(title))
                entry(title).spot = read_spot(spot);
    }
} // namespace star::editor
