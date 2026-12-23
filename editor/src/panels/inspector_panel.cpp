#include "inspector_panel.hpp"

#include <algorithm>
#include <filesystem>
#include <ranges>
#include <utility>

#include "../core/collider_fit.hpp"
#include "../core/commands/entity_commands.hpp"
#include "../core/visuals.hpp"
#include "../editor_window.hpp"
#include "../ui/popups.hpp"
#include "../ui/script_sheet.hpp"
#include "../ui/shader_fields.hpp"
#include "star/animation/components/animator.hpp"
#include "star/animation/components/attachment.hpp"
#include "star/animation/components/morphs.hpp"
#include "star/animation/pose.hpp"
#include "star/audio/components/sound_source.hpp"
#include "star/ecs/entity_path.hpp"
#include "star/ecs/unknown_components.hpp"
#include "star/rendering/components/material_instance.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/rendering/material_property.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/sound/sound.hpp"
#include "star/runtime/collision_meshes.hpp"
#include "star/scene/components/prefab_instance.hpp"
#include "star/scene/morphing.hpp"
#include "star/scene/prefab.hpp"
#include "star/scene/prefab_library.hpp"
#include "star/scene/scene.hpp"

namespace star::editor {
    constexpr f32 SECONDS_BETWEEN_COMPARISONS = 0.25f;
    static const NumberStyle UNIT_STYLE{.step = 0.005f, .min = 0.0f, .max = 1.0f, .decimals = 2};

    static std::vector<const reflection::RuntimeTypeInfo*> component_types() {
        std::vector<const reflection::RuntimeTypeInfo*> types;
        for (const auto& type : reflection::TypeRegistry::instance().all_types())
            if (const auto* info = component_info(type.id);
                info && !ecs::has_flag(info->flags, ecs::RegistrationFlags::Internal))
                types.push_back(&type);
        std::ranges::sort(types, [](const auto* a, const auto* b) {
            const auto rank = [](const auto* type) { return type->name == "Transform" ? 0 : 1; };
            return std::pair{rank(a), a->name} < std::pair{rank(b), b->name};
        });
        return types;
    }

    void InspectorPanel::show_in(ui::Model& model) {
        model.show("kind", m_kind);
        model.show("hint", m_hint);
        model.show("name", m_name);
        model.show("prefab", m_prefab);
        model.show("is_changed", m_is_changed);
        const auto instance = [this] { return scene::instance_of(m_editor.selection().entity()); };
        model.on("apply_prefab", [this, instance] {
            if (*m_is_changed)
                m_editor.apply_prefab(instance());
            m_since_compared = SECONDS_BETWEEN_COMPARISONS;
        });
        model.on("revert_prefab", [this, instance] {
            if (*m_is_changed)
                m_editor.revert_prefab(instance());
            m_since_compared = SECONDS_BETWEEN_COMPARISONS;
        });
        model.show("icon", m_icon);
        model.show("color", m_color);
        model.show("name_key", m_name_key);
        m_sheet.show_in(model);
        model.on("add_component", [this](Rml::Event& event) {
            auto& button = *event.GetCurrentElement();
            const auto origin = ui::origin_of(button);
            open_add_menu({origin.x, origin.y + ui::size_of(button).y + 3.0f * ui::scale_of(button)});
        });
        model.on("save_material", [this] { save_material(); });
        model.show("is_heard", m_is_heard);
        model.on("hear", [this] { m_editor.hear(m_subject.asset); });
    }

