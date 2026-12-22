#pragma once

#include <functional>
#include <vector>

#include <imgui_internal.h>

#include "star/imgui/imgui_platform_backend.hpp"
#include "star/imgui/imgui_renderer.hpp"
#include "star/rendering/render_pass.hpp"

namespace star::platform {
    class Window;
} // namespace star::platform

namespace star::rendering {
    class ImGuiRenderPass final : public IRenderPass {
      public:
        ImGuiRenderPass(std::unique_ptr<platform::IImGuiPlatformBackend> platform_backend,
                        std::unique_ptr<platform::IImGuiRenderer> renderer);
        ~ImGuiRenderPass() override;

        [[nodiscard]] std::string_view name() const override {
            return "ImGuiRenderPass";
        }

        [[nodiscard]] u8 priority() const override {
            return 250;
        }

        [[nodiscard]] PassScope scope() const override {
            return PassScope::Global;
        }

        [[nodiscard]] std::vector<std::string_view> dependencies() const override {
            return {"Debug"};
        }

        void pre_render(const FrameContext& frame) override;
        void render(const RenderContext& ctx) override;
        void post_render(const FrameContext& frame) override;
        void on_resize(u32 width, u32 height) override;

        using ImGuiCallback = std::function<void()>;

        void add_imgui_callback(ImGuiCallback callback) {
            m_imgui_callbacks.push_back(std::move(callback));
        }

        void clear_imgui_callbacks() {
            m_imgui_callbacks.clear();
        }

        static void setup_style();
        void apply_dpi_scale(f32 density);

        void set_window(const platform::Window* window);

        void show_on(std::vector<platform::ImGuiScreen> sides) {
            m_sides = std::move(sides);
        }

      private:
        ImGuiContext* m_context = nullptr;
        std::unique_ptr<platform::IImGuiPlatformBackend> m_platform_backend;
        std::unique_ptr<platform::IImGuiRenderer> m_renderer;
        bool m_initialized = false;
        std::vector<ImGuiCallback> m_imgui_callbacks;
        std::vector<platform::ImGuiScreen> m_sides;
        platform::ImGuiScreen m_main;
    };
} // namespace star::rendering
