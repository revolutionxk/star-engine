#include "target_pool.hpp"

#include <algorithm>

namespace star::ui {
    constexpr u32 STEP = 64;
    constexpr u32 FRAMES_KEPT = 120;

    static u32 rounded(const u32 size) {
        return (std::max(size, 1u) + STEP - 1) / STEP * STEP;
    }

    rendering::RenderTarget* TargetPool::take(const u32 width, const u32 height, const graphics::TextureFormat format) {
        const u32 wanted_width = rounded(width);
        const u32 wanted_height = rounded(height);
        Entry* best = nullptr;
        for (auto& entry : m_entries) {
            const auto& target = *entry.target;
            const bool fits = !entry.is_taken && entry.format == format && target.width() >= wanted_width &&
                              target.height() >= wanted_height &&
                              target.width() * target.height() <= wanted_width * wanted_height * 2;
            if (fits && (!best || target.width() * target.height() < best->target->width() * best->target->height()))
                best = &entry;
        }
        if (!best) {
            auto target = std::make_unique<rendering::RenderTarget>();
            if (!target->create(m_device, wanted_width, wanted_height, {format}, {.name = "Interface: effect"}))
                return nullptr;
            best = &m_entries.emplace_back(std::move(target), format);
        }
        best->is_taken = true;
        best->idle_frames = 0;
        return best->target.get();
    }

    void TargetPool::give_back(const rendering::RenderTarget& target) {
        const auto entry =
            std::ranges::find_if(m_entries, [&target](const Entry& it) { return it.target.get() == &target; });
        if (entry != m_entries.end())
            entry->is_taken = false;
    }

    void TargetPool::next_frame() {
        for (auto& entry : m_entries)
            entry.is_taken = false;
        std::erase_if(m_entries, [](Entry& entry) { return ++entry.idle_frames > FRAMES_KEPT; });
    }
} // namespace star::ui
