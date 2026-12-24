#pragma once

#include <any>
#include <functional>
#include <string>
#include <vector>

#include "../studio/preview.hpp"
#include "../ui/panel.hpp"
#include "../ui/properties.hpp"
#include "star/core/handle.hpp"
#include "star/ecs/entity.hpp"

namespace star::resources {
    struct AnimationGraph;
    struct Material;
    struct Shader;
} // namespace star::resources

namespace star::editor {
    class EditorWindow;
    class ScriptSheet;

    class InspectorPanel final : public Panel {
      public:
        InspectorPanel(EditorWindow& editor, const FieldTools& tools, ScriptSheet& scripts)
            : Panel("Inspector", "sliders-horizontal"), m_editor(editor), m_popups(tools.popups), m_scripts(scripts),
              m_sheet(tools), m_preview(editor, tools.popups, "inspector") {}

        [[nodiscard]] std::string view() const override {
            return "inspector";
        }

        void show_in(ui::Model& model) override;
        void update(f32 delta_time) override;

        void draw(const rendering::RenderContext& ctx) {
            m_preview.draw(ctx);
        }

      private:
        struct Subject {
            std::vector<u64> entities;
            std::string asset;
            std::size_t clips{0};
            std::vector<reflection::TypeId> components;
            Handle<resources::Shader> shader;
            u32 shader_revision{0};
            u32 code_revision{0};
            Handle<resources::AnimationGraph> graph;
            std::vector<std::string> missing;
            std::string prefab;

            bool operator==(const Subject&) const = default;
        };

        struct EditSession {
            reflection::TypeId type;
            std::vector<std::any> before;
        };

        [[nodiscard]] Subject current_subject() const;
        void show_nothing(std::string hint);
        void compare_with_prefab(f32 delta_time);
        [[nodiscard]] PropertyOwner owner_of(reflection::TypeId type) const;
        void show_entities();
        void show_name();
        void show_model(const std::string& name);
        void update_preview(f32 delta_time);
        void show_material(const std::string& name);
        void show_sound(const std::string& name);
        void add_component(const reflection::RuntimeTypeInfo& type);
        void add_missing(const ecs::Entity& entity, const std::string& name);
        void add_mesh_slots(PropertyList& list, const Edit& edit) const;
        [[nodiscard]] Slot material_slot(const Edit& edit,
                                         std::function<Handle<resources::Material>&(const ecs::Entity&)> of) const;
        void add_decal_material(PropertyList& list, const Edit& edit) const;
        void add_model_slot(PropertyList& list, const Edit& edit) const;
        void add_morphs(PropertyList& list, const Edit& edit) const;
        void add_graph_slot(PropertyList& list, const Edit& edit) const;
        [[nodiscard]] std::vector<std::string> names_for(reflection::TypeId type, std::string_view field) const;
        void show_joint_kind(PropertyList& list, std::size_t own) const;
        void add_collider_shape(PropertyList& list, std::size_t own, const Edit& edit) const;
        void add_sound_slot(PropertyList& list, const Edit& edit) const;
        void add_ground(PropertyList& list, const Edit& edit) const;
        void add_ground_tools(PropertyList& list) const;
        void add_particle_texture(PropertyList& list, const Edit& edit) const;
        void add_zone_table(PropertyList& list, const Edit& edit) const;
        void add_overrides(PropertyList& list, const Edit& edit) const;
        void open_add_menu(const Vector2& at) const;
        void save_material() const;
        [[nodiscard]] Edit edit_of(reflection::TypeId type);

        using EntityChange = std::function<void(const ecs::Entity&)>;

        void change_each(const std::vector<ecs::Entity>& entities, std::string label, const EntityChange& change) const;
        [[nodiscard]] std::function<void()> edited(const Edit& edit, EntityChange change) const;
        [[nodiscard]] std::function<bool()> any(std::function<bool(const ecs::Entity&)> holds) const;
        [[nodiscard]] std::function<std::string()> name_of(std::function<std::string(const ecs::Entity&)> name) const;
        [[nodiscard]] Binding<f32> number_on_all(const std::function<Binding<f32>(const ecs::Entity&)>& bind) const;

        EditorWindow& m_editor;
        Popups& m_popups;
        ScriptSheet& m_scripts;
        PropertySheet m_sheet;
        Preview m_preview;
        std::filesystem::path m_previewed;
        std::string m_worn;
        f32 m_since_worn{0.0f};
        Subject m_subject;
        std::vector<ecs::Entity> m_entities;
        EditSession m_session;
        bool m_is_shown{false};

        ui::Value<std::string> m_kind;
        ui::Value<std::string> m_hint;
        ui::Value<std::string> m_name;
        ui::Value<std::string> m_prefab;
        ui::Value<bool> m_is_changed{false};
        f32 m_since_compared{0.0f};
        ui::Value<std::string> m_icon;
        ui::Value<std::string> m_color;
        ui::Value<int> m_name_key{0};
        ui::Value<bool> m_is_heard{false};
        ui::Value<std::string> m_action;
    };
} // namespace star::editor
