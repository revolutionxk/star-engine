#pragma once

#include <array>
#include <memory>
#include <string>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "panel.hpp"
#include "star/math/math.hpp"
#include "star/ui/model.hpp"

namespace Rml {
    class ElementDocument;
} // namespace Rml

namespace star::ui {
    class Canvas;
} // namespace star::ui

namespace star::editor {
    class Dock {
      public:
        explicit Dock(ui::Canvas& canvas);

        template<typename T, typename... Args>
        T& add(Args&&... args) {
            auto panel = std::make_unique<T>(std::forward<Args>(args)...);
            T& added = *panel;
            insert(std::move(panel));
            return added;
        }

        void attach(Rml::ElementDocument& document);
        void reload();
        void update(f32 delta_time);

        void show(const Panel& panel);
        void close(const Panel& panel);
        void move(const Panel& panel, Region region);
        void reset();

        [[nodiscard]] bool is_open(const Panel& panel) const;
        [[nodiscard]] std::vector<const Panel*> panels() const;

        [[nodiscard]] nlohmann::json layout() const;
        void restore(const nlohmann::json& layout);

      private:
        static constexpr std::size_t REGIONS = static_cast<std::size_t>(Region::Count);

        struct Entry {
            std::unique_ptr<Panel> panel;
            Rml::Element* body{nullptr};
            Region region{Region::Left};
            bool is_open{true};
        };

        struct Tab {
            std::string title;
            std::string icon;
            int alerts{0};
            bool is_active{false};

            bool operator==(const Tab&) const = default;

            static void describe(auto&& member) {
                member("title", &Tab::title);
                member("icon", &Tab::icon);
                member("alerts", &Tab::alerts);
                member("is_active", &Tab::is_active);
            }
        };

        struct ShownRegion {
            std::string id;
            f32 size{0.0f};
            std::vector<Tab> tabs;

            bool operator==(const ShownRegion&) const = default;

            static void describe(auto&& member) {
                member("id", &ShownRegion::id);
                member("size", &ShownRegion::size);
                member("tabs", &ShownRegion::tabs);
            }
        };

        struct Place {
            Entry* active{nullptr};
            f32 size{0.0f};
            Rml::Element* content{nullptr};
            ui::Value<ShownRegion> shown;
        };

        void insert(std::unique_ptr<Panel> panel);
        void place(Entry& entry, Region region);
        void activate(Entry& entry);
        void deactivate(Place& place);
        void close(Entry& entry);
        void mount(Entry& entry);
        void unmount(Entry& entry);
        void resize(Region region, f32 size);
        void publish();

        [[nodiscard]] Place& at(const Region region) {
            return m_places[static_cast<std::size_t>(region)];
        }

        [[nodiscard]] f32 fitted_size(Region region) const;
        [[nodiscard]] Entry& entry_of(const Panel& panel);
        [[nodiscard]] Entry* entry_named(const std::string& title);

        ui::Canvas& m_canvas;
        std::array<Place, REGIONS> m_places;
        std::vector<std::unique_ptr<Entry>> m_entries;
        ui::Value<std::string> m_drop_region;
        Entry* m_to_close{nullptr};
        Entry* m_to_activate{nullptr};
        Entry* m_to_move{nullptr};
        Region m_move_target{Region::Left};
        f32 m_grabbed_at{0.0f};
        f32 m_size_when_grabbed{0.0f};
        Vector2 m_window{};
    };
} // namespace star::editor
