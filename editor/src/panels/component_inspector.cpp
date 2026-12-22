#include "component_inspector.hpp"

#include <string>
#include <string_view>

#include <imgui.h>

#include "../core/commands/entity_commands.hpp"
#include "../core/icon_registry.hpp"
#include "../editor_window.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::editor {
    struct ComponentVisual {
        const char* icon;
        ImVec4 tint;
    };

    ComponentVisual visual_for_component(const std::string_view name) {
        if (name == "Transform")
            return {"axis-3d", ImVec4(0.85f, 0.85f, 0.9f, 1.0f)};
        if (name == "MeshRenderer")
            return {"box", ImVec4(0.72f, 0.62f, 1.0f, 1.0f)};
        if (name == "MaterialInstance")
            return {"palette", ImVec4(1.0f, 0.68f, 0.35f, 1.0f)};
        if (name == "Camera")
            return {"camera", ImVec4(0.45f, 0.78f, 0.95f, 1.0f)};
        if (name == "Light")
            return {"lightbulb", ImVec4(0.98f, 0.82f, 0.4f, 1.0f)};
        if (name == "Atmosphere")
            return {"sun", ImVec4(0.95f, 0.78f, 0.5f, 1.0f)};
        if (name == "RigidBody" || name == "Collider")
            return {"component", ImVec4(0.6f, 0.85f, 0.7f, 1.0f)};
        return {"component", ImVec4(0.78f, 0.78f, 0.82f, 1.0f)};
    }

    void ComponentInspector::draw_components(const ecs::Entity& entity) {
        if (m_edit_entity != entity)
            m_edit_before.reset();

        const auto& type_registry = star::reflection::TypeRegistry::instance();
        for (const auto& type_info : type_registry.all_types()) {
            const auto* ecs = type_registry.extension<ecs::EcsComponentInfo>(type_info.type);
            if (!ecs || !ecs->has(entity))
                continue;

            const bool can_remove = !ecs::has_flag(ecs->flags, ecs::RegistrationFlags::Required);

            constexpr ImGuiTreeNodeFlags header_flags = ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_Framed |
                                                        ImGuiTreeNodeFlags_SpanAvailWidth |
                                                        ImGuiTreeNodeFlags_AllowOverlap;

            const ComponentVisual visual = visual_for_component(type_info.name);
            const std::string header_label = "     " + std::string(type_info.name);
            const bool open = ImGui::CollapsingHeader(header_label.c_str(), header_flags);

            const ImVec2 rect_min = ImGui::GetItemRectMin();
            const float row_h = ImGui::GetItemRectSize().y;
            const float icon_sz = ImGui::GetTextLineHeight();
            const float icon_x = rect_min.x + ImGui::GetTreeNodeToLabelSpacing();
            const float icon_y = rect_min.y + (row_h - icon_sz) * 0.5f;
            ImGui::GetWindowDrawList()->AddImage(m_editor.icons().icon(visual.icon), {icon_x, icon_y},
                                                 {icon_x + icon_sz, icon_y + icon_sz}, {0, 0}, {1, 1},
                                                 ImGui::ColorConvertFloat4ToU32(visual.tint));

            if (can_remove && ImGui::BeginPopupContextItem()) {
                if (ImGui::MenuItem("Remove Component"))
                    m_editor.commands().push(
                        std::make_unique<RemoveComponentCommand>(entity, type_info.type, std::string{type_info.name}));
                ImGui::EndPopup();
            }

            if (!open)
                continue;

            ImGui::PushID(type_info.name.data());
            if (void* ptr = ecs->data(entity)) {
                const bool tracking_before =
                    m_edit_before.has_value() && m_edit_entity == entity && m_edit_type == type_info.type;

                std::any before_candidate;
                if (!tracking_before && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
                    before_candidate = clone_component(entity, type_info.type);

                const ui::FieldsResult result = ui::fields(type_info, ptr);

                if (result.activated) {
                    m_edit_entity = entity;
                    m_edit_type = type_info.type;
                    m_edit_before = before_candidate.has_value() ? std::move(before_candidate)
                                                                 : clone_component(entity, type_info.type);
                }

                const bool tracking =
                    m_edit_before.has_value() && m_edit_entity == entity && m_edit_type == type_info.type;

                if (tracking && (result.committed || result.changed)) {
                    std::any after = clone_component(entity, type_info.type);
                    if (after.has_value())
                        m_editor.commands().push(std::make_unique<SetComponentCommand>(
                            entity, type_info.type, std::exchange(m_edit_before, {}), std::move(after),
                            std::string{type_info.name}));
                }

                if (type_info.name == "MaterialInstance") {
                    auto* inst = static_cast<components::MaterialInstance*>(ptr);
                    ui::material_instance(*inst, material_of(entity, *inst));
                }
            }
            ImGui::PopID();
            ImGui::Spacing();
        }
    }

    void ComponentInspector::draw_add_popup(const ecs::Entity& entity) const {
        if (ImGui::Button("Add Component", {-1.0f, 0.0f}))
            ImGui::OpenPopup("##AddComponent");

        if (!ImGui::BeginPopup("##AddComponent"))
            return;

        ImGui::TextDisabled("Components");
        ImGui::Separator();

        bool any = false;
        const auto& type_registry = star::reflection::TypeRegistry::instance();
        for (const auto& type_info : type_registry.all_types()) {
            const auto* ecs = type_registry.extension<ecs::EcsComponentInfo>(type_info.type);
            if (!ecs || ecs::has_flag(ecs->flags, ecs::RegistrationFlags::Hidden))
                continue;
            if (ecs->has(entity))
                continue;

            if (ImGui::MenuItem(type_info.name.data())) {
                m_editor.commands().push(
                    std::make_unique<AddComponentCommand>(entity, type_info.type, std::string{type_info.name}));
                ImGui::CloseCurrentPopup();
            }
            any = true;
        }

        if (!any)
            ImGui::TextDisabled("(all components present)");

        ImGui::EndPopup();
    }

    const resources::Material* ComponentInspector::material_of(const ecs::Entity& entity,
                                                               const components::MaterialInstance& instance) const {
        const auto& resources = m_editor.resources();
        if (instance.material.is_valid())
            return resources.get(instance.material);
        const auto* renderer = entity.get<components::MeshRenderer>();
        return renderer ? resources.get(renderer->material) : nullptr;
    }
} // namespace star::editor
