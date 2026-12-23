#pragma once

#include <memory>
#include <vector>

#include "star/rendering/render_target.hpp"

namespace star::ui {
    class TargetPool {
      public:
        explicit TargetPool(graphics::Device& device) : m_device(device) {}

        [[nodiscard]] rendering::RenderTarget* take(u32 width, u32 height, graphics::TextureFormat format);
        void give_back(const rendering::RenderTarget& target);
        void next_frame();

      private:
        struct Entry {
            std::unique_ptr<rendering::RenderTarget> target;
            graphics::TextureFormat format{};
            bool is_taken{false};
            u32 idle_frames{0};
        };

        graphics::Device& m_device;
        std::vector<Entry> m_entries;
    };
} // namespace star::ui