    InspectorPanel::Subject InspectorPanel::current_subject() const {
        const auto& selection = m_editor.selection();
        if (const auto* name = selection.asset()) {
            const auto& resources = m_editor.resources();
            if (resources::is_sound(*name)) {
                const auto* sound = resources.get(resources.find<resources::Sound>(*name));
                return {.asset = *name, .clips = sound ? sound->clips.size() : 0};
            }
            const auto* material = resources.get(resources.find<resources::Material>(*name));
            return {.asset = *name,
                    .shader = material ? material->shader : Handle<resources::Shader>{},
                    .shader_revision = m_editor.shader_revision()};
        }
        const auto entity = selection.entity();
        if (!entity.is_valid())
            return {};
        Subject subject{.entity = entity.id(), .code_revision = m_editor.code().revision()};
        if (const auto instance = scene::instance_of(entity); instance.is_valid())
            subject.prefab =
                std::filesystem::path{instance.get<components::PrefabInstance>()->prefab.name}.stem().string();
        if (const auto* animator = entity.get<components::Animator>())
            subject.graph = animator->graph;
        if (const auto* unknown = entity.get<components::UnknownComponents>())
            for (const auto& name : unknown->saved | std::views::keys)
                subject.missing.push_back(name);
        for (const auto* type : component_types())
            if (component_info(type->id)->has(entity))
                subject.components.emplace_back(type->id);
        return subject;
    }

    void InspectorPanel::compare_with_prefab(const f32 delta_time) {
        m_since_compared += delta_time;
        if (m_since_compared < SECONDS_BETWEEN_COMPARISONS)
            return;
        m_since_compared = 0.0f;
        const auto instance = scene::instance_of(m_editor.selection().entity());
        m_is_changed = instance.is_valid() && m_editor.play_state() == PlayState::Editing &&
                       scene::has_changes(m_editor.scene(), instance, m_editor.resources());
    }

    PropertyOwner InspectorPanel::owner_of(const ecs::Entity& entity, const reflection::TypeId type) const {
        const auto* info = component_info(type);
        return {
            .defaults = [this, entity, info]() -> const void* {
                const auto source = m_editor.scene().prefabs().source_of(entity);
                return source.is_valid() && info->has(source) ? info->data(source) : nullptr;
            },
            .path_to =
                [this, entity](const u64 other) {
                    return ecs::path_between(entity, m_editor.scene().world().entity(other));
                },
            .resolve = [this](const resources::AssetId& id) { return m_editor.resources().resolve(id).value_or(id); },
            .names_for = [this, entity, type](const std::string_view) { return names_for(entity, type); }};
    }

    std::vector<std::string> InspectorPanel::names_for(const ecs::Entity& entity, const reflection::TypeId type) const {
        const bool wants_clips = type == reflection::id_of<components::Animator>();
        if (!wants_clips && type != reflection::id_of<components::Attachment>())
            return {};
        auto body = entity;
        while (body.is_valid() && !body.has<components::Animator>())
            body = body.parent();
        const auto* rig = body.is_valid() ? m_editor.resources().get(body.get<components::Animator>()->rig) : nullptr;
        std::vector<std::string> names;
        if (!rig)
            return names;
        if (wants_clips)
            for (const auto& clip : rig->clips)
                names.push_back(clip.name);
        else
            for (const auto& joint : rig->joints)
                names.push_back(joint.name);
        return names;
    }

    void InspectorPanel::update(const f32 delta_time) {
        if (is_visible() && !m_subject.prefab.empty())
            compare_with_prefab(delta_time);
        auto subject = current_subject();
        if (m_is_shown && subject == m_subject) {
            if (is_visible() && m_subject.entity != 0)
                m_editor.mirror_scripts(m_editor.selection().entity());
            if (is_visible())
                m_sheet.refresh();
            m_is_heard = *m_kind == "sound" && m_editor.is_heard(m_subject.asset);
            return;
        }
        if (m_is_shown)
            m_sheet.clear();
        m_is_shown = is_visible();
        if (!m_is_shown)
            return;
        m_subject = std::move(subject);
        if (resources::is_sound(m_subject.asset))
            show_sound(m_subject.asset);
        else if (!m_subject.asset.empty())
            show_material(m_subject.asset);
        else if (m_subject.entity != 0)
            show_entity(m_editor.selection().entity());
        else
            show_nothing("Select an entity, a material or a sound to edit it here.");
        m_sheet.publish();
    }

    void InspectorPanel::show_nothing(std::string hint) {
        m_kind = std::string{};
        m_hint = std::move(hint);
    }

