#include "inspector_panel.hpp"

#include <filesystem>
#include <memory>

#include <imgui.h>

#include "../core/commands/entity_commands.hpp"
#include "../editor_window.hpp"
#include "star/resources/material/material.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::editor {
    void InspectorPanel::on_imgui_render() {
        if (!m_is_open)
            return;

        ImGui::Begin(m_name.c_str(), &m_is_open);

        if (const auto* material = m_editor.selection().material())
            render_material(*material);
        else if (const auto entity = m_editor.selection().entity(); entity.is_valid())
            render_entity(entity);
        else
            render_empty_state();

        ImGui::End();
    }

    void InspectorPanel::render_entity(const ecs::Entity& entity) {
        render_entity_header(entity);

        ImGui::Separator();
        ImGui::Spacing();

        m_components.draw_components(entity);

        ImGui::Spacing();
        m_components.draw_add_popup(entity);
    }

    void InspectorPanel::render_material(const std::string& name) const {
        auto& resources = m_editor.resources();

        ImGui::TextDisabled("Material  ");
        ImGui::SameLine();
        ImGui::TextUnformatted(std::filesystem::path{name}.stem().string().c_str());
        ImGui::Separator();
        ImGui::Spacing();

        const auto handle = resources.load_material({.name = name});
        if (!handle) {
            ImGui::TextWrapped("%s", describe(handle.error()).c_str());
            return;
        }
        auto* material = resources.get(*handle);

        ImGui::ColorEdit4("Albedo", &material->albedo_color.x);
        ImGui::SliderFloat("Metallic", &material->metallic, 0.0f, 1.0f);
        ImGui::SliderFloat("Roughness", &material->roughness, 0.0f, 1.0f);
        ImGui::ColorEdit4("Emissive", &material->emissive_color.x, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR);

        const std::string texture = resources.id_of(material->albedo_texture).name;
        ImGui::Spacing();
        ImGui::TextDisabled("Albedo Texture: %s", texture.empty() ? "(none)" : texture.c_str());

        ImGui::Spacing();
        ImGui::Separator();
        if (ImGui::Button("Save", ImVec2(120.0f, 0.0f))) {
            if (const auto saved = resources.save_material(*handle, name))
                m_editor.notifications().info("Material saved");
            else
                m_editor.notifications().error("The material was not saved", describe(saved.error()));
        }
    }

    void InspectorPanel::render_entity_header(const ecs::Entity& entity) const {
        ImGui::TextDisabled("Entity  ");
        ImGui::SameLine();

        static char name_buf[256]{};
        std::snprintf(name_buf, sizeof(name_buf), "%s", std::string{entity.name()}.c_str());
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::InputText("##name", name_buf, sizeof(name_buf), ImGuiInputTextFlags_EnterReturnsTrue)) {
            m_editor.commands().push(std::make_unique<RenameEntityCommand>(entity, name_buf, "Rename Entity"));
        }
    }

    void InspectorPanel::render_empty_state() {
        const float w = ImGui::GetWindowWidth();
        const float h = ImGui::GetWindowHeight();
        constexpr auto msg = "Nothing selected";
        const float tw = ImGui::CalcTextSize(msg).x;
        ImGui::SetCursorPos({(w - tw) * 0.5f, h * 0.5f});
        ImGui::TextDisabled("%s", msg);
    }
} // namespace star::editor
