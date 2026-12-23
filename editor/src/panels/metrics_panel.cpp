#include "metrics_panel.hpp"

#include <algorithm>
#include <array>
#include <map>

#include <spdlog/fmt/fmt.h>

#include "../editor_window.hpp"
#include "star/graphics/device.hpp"

namespace star::editor {
    constexpr f32 SECONDS_BETWEEN_READINGS = 0.25f;
    constexpr f64 MEGABYTE = 1024.0 * 1024.0;

    static std::string in_ms(const f64 time) {
        return fmt::format("{:.2f} ms", time);
    }

    static std::string in_megabytes(const u64 bytes) {
        return fmt::format("{:.0f} MB", static_cast<f64>(bytes) / MEGABYTE);
    }

    void MetricsPanel::show_in(ui::Model& model) {
        m_times_passes = m_editor.device().caps().times_passes;
        model.show("last_frame", m_last_frame);
        model.show("frame", m_frame);
        model.show("rate", m_rate);
        model.show("groups", m_groups);
        model.show("passes", m_passes);
        model.show("times_passes", m_times_passes);
    }

    void MetricsPanel::update(const f32 delta_time) {
        m_last_frame = delta_time * 1000.0f;
        m_time += delta_time;
        ++m_frames;
        m_since_shown += delta_time;
        if (auto& device = m_editor.device(); device.gpu_profiling() != is_visible())
            device.set_gpu_profiling(is_visible());
        if (!is_visible() || m_since_shown < SECONDS_BETWEEN_READINGS)
            return;

        const f32 frame = m_time / static_cast<f32>(m_frames);
        m_frame = fmt::format("{:.1f}", frame * 1000.0f);
        m_rate = fmt::format("{:.0f}", 1.0f / frame);
        m_groups = read_stats();
        m_passes = read_passes();
        m_since_shown = 0.0f;
        m_time = 0.0f;
        m_frames = 0;
    }

    std::vector<MetricsPanel::Group> MetricsPanel::read_stats() const {
        const auto stats = m_editor.device().context()->frame_stats();
        return {
            {"",
             {{"CPU", in_ms(stats.cpu_frame_ms)},
              {"GPU", in_ms(stats.gpu_frame_ms)},
              {"Waiting for the GPU", in_ms(stats.wait_render_ms)},
              {"Draw calls", std::to_string(stats.draw_calls)},
              {"Triangles", std::to_string(stats.triangles)}}},
            read_stages(stats.wait_render_ms),
            {"Memory",
             {{"On the GPU", in_megabytes(m_editor.device().inventory().bytes())},
              {"Vertices this frame", fmt::format("{:.0f} KB", static_cast<f64>(stats.transient_vb_used) / 1024.0)}}},
        };
    }

    MetricsPanel::Group MetricsPanel::read_stages(const f64 waiting) const {
        constexpr std::array names{
            "Physics", "Scripts", "Animation", "Sound", "Preparing the scene", "Editor and screens", "Drawing"};
        const auto simulated = m_editor.simulation().times().take();
        const auto shown = m_editor.times().take();
        Group group{"What the CPU does in a frame", {}};
        for (std::size_t i = 0; i < names.size(); ++i) {
            f64 spent = (simulated[i] + shown[i]) / m_frames;
            if (static_cast<Stage>(i) == Stage::Drawing)
                spent = std::max(spent - waiting, 0.0);
            if (spent > 0.0)
                group.figures.push_back({names[i], in_ms(spent)});
        }
        return group;
    }

    std::vector<MetricsPanel::Pass> MetricsPanel::read_passes() {
        m_editor.device().context()->collect_view_stats(m_views);
        std::vector<std::string> names;
        std::map<std::string, std::pair<f64, f64>> times;
        for (const auto& view : m_views) {
            const std::string name{view.name};
            if (!times.contains(name))
                names.push_back(name);
            times[name].first += view.cpu_ms;
            times[name].second += view.gpu_ms;
        }
        std::vector<Pass> passes;
        for (const auto& name : names)
            passes.push_back({name, in_ms(times[name].first), in_ms(times[name].second)});
        return passes;
    }
} // namespace star::editor