    Edit InspectorPanel::edit_of(const ecs::Entity& entity, const reflection::TypeId type) {
        return {.begin = [this, entity, type] { m_session = {type, clone_component(entity, type)}; },
                .commit =
                    [this, entity, type, label = "change to " + readable_name(runtime_type(type)->name)] {
                        if (!m_session.before.has_value() || m_session.type != type)
                            return;
                        auto after = clone_component(entity, type);
                        if (after.has_value())
                            m_editor.commands().push(std::make_unique<SetComponentCommand>(
                                entity, type, std::exchange(m_session.before, {}), std::move(after), label));
                    }};
    }

    void InspectorPanel::show_entity(const ecs::Entity& entity) {
        const auto visual = visual_of(entity);
        m_kind = "entity";
        m_hint = std::string{};
        m_prefab = m_subject.prefab;
        m_is_changed = false;
        m_since_compared = SECONDS_BETWEEN_COMPARISONS;
        m_icon = std::string{"/icons/"} + visual.icon + ".svg";
        m_color = visual.star_class;
        const Binding<std::string> name{.get = [entity] { return std::string{entity.name()}; },
                                        .set =
                                            [this, entity](const std::string& name) {
                                                m_editor.commands().push(
                                                    std::make_unique<RenameEntityCommand>(entity, name, "Rename"));
                                            }};
        m_name_key = m_sheet.keep([name](Rml::Element& parent) {
            std::vector<std::unique_ptr<Field>> fields;
            fields.push_back(std::make_unique<TextField>(parent, name, Edit::untracked()));
            return fields;
        });

        for (const auto* type : component_types())
            if (component_info(type->id)->has(entity))
                add_component(entity, *type);
        for (const auto& name : m_subject.missing)
            add_missing(entity, name);
    }

    void InspectorPanel::add_missing(const ecs::Entity& entity, const std::string& name) {
        const auto title = readable_name(name);
        const auto remove = [this, entity, name, title] {
            const auto type = reflection::id_of<components::UnknownComponents>();
            auto rest = *entity.get<components::UnknownComponents>();
            rest.saved.erase(name);
            m_editor.commands().push(std::make_unique<SetComponentCommand>(entity, type, clone_component(entity, type),
                                                                           std::move(rest), "Remove " + title));
        };
        m_sheet
            .add_section(title, "file-code", "m",
                         [this, remove, title](const Vector2& at) {
                             m_popups.open_menu(at,
                                                {{.label = "Remove " + title, .action = remove, .icon = "trash-2"}});
                         })
            .properties.add_note("No script has this name. Its values stay in the scene, and return with the script.");
    }

    void InspectorPanel::add_component(const ecs::Entity& entity, const reflection::RuntimeTypeInfo& type) {
        const auto* info = component_info(type.id);
        const auto visual = visual_of_component(type.name);
        const auto title = readable_name(type.name);
        std::function<void(const Vector2&)> open_menu;
        if (!ecs::has_flag(info->flags, ecs::RegistrationFlags::Required))
            open_menu = [this, entity, id = type.id, title, name = std::string{type.name}](const Vector2& at) {
                std::vector<MenuItem> items;
                if (const auto* scripts = m_editor.code().scripts();
                    scripts && std::ranges::contains(scripts->types(), id))
                    items.push_back({.label = "Edit " + title,
                                     .action = [this, name] { m_editor.code().edit(name); },
                                     .icon = "file-code"});
                items.push_back({.label = "Remove " + title,
                                 .action =
                                     [this, entity, id, title] {
                                         m_editor.commands().push(
                                             std::make_unique<RemoveComponentCommand>(entity, id, "Remove " + title));
                                     },
                                 .icon = "trash-2"});
                m_popups.open_menu(at, items);
            };

        auto& section = m_sheet.add_section(title, visual.icon, visual.star_class, std::move(open_menu));
        if (info->is_empty)
            return;
        const auto edit = edit_of(entity, type.id);
        if (type.id == reflection::id_of<components::MeshRenderer>())
            add_mesh_slots(section.properties, entity, edit);
        const bool is_animator = type.id == reflection::id_of<components::Animator>();
        if (is_animator) {
            add_model_slot(section.properties, entity, edit);
            add_graph_slot(section.properties, entity, edit);
        }
        const bool is_source = type.id == reflection::id_of<components::SoundSource>();
        if (is_source)
            add_sound_slot(section.properties, entity, edit);
        const auto own = section.properties.all().size();
        m_sheet.add_type(section, type, [info, entity] { return info->data(entity); }, edit, owner_of(entity, type.id));
        if (is_animator)
            for (auto& property : section.properties.all() | std::views::drop(own))
                if (property.label != "Speed" && property.label != "Playing")
                    property.is_enabled = [entity] { return !entity.get<components::Animator>()->graph.is_valid(); };
        if (is_source) {
            const auto decides = [this, entity] {
                const auto* sound = m_editor.resources().get(entity.get<components::SoundSource>()->sound);
                return !sound || sound->is_plain_file;
            };
            for (auto& property : section.properties.all() | std::views::drop(own))
                if (property.label == "Mixer" || property.label == "Is 3D")
                    property.is_enabled = decides;
                else if (property.label == "Radius" || property.label == "Distance")
                    property.is_enabled = [decides, entity] {
                        return decides() && entity.get<components::SoundSource>()->is_3d;
                    };
        }
        if (type.id == reflection::id_of<components::Collider>())
            add_collider_shape(section.properties, own, entity, edit);
        if (type.id == reflection::id_of<components::Morphs>())
            add_morphs(section.properties, entity, edit);
        if (type.id == reflection::id_of<components::MaterialInstance>())
            add_overrides(section.properties, entity, edit);
    }

