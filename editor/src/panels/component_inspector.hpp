#pragma once

#include <any>
#include <typeindex>

#include "components/ui_components.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/ecs/entity.hpp"
#include "star/rendering/components/material_instance.hpp"
#include "star/rendering/components/mesh_renderer.hpp"

namespace star::editor {
    class EditorWindow;

    class ComponentInspector {
      public:
        explicit ComponentInspector(EditorWindow& editor) : m_editor(editor) {}

        void draw_components(const ecs::Entity& entity);
        void draw_add_popup(const ecs::Entity& entity) const;

      private:
        [[nodiscard]] const resources::Material* material_of(const ecs::Entity& entity,
                                                             const components::MaterialInstance& instance) const;

        EditorWindow& m_editor;
        ecs::Entity m_edit_entity;
        std::type_index m_edit_type{typeid(void)};
        std::any m_edit_before;
    };
} // namespace star::editor
