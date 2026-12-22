#include "hierarchy_panel.hpp"

#include <memory>

#include <imgui.h>

#include "../core/commands/entity_commands.hpp"
#include "../core/entity_presets.hpp"
#include "../core/icon_registry.hpp"
#include "../editor_window.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/rendering/components/light.hpp"
#include "star/rendering/components/mesh_renderer.hpp"

namespace star::editor {
    struct EntityVisual {
        const char* icon;
        ImVec4 tint;
    };

    EntityVisual visual_for_entity(const ecs::Entity& entity) {
        if (entity.has<components::Camera>())
            return {"camera", ImVec4(0.45f, 0.78f, 0.95f, 1.0f)};
        if (entity.has<components::Light>())
            return {"lightbulb", ImVec4(0.98f, 0.82f, 0.4f, 1.0f)};
        if (entity.has<components::MeshRenderer>())
            return {"box", ImVec4(0.72f, 0.62f, 1.0f, 1.0f)};
        return {"circle-dashed", ImVec4(0.62f, 0.62f, 0.66f, 1.0f)};
    }

    void HierarchyPanel::on_imgui_render() {
        if (!m_is_open)
            return;

        ImGui::Begin(m_name.c_str(), &m_is_open);

        render_search_bar();
        ImGui::Separator();

        render_entity_list();
        render_context_menu();

        ImGui::End();
    }

    void HierarchyPanel::render_search_bar() {
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputTextWithHint("##Search", "Search entities...", m_filter.InputBuf, sizeof(m_filter.InputBuf)))
            m_filter.Build();
    }

    void HierarchyPanel::render_entity_list() {
        ImGui::BeginChild("EntityList", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar);

        const auto root = m_editor.scene().root();
        if (m_filter.IsActive())
            render_matches(root);
        else
            for (const auto& entity : root.children())
                render_entity_node(entity);

        ImGui::EndChild();
    }

    void HierarchyPanel::render_matches(const ecs::Entity& parent) {
        for (const auto& entity : parent.children()) {
            if (m_filter.PassFilter(std::string{entity.name()}.c_str()) &&
                render_entity_row(entity, ImGuiTreeNodeFlags_Leaf))
                ImGui::TreePop();
            if (entity.is_valid())
                render_matches(entity);
        }
    }

    void HierarchyPanel::render_entity_node(const ecs::Entity& entity) {
        const auto shape = entity.has_children() ? ImGuiTreeNodeFlags_OpenOnArrow : ImGuiTreeNodeFlags_Leaf;
        if (!render_entity_row(entity, shape))
            return;

        if (entity.is_valid())
            for (const auto& child : entity.children())
                render_entity_node(child);
        ImGui::TreePop();
    }

    bool HierarchyPanel::render_entity_row(const ecs::Entity& entity, const ImGuiTreeNodeFlags shape) {
        ImGuiTreeNodeFlags node_flags = shape | ImGuiTreeNodeFlags_SpanAvailWidth;
        if (entity == m_editor.selection().entity())
            node_flags |= ImGuiTreeNodeFlags_Selected;

        const bool node_open = ImGui::TreeNodeEx(reinterpret_cast<void*>(static_cast<intptr_t>(entity.id())),
                                                 node_flags, "         %s", std::string{entity.name()}.c_str());

        const auto [icon, tint] = visual_for_entity(entity);
        const ImVec2 rect_min = ImGui::GetItemRectMin();
        const float row_h = ImGui::GetItemRectSize().y;
        const float icon_sz = ImGui::GetTextLineHeight();
        const float icon_x = rect_min.x + ImGui::GetTreeNodeToLabelSpacing();
        const float icon_y = rect_min.y + (row_h - icon_sz) * 0.5f;
        ImGui::GetWindowDrawList()->AddImage(m_editor.icons().icon(icon), {icon_x, icon_y},
                                             {icon_x + icon_sz, icon_y + icon_sz}, {0, 0}, {1, 1},
                                             ImGui::ColorConvertFloat4ToU32(tint));

        if (ImGui::IsItemClicked())
            m_editor.selection().select(entity);

        if (ImGui::BeginPopupContextItem()) {
            if (ImGui::MenuItem("Delete Entity"))
                m_editor.commands().push(
                    std::make_unique<DestroyEntityCommand>(m_editor.scene().world(), entity, "Delete Entity"));
            ImGui::EndPopup();
        }

        return node_open;
    }

    void HierarchyPanel::render_context_menu() {
        if (ImGui::BeginPopupContextWindow("HierarchyContextMenu",
                                           ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)) {
            if (ImGui::MenuItem("Create Empty Entity"))
                create_empty_entity();
            if (ImGui::MenuItem("Create Camera"))
                create_camera_entity();
            ImGui::Separator();
            if (ImGui::MenuItem("Import glTF..."))
                m_editor.open_file_dialog(FileRequest::Model);
            ImGui::EndPopup();
        }
    }

    void HierarchyPanel::create_empty_entity() {
        auto& scene = m_editor.scene();
        m_editor.commands().push(std::make_unique<CreateEntityCommand>(scene.world(), "Entity", scene.root(),
                                                                       "Create Entity", empty_entity_components()));
    }

    void HierarchyPanel::create_camera_entity() {
        auto& scene = m_editor.scene();
        m_editor.commands().push(std::make_unique<CreateEntityCommand>(
            scene.world(), "Camera", scene.root(), "Create Camera", camera_components(scene.world())));
    }
} // namespace star::editor