    void InspectorPanel::add_mesh_slots(PropertyList& list, const ecs::Entity& entity, const Edit& edit) const {
        const auto& resources = m_editor.resources();
        list.add_asset(
            "Mesh", "box",
            [&resources, entity] { return resources.id_of(entity.get<components::MeshRenderer>()->mesh).name; },
            nullptr);
        auto& material = list.add_asset(
            "Material", "palette",
            [&resources, entity] { return resources.id_of(entity.get<components::MeshRenderer>()->material).name; },
            [this, entity](const std::string& asset) { m_editor.drop_on(entity, asset); });
        material.tip = "Drop a material from the content panel here";
    }

    void InspectorPanel::add_model_slot(PropertyList& list, const ecs::Entity& entity, const Edit& edit) const {
        auto& resources = m_editor.resources();
        auto& model = list.add_asset(
            "Model", "box",
            [&resources, entity] {
                const auto name = resources.id_of(entity.get<components::Animator>()->rig).name;
                return name.substr(0, name.find('#'));
            },
            [&resources, entity, edit](const std::string& asset) {
                const auto rig = resources.load_rig({.name = asset + "#rig"});
                if (!rig)
                    return;
                edit.begin();
                auto* animator = entity.get_mut<components::Animator>();
                animator->rig = *rig;
                const auto& clips = resources.get(*rig)->clips;
                animator->clip = clips.empty() ? std::string{} : clips.front().name;
                edit.commit();
            });
        model.tip = "Drop a model with a skeleton here";
    }

    void InspectorPanel::add_morphs(PropertyList& list, const ecs::Entity& entity, const Edit& edit) const {
        const auto& resources = m_editor.resources();
        const auto names = scene::morph_names(entity, resources);
        for (const auto& name : names) {
            const auto weights = [entity]() -> auto& { return entity.get_mut<components::Morphs>()->weights; };
            const auto animated = [&resources, entity, name] {
                const auto* pose = animation::pose_above(entity).pose;
                const auto* rig = pose ? resources.get(pose->rig) : nullptr;
                const auto morph = rig ? rig->morph(name) : std::nullopt;
                return morph && *morph < pose->morphs.size() ? pose->morphs[*morph] : 0.0f;
            };
            auto& row = list.add_number(name,
                                        {.get =
                                             [weights, animated, name] {
                                                 const auto it = weights().find(name);
                                                 return it != weights().end() ? it->second : animated();
                                             },
                                         .set = [weights, name](const f32& weight) { weights()[name] = weight; }},
                                        UNIT_STYLE, edit);
            row.is_changed = [weights, name] { return weights().contains(name); };
            row.reset = [weights, name, edit] {
                edit.begin();
                weights().erase(name);
                edit.commit();
            };
        }
        if (names.empty())
            list.add_note("The model has no shapes to change.");
    }

