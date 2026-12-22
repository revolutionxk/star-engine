#pragma once

#include <memory>
#include <type_traits>
#include <vector>

#include "../panels/panel.hpp"
#include "star/core/common.hpp"

namespace star::editor {
    class PanelManager {
      public:
        PanelManager() = default;
        ~PanelManager() = default;

        PanelManager(const PanelManager&) = delete;
        PanelManager& operator=(const PanelManager&) = delete;
        PanelManager(PanelManager&&) = default;
        PanelManager& operator=(PanelManager&&) = default;

        template<typename T, typename... Args>
        T& add(Args&&... args) {
            static_assert(std::is_base_of_v<Panel, T>, "T must inherit from Panel");
            auto panel = std::make_unique<T>(std::forward<Args>(args)...);
            T& added = *panel;
            m_panels.push_back(std::move(panel));
            added.on_attach();
            return added;
        }

        void update_all(f32 dt) const;
        void render_all() const;
        void shutdown();

        [[nodiscard]] const std::vector<std::unique_ptr<Panel>>& panels() const noexcept {
            return m_panels;
        }

      private:
        std::vector<std::unique_ptr<Panel>> m_panels;
    };
} // namespace star::editor
