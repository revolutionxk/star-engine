#include "dock.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/ElementDocument.h>

#include <nlohmann/json.hpp>

#include "star/ui/canvas.hpp"
#include "star/ui/dom.hpp"

namespace star::editor {
    struct RegionStyle {
        std::string_view id;
        f32 size;
        f32 min_size;
        f32 pull;
    };

    constexpr std::array REGION_STYLES{
        RegionStyle{"left", 250.0f, 150.0f, 1.0f},
        RegionStyle{"center", 0.0f, 0.0f, 0.0f},
        RegionStyle{"bottom", 230.0f, 90.0f, -1.0f},
        RegionStyle{"right", 330.0f, 220.0f, -1.0f},
    };
    constexpr f32 LARGEST_SHARE = 0.45f;

    static const RegionStyle& style_of(const Region region) {
        return REGION_STYLES[static_cast<std::size_t>(region)];
    }

    static Region region_named(const std::string_view id) {
        return static_cast<Region>(std::ranges::find(REGION_STYLES, id, &RegionStyle::id) - REGION_STYLES.begin());
    }

    static std::string model_name(const Panel& panel) {
        auto name = panel.title();
        std::ranges::transform(name, name.begin(),
                               [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return name;
    }

    Dock::Dock(ui::Canvas& canvas) : m_canvas(canvas) {
        auto& model = canvas.create_model("dock");
        for (std::size_t i = 0; i < REGIONS; ++i) {
            m_places[i].size = REGION_STYLES[i].size;
            model.show(std::string{REGION_STYLES[i].id}, m_places[i].shown);
        }
        model.show("drop_region", m_drop_region);
        model.on("tab_pressed", [this](const std::string& title, const int button) {
            constexpr int MIDDLE = 2;
            (button == MIDDLE ? m_to_close : m_to_activate) = entry_named(title);
        });
        model.on("tab_over", [this](const std::string& region) { m_drop_region = region; });
        model.on("tab_dropped", [this](Rml::Event& event, const std::string& region) {
            m_drop_region = std::string{};
            m_to_move = entry_named(ui::dragged(event, "panel"));
            m_move_target = region_named(region);
        });
        model.on("grab", [this](const std::string& region, const f32 mouse) {
            m_grabbed_at = mouse;
            m_size_when_grabbed = fitted_size(region_named(region));
        });
        model.on("pull", [this](const std::string& id, const f32 mouse) {
            const auto region = region_named(id);
            const f32 scale = m_canvas.context().GetDensityIndependentPixelRatio();
            resize(region, m_size_when_grabbed + (mouse - m_grabbed_at) * style_of(region).pull / scale);
        });
        model.on("restore_size", [this](const std::string& id) {
            const auto region = region_named(id);
            resize(region, style_of(region).size);
        });
    }

    void Dock::insert(std::unique_ptr<Panel> panel) {
        auto& entry = *m_entries.emplace_back(std::make_unique<Entry>());
        entry.panel = std::move(panel);
        entry.region = entry.panel->home();
        entry.panel->show_in(m_canvas.create_model(model_name(*entry.panel)));
        if (!at(entry.region).active)
            activate(entry);
        publish();
    }

    void Dock::attach(Rml::ElementDocument& document) {
        for (std::size_t i = 0; i < REGIONS; ++i) {
            auto& place = m_places[i];
            place.content = document.GetElementById(std::string{REGION_STYLES[i].id})->QuerySelector(".content");
            place.content->SetClass("clear", place.active && place.active->panel->is_see_through());
        }
        for (const auto& entry : m_entries)
            mount(*entry);
    }

    void Dock::reload() {
        for (const auto& entry : m_entries)
            mount(*entry);
    }

    void Dock::unmount(Entry& entry) {
        if (auto* body = std::exchange(entry.body, nullptr))
            body->GetParentNode()->RemoveChild(body);
    }

    void Dock::mount(Entry& entry) {
        unmount(entry);
        const auto file = "editor/panels/" + entry.panel->view() + ".rml";
        entry.body = &ui::append_view(*at(entry.region).content, "panel", model_name(*entry.panel), file);
        entry.body->SetClass("shown", at(entry.region).active == &entry);
        entry.panel->attach(*entry.body);
    }

    void Dock::deactivate(Place& place) {
        if (!place.active)
            return;
        place.active->panel->set_visible(false);
        if (place.active->body)
            place.active->body->SetClass("shown", false);
        place.active = nullptr;
    }

    void Dock::activate(Entry& entry) {
        auto& place = at(entry.region);
        if (place.active == &entry)
            return;
        deactivate(place);
        place.active = &entry;
        entry.panel->set_visible(true);
        if (entry.body)
            entry.body->SetClass("shown", true);
        if (place.content)
            place.content->SetClass("clear", entry.panel->is_see_through());
    }

    void Dock::close(Entry& entry) {
        auto& place = at(entry.region);
        entry.is_open = false;
        if (place.active != &entry)
            return;
        deactivate(place);
        const auto next = std::ranges::find_if(
            m_entries, [&entry](const auto& other) { return other->is_open && other->region == entry.region; });
        if (next != m_entries.end())
            activate(**next);
    }

    void Dock::place(Entry& entry, const Region region) {
        close(entry);
        entry.region = region;
        entry.is_open = true;
        if (at(region).content)
            mount(entry);
        activate(entry);
    }

    void Dock::show(const Panel& panel) {
        auto& entry = entry_of(panel);
        entry.is_open = true;
        activate(entry);
    }

    void Dock::close(const Panel& panel) {
        close(entry_of(panel));
    }

    void Dock::move(const Panel& panel, const Region region) {
        auto& entry = entry_of(panel);
        if (entry.region != region)
            place(entry, region);
        else
            show(panel);
    }

    void Dock::resize(const Region region, const f32 size) {
        at(region).size = std::max(size, style_of(region).min_size);
    }

    f32 Dock::fitted_size(const Region region) const {
        const f32 room = (region == Region::Bottom ? m_window.y : m_window.x) * LARGEST_SHARE;
        const f32 smallest = style_of(region).min_size;
        return std::clamp(m_places[static_cast<std::size_t>(region)].size, smallest, std::max(room, smallest));
    }

    void Dock::reset() {
        for (const auto& entry : m_entries)
            move(*entry->panel, entry->panel->home());
        for (const auto& entry : m_entries | std::views::reverse)
            activate(*entry);
        for (std::size_t i = 0; i < REGIONS; ++i)
            m_places[i].size = REGION_STYLES[i].size;
    }

    void Dock::publish() {
        for (std::size_t i = 0; i < REGIONS; ++i) {
            const auto region = static_cast<Region>(i);
            ShownRegion shown{.id = std::string{REGION_STYLES[i].id}, .size = fitted_size(region)};
            for (const auto& entry : m_entries)
                if (entry->is_open && entry->region == region)
                    shown.tabs.push_back({.title = entry->panel->title(),
                                          .icon = "/icons/" + entry->panel->icon() + ".svg",
                                          .is_active = m_places[i].active == entry.get()});
            m_places[i].shown = std::move(shown);
        }
    }

    void Dock::update(const f32 delta_time) {
        if (auto* entry = std::exchange(m_to_activate, nullptr))
            activate(*entry);
        if (auto* entry = std::exchange(m_to_close, nullptr))
            close(*entry);
        if (auto* entry = std::exchange(m_to_move, nullptr))
            move(*entry->panel, m_move_target);

        const auto& context = m_canvas.context();
        const auto pixels = context.GetDimensions();
        m_window =
            Vector2{static_cast<f32>(pixels.x), static_cast<f32>(pixels.y)} / context.GetDensityIndependentPixelRatio();
        publish();
        for (const auto& entry : m_entries)
            entry->panel->update(delta_time);
    }

    bool Dock::is_open(const Panel& panel) const {
        return std::ranges::any_of(
            m_entries, [&panel](const auto& entry) { return entry->panel.get() == &panel && entry->is_open; });
    }

    std::vector<const Panel*> Dock::panels() const {
        std::vector<const Panel*> panels;
        for (const auto& entry : m_entries)
            panels.push_back(entry->panel.get());
        return panels;
    }

    Dock::Entry& Dock::entry_of(const Panel& panel) {
        return **std::ranges::find(m_entries, &panel, [](const auto& entry) { return entry->panel.get(); });
    }

    Dock::Entry* Dock::entry_named(const std::string& title) {
        const auto it = std::ranges::find(m_entries, title, [](const auto& entry) { return entry->panel->title(); });
        return it != m_entries.end() ? it->get() : nullptr;
    }

    nlohmann::json Dock::layout() const {
        auto sizes = nlohmann::json::object();
        auto active = nlohmann::json::object();
        for (std::size_t i = 0; i < REGIONS; ++i) {
            const std::string id{REGION_STYLES[i].id};
            sizes[id] = m_places[i].size;
            if (m_places[i].active)
                active[id] = m_places[i].active->panel->title();
        }
        auto panels = nlohmann::json::object();
        for (const auto& entry : m_entries)
            panels[entry->panel->title()] = {{"region", style_of(entry->region).id}, {"open", entry->is_open}};
        return {{"sizes", sizes}, {"active", active}, {"panels", panels}};
    }

    void Dock::restore(const nlohmann::json& layout) {
        if (!layout.is_object())
            return;
        for (const auto& [title, saved] : layout.value("panels", nlohmann::json::object()).items()) {
            auto* entry = entry_named(title);
            const auto region = saved.is_object() ? region_named(saved.value("region", std::string{})) : Region::Count;
            if (!entry || region == Region::Count)
                continue;
            if (entry->region != region)
                place(*entry, region);
            if (!saved.value("open", true))
                close(*entry);
        }
        for (const auto& [id, title] : layout.value("active", nlohmann::json::object()).items())
            if (auto* entry = title.is_string() ? entry_named(title.get<std::string>()) : nullptr;
                entry && entry->is_open)
                activate(*entry);
        for (const auto& [id, size] : layout.value("sizes", nlohmann::json::object()).items())
            if (const auto region = region_named(id);
                region != Region::Count && region != Region::Center && size.is_number())
                resize(region, size.get<f32>());
        publish();
    }
} // namespace star::editor