    void InspectorPanel::add_graph_slot(PropertyList& list, const ecs::Entity& entity, const Edit& edit) const {
        const auto& resources = m_editor.resources();
        const auto graph_of = [&resources, entity] {
            return resources.id_of(entity.get<components::Animator>()->graph).name;
        };
        auto& slot = list.add_asset("Graph", "workflow", graph_of, [this, entity](const std::string& asset) {
            if (asset.ends_with(project::layout::GRAPH_EXTENSION))
                m_editor.give_graph(entity, asset);
        });
        slot.tip = "Drop an animation graph here, to change between clips with states and blends";
        slot.is_changed = [entity] { return entity.get<components::Animator>()->graph.is_valid(); };
        slot.reset = [entity, edit] {
            edit.begin();
            entity.get_mut<components::Animator>()->graph = {};
            edit.commit();
        };
        const auto open = [this](const std::string& asset) {
            m_editor.open_asset(m_editor.projects().active()->resolve(asset));
        };
        if (!graph_of().empty())
            list.add_button("Open the graph", [open, graph_of] { open(graph_of()); });
        else if (entity.get<components::Animator>()->rig.is_valid())
            list.add_button("New graph", [this, entity, open] {
                const auto& now = *entity.get<components::Animator>();
                const auto asset = m_editor.create_graph(m_editor.resources().id_of(now.rig), now.clip);
                if (asset.empty())
                    return;
                m_editor.give_graph(entity, asset);
                open(asset);
            });
    }

    void InspectorPanel::add_collider_shape(PropertyList& list, const std::size_t own, const ecs::Entity& entity,
                                            const Edit& edit) const {
        using physics::ColliderShape;
        auto& resources = m_editor.resources();
        const auto shape_is = [entity](const std::initializer_list<ColliderShape> shapes) {
            return [entity, wanted = std::vector<ColliderShape>{shapes}] {
                return std::ranges::contains(wanted, entity.get<components::Collider>()->shape);
            };
        };
        for (auto& property : list.all() | std::views::drop(own))
            if (property.label == "Half size")
                property.is_enabled = shape_is({ColliderShape::Box});
            else if (property.label == "Radius")
                property.is_enabled = shape_is({ColliderShape::Sphere, ColliderShape::Capsule});
            else if (property.label == "Half height")
                property.is_enabled = shape_is({ColliderShape::Capsule});

        auto& slot = list.add_asset(
            "Mesh", "box",
            [&resources, entity] {
                const auto own_mesh = entity.get<components::Collider>()->mesh;
                std::vector<physics::PlacedMesh> shown;
                if (!own_mesh.is_valid())
                    runtime::meshes_shown_by(entity, shown);
                return resources.id_of(shown.empty() ? own_mesh : shown.front().mesh).name;
            },
            [this, &resources, entity, edit](const std::string& asset) {
                const auto mesh = resources.load_mesh({.name = asset + "#m0_p0"});
                if (!mesh) {
                    m_editor.notifications().error("The mesh was not used", describe(mesh.error()));
                    return;
                }
                edit.begin();
                entity.get_mut<components::Collider>()->mesh = *mesh;
                edit.commit();
            });
        slot.tip = "Drop a simpler model here to collide with it instead of the mesh that shows";
        slot.is_enabled = shape_is({ColliderShape::Hull, ColliderShape::Mesh});
        slot.is_changed = [entity] { return entity.get<components::Collider>()->mesh.is_valid(); };
        slot.reset = [entity, edit] {
            edit.begin();
            entity.get_mut<components::Collider>()->mesh = {};
            edit.commit();
        };
        list.add_button("Fit to the mesh", [&resources, entity, edit] {
            edit.begin();
            auto* collider = entity.get_mut<components::Collider>();
            *collider = fitted_to_mesh(entity, *collider, resources);
            edit.commit();
        });
    }

