#pragma once

#include <string>
#include <vector>

#include "../ui/panel.hpp"
#include "star/graphics/device_context.hpp"
#include "star/ui/model.hpp"

namespace star::editor {
    class EditorWindow;

    class MetricsPanel final : public Panel {
      public:
        explicit MetricsPanel(EditorWindow& editor) : Panel("Metrics", "activity"), m_editor(editor) {}

        [[nodiscard]] std::string view() const override {
            return "metrics";
        }

        void show_in(ui::Model& model) override;
        void update(f32 delta_time) override;

      private:
        struct Figure {
            std::string name;
            std::string value;

            bool operator==(const Figure&) const = default;

            static void describe(auto&& member) {
                member("name", &Figure::name);
                member("value", &Figure::value);
            }
        };

        struct Group {
            std::string name;
            std::vector<Figure> figures;

            bool operator==(const Group&) const = default;

            static void describe(auto&& member) {
                member("name", &Group::name);
                member("figures", &Group::figures);
            }
        };

        struct Pass {
            std::string name;
            std::string cpu;
            std::string gpu;

            bool operator==(const Pass&) const = default;

            static void describe(auto&& member) {
                member("name", &Pass::name);
                member("cpu", &Pass::cpu);
                member("gpu", &Pass::gpu);
            }
        };

        [[nodiscard]] std::vector<Group> read_stats() const;
        [[nodiscard]] Group read_stages(f64 waiting) const;
        [[nodiscard]] std::vector<Pass> read_passes();

        EditorWindow& m_editor;
        std::vector<graphics::ViewStats> m_views;
        f32 m_since_shown{1.0f};
        f32 m_time{0.0f};
        u32 m_frames{0};

        ui::Value<f32> m_last_frame{0.0f};
        ui::Value<std::string> m_frame;
        ui::Value<std::string> m_rate;
        ui::Value<std::vector<Group>> m_groups;
        ui::Value<std::vector<Pass>> m_passes;
        ui::Value<bool> m_times_passes{false};
    };
} // namespace star::editor
