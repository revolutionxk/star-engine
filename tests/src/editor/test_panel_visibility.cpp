#include <imgui.h>
#include <imgui_internal.h>

#include <catch2/catch_test_macros.hpp>

#include "panels/game_panel.hpp"

using namespace star;

class HeadlessImGui {
  public:
    HeadlessImGui() {
        ImGui::CreateContext();
        auto& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = {800.0f, 600.0f};
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    }

    ~HeadlessImGui() {
        for (ImTextureData* texture : ImGui::GetPlatformIO().Textures)
            texture->SetStatus(ImTextureStatus_Destroyed);
        ImGui::DestroyContext();
    }

    HeadlessImGui(const HeadlessImGui&) = delete;
    HeadlessImGui& operator=(const HeadlessImGui&) = delete;
};

static void draw_docked_with_console(editor::GamePanel& game, const char* selected_tab) {
    for (u32 frame = 0; frame < 4; ++frame) {
        ImGui::NewFrame();
        const ImGuiID dockspace = ImGui::GetID("Dockspace");
        if (!ImGui::DockBuilderGetNode(dockspace)) {
            ImGui::DockBuilderAddNode(dockspace, ImGuiDockNodeFlags_DockSpace);
            ImGui::DockBuilderSetNodeSize(dockspace, {800.0f, 600.0f});
            ImGui::DockBuilderDockWindow("Game", dockspace);
            ImGui::DockBuilderDockWindow("Console", dockspace);
            ImGui::DockBuilderFinish(dockspace);
        }
        ImGui::DockSpaceOverViewport(dockspace);

        game.on_imgui_render();
        ImGui::Begin("Console");
        ImGui::End();
        ImGui::SetWindowFocus(selected_tab);
        ImGui::Render();
    }
}

TEST_CASE("A panel knows when another tab hides it", "[editor][panels]") {
    const HeadlessImGui imgui;
    editor::GamePanel game;

    draw_docked_with_console(game, "Game");
    CHECK(game.is_visible());

    draw_docked_with_console(game, "Console");
    CHECK_FALSE(game.is_visible());

    draw_docked_with_console(game, "Game");
    CHECK(game.is_visible());

    game.set_open(false);
    CHECK_FALSE(game.is_visible());
}