    void InspectorPanel::add_sound_slot(PropertyList& list, const ecs::Entity& entity, const Edit& edit) const {
        const auto& resources = m_editor.resources();
        auto& slot = list.add_asset(
            "Sound", "volume-2",
            [&resources, entity] { return resources.id_of(entity.get<components::SoundSource>()->sound).name; },
            [this, entity](const std::string& asset) {
                if (resources::is_sound(asset))
                    m_editor.give_sound(entity, asset);
            });
        slot.tip = "Drop a sound here. A .starsound decides its own mixer and how far it is heard";
        slot.is_changed = [entity] { return entity.get<components::SoundSource>()->sound.is_valid(); };
        slot.reset = [entity, edit] {
            edit.begin();
            entity.get_mut<components::SoundSource>()->sound = {};
            edit.commit();
        };
    }

    void InspectorPanel::add_overrides(PropertyList& list, const ecs::Entity& entity, const Edit& edit) const {
        const auto find = [entity](const std::string_view name) -> Vector4* {
            for (auto& property : entity.get_mut<components::MaterialInstance>()->parameters)
                if (property.name == name)
                    return std::get_if<Vector4>(&property.value);
            return nullptr;
        };
        const auto base = [this, entity]() -> const resources::Material* {
            const auto& resources = m_editor.resources();
            const auto own = entity.get<components::MaterialInstance>()->material;
            const auto* renderer = entity.get<components::MeshRenderer>();
            return resources.get(own.is_valid() || !renderer ? own : renderer->material);
        };
        const auto value_of = [find](const std::string_view name, const Vector4& fallback) {
            const auto* value = find(name);
            return value ? *value : fallback;
        };
        const auto set = [entity, find](const std::string_view name, const Vector4& value) {
            if (auto* existing = find(name))
                *existing = value;
            else
                entity.get_mut<components::MaterialInstance>()->parameters.push_back({std::string{name}, value});
        };

        list.add_color("Albedo",
                       {.get =
                            [value_of, base] {
                                const auto* material = base();
                                return value_of(rendering::uniforms::BASE_COLOR,
                                                material ? material->albedo_color : Vector4{1.0f, 1.0f, 1.0f, 1.0f});
                            },
                        .set = [set](const Vector4& color) { set(rendering::uniforms::BASE_COLOR, color); }},
                       true, edit);

        const auto surface = [value_of, base] {
            const auto* material = base();
            return value_of(rendering::uniforms::MATERIAL_PARAMS,
                            material ? Vector4{material->metallic, material->roughness, 0.0f, 0.0f}
                                     : Vector4{0.0f, 0.5f, 0.0f, 0.0f});
        };
        const auto part = [surface, set](f32 Vector4::* member) {
            return Binding<f32>{.get = [surface, member] { return surface().*member; },
                                .set =
                                    [surface, set, member](const f32& value) {
                                        auto whole = surface();
                                        whole.*member = value;
                                        set(rendering::uniforms::MATERIAL_PARAMS, whole);
                                    }};
        };
        list.add_number("Metallic", part(&Vector4::x), UNIT_STYLE, edit);
        list.add_number("Roughness", part(&Vector4::y), UNIT_STYLE, edit);

        list.add_button("Use the material as it is", [entity, edit] {
            edit.begin();
            entity.get_mut<components::MaterialInstance>()->parameters.clear();
            edit.commit();
        });
    }

    static std::unique_ptr<Command> add_command(const ecs::Entity& entity, const reflection::TypeId type,
                                                const std::string& label, const resources::ResourceManager& resources) {
        auto add = std::make_unique<AddComponentCommand>(entity, type, label);
        if (type != reflection::id_of<components::Collider>())
            return add;
        std::vector<std::unique_ptr<Command>> steps;
        steps.push_back(std::move(add));
        steps.push_back(std::make_unique<SetComponentCommand>(entity, type, components::Collider{},
                                                              first_collider(entity, resources), label));
        return std::make_unique<GroupCommand>(std::move(steps), label);
    }

    void InspectorPanel::open_add_menu(const Vector2& at) const {
        const auto entity = m_editor.selection().entity();
        std::vector<MenuItem> items;
        for (const char* category : {"Rendering", "Animation", "Physics", "Sound", "Interface", "Scripts"}) {
            MenuItem group{.label = category};
            for (const auto* type : component_types()) {
                const auto* info = component_info(type->id);
                if (ecs::has_flag(info->flags, ecs::RegistrationFlags::Hidden) || info->has(entity) ||
                    category_of_component(type->name) != category)
                    continue;
                const auto title = readable_name(type->name);
                group.items.push_back({.label = title,
                                       .action =
                                           [this, entity, id = type->id, title] {
                                               m_editor.commands().push(
                                                   add_command(entity, id, "Add " + title, m_editor.resources()));
                                           },
                                       .icon = visual_of_component(type->name).icon});
            }
            if (!group.items.empty())
                items.push_back(std::move(group));
        }
        if (!items.empty())
            items.emplace_back();
        items.push_back(
            {.label = "New script...", .action = [this, at, entity] { m_scripts.open(at, entity); }, .icon = "plus"});
        m_popups.open_menu(at, items);
    }

    void InspectorPanel::show_material(const std::string& name) {
        auto& resources = m_editor.resources();
        const auto handle = resources.load_material({.name = name});
        if (!handle) {
            show_nothing(describe(handle.error()));
            return;
        }
        m_kind = "material";
        m_hint = std::string{};
        m_name = std::filesystem::path{name}.stem().string();
        m_icon = "/icons/palette.svg";
        m_color = "k";

        const auto material = [&resources, handle = *handle]() -> resources::Material& {
            return *resources.get(handle);
        };
        const auto color = [material](Vector4 resources::Material::* member) {
            return Binding<Vector4>{.get = [material, member] { return material().*member; },
                                    .set = [material, member](const Vector4& value) { material().*member = value; }};
        };
        const auto number = [material](f32 resources::Material::* member) {
            return Binding<f32>{.get = [material, member] { return material().*member; },
                                .set = [material, member](const f32& value) { material().*member = value; }};
        };
        const auto edit = Edit::untracked();
        const auto shader = material().shader;
        const bool is_standard = shader == resources.default_shader();
        std::function<void(const Vector2&)> shader_menu;
        if (!is_standard)
            shader_menu = [this, material, &resources](const Vector2& at) {
                m_popups.open_menu(at, {{.label = "Use the standard shader", .action = [material, &resources] {
                                             material().shader = resources.default_shader();
                                             material().inputs = {};
                                         }}});
            };
        auto& look = m_sheet.add_section("Shader", "sparkles", "m", std::move(shader_menu)).properties;
        look.add_asset(
                "Shader", "sparkles",
                [&resources, shader, is_standard] {
                    return is_standard ? std::string{"Standard"} : resources.id_of(shader).name;
                },
                [this, material, &resources](const std::string& asset) {
                    if (!asset.ends_with(project::layout::SHADER_EXTENSION))
                        return;
                    if (const auto loaded = resources.load_shader({.name = asset}))
                        material().shader = *loaded;
                    else
                        m_editor.notifications().error("The shader was not loaded", describe(loaded.error()));
                })
            .tip = "Drop a .starshader file from the project here";
        add_shader_fields(look, resources, shader, [material] { return &material().inputs; }, edit);

        auto& surface = m_sheet.add_section("Surface", "palette", "k").properties;
        surface.add_color("Albedo", color(&resources::Material::albedo_color), true, edit);
        surface.add_number("Metallic", number(&resources::Material::metallic), UNIT_STYLE, edit);
        surface.add_number("Roughness", number(&resources::Material::roughness), UNIT_STYLE, edit);
        surface.add_number("Clearcoat", number(&resources::Material::clearcoat), UNIT_STYLE, edit);
        surface.add_number("Coat roughness", number(&resources::Material::clearcoat_roughness), UNIT_STYLE, edit)
            .is_enabled = [material] { return material().clearcoat > 0.0f; };
        surface.add_color("Emissive", color(&resources::Material::emissive_color), false, edit);
        surface.add_number("Emissive strength", number(&resources::Material::emissive_strength),
                           {.step = 0.05f, .min = 0.0f, .max = 1000.0f}, edit);

        auto& shape = m_sheet.add_section("Transparency", "layers", "k").properties;
        shape.add_choice(
            "Alpha", {"Opaque", "Cut out", "Blend"},
            {.get = [material] { return static_cast<int>(material().alpha_mode); },
             .set = [material](const int& mode) { material().alpha_mode = static_cast<resources::AlphaMode>(mode); }},
            edit);
        shape.add_number("Cutoff", number(&resources::Material::alpha_cutoff), UNIT_STYLE, edit).is_enabled =
            [material] { return material().alpha_mode == resources::AlphaMode::Mask; };
        shape.add_switch("Two sided", {.get = [material] { return material().double_sided; },
                                       .set = [material](const bool& both) { material().double_sided = both; }});

        auto& maps = m_sheet.add_section("Textures", "image", "g").properties;
        const auto texture = [&](const char* label, Handle<resources::Texture> resources::Material::* member) {
            maps.add_asset(
                label, "image", [&resources, material, member] { return resources.id_of(material().*member).name; },
                nullptr);
        };
        texture("Albedo", &resources::Material::albedo_texture);
        texture("Normal", &resources::Material::normal_texture);
        texture("Metal, rough", &resources::Material::metallic_roughness_texture);
        texture("Occlusion", &resources::Material::occlusion_texture);
        texture("Emissive", &resources::Material::emissive_texture);
    }

    void InspectorPanel::show_sound(const std::string& name) {
        auto& resources = m_editor.resources();
        const auto handle = resources.load_sound({.name = name});
        if (!handle) {
            show_nothing(describe(handle.error()));
            return;
        }
        m_kind = "sound";
        m_hint = std::string{};
        m_name = std::filesystem::path{name}.stem().string();
        m_icon = "/icons/audio-waveform.svg";
        m_color = "b";
        m_subject.clips = resources.get(*handle)->clips.size();

        const auto sound = [&resources, handle = *handle]() -> resources::Sound& { return *resources.get(handle); };
        const auto save = [this, &resources, handle = *handle] {
            if (const auto saved = resources.save_sound(handle); !saved)
                m_editor.notifications().error("The sound was not saved", describe(saved.error()));
        };
        const auto load = [this, &resources](const std::string& asset) -> Handle<resources::SoundClip> {
            const auto clip = resources::is_sound_file(asset) ? resources.load_sound_clip({.name = asset})
                                                              : fail(resources::AssetError::Unsupported, asset);
            if (!clip)
                m_editor.notifications().error("The file was not used", describe(clip.error()));
            return clip.value_or({});
        };

        auto& files = m_sheet.add_section("Files", "audio-lines", "b").properties;
        for (std::size_t i = 0; i < m_subject.clips; ++i) {
            auto& slot = files.add_asset(
                std::to_string(i + 1), "audio-lines",
                [&resources, sound, i] {
                    return i < sound().clips.size() ? resources.id_of(sound().clips[i]).name : std::string{};
                },
                [sound, save, load, i](const std::string& asset) {
                    if (const auto clip = load(asset); clip.is_valid()) {
                        sound().clips[i] = clip;
                        save();
                    }
                });
            slot.is_changed = [] { return true; };
            slot.reset = [sound, save, i] {
                sound().clips.erase(sound().clips.begin() + static_cast<std::ptrdiff_t>(i));
                save();
            };
        }
        files
            .add_asset(
                "Add", "plus", [] { return std::string{}; },
                [sound, save, load](const std::string& asset) {
                    if (const auto clip = load(asset); clip.is_valid()) {
                        sound().clips.push_back(clip);
                        save();
                    }
                })
            .tip =
            "Drop a .wav, .ogg, .mp3 or .flac here. Each play picks one of the files, never the same twice in a row";

        auto& types = reflection::TypeRegistry::instance();
        types.register_type<resources::Sound>();
        m_sheet.add_type(m_sheet.add_section("Sound", "volume-2", "b"),
                         *types.find(reflection::id_of<resources::Sound>()), [sound] { return &sound(); },
                         {.begin = [] {}, .commit = save});
    }

    void InspectorPanel::save_material() const {
        auto& resources = m_editor.resources();
        const auto material = resources.load_material({.name = m_subject.asset});
        if (!material)
            return;
        if (const auto saved = resources.save_material(*material, m_subject.asset))
            m_editor.notifications().info("Material saved");
        else
            m_editor.notifications().error("The material was not saved", describe(saved.error()));
    }
} // namespace star::editor
