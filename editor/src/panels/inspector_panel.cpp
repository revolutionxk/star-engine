#include "inspector_panel.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <random>
#include <ranges>
#include <utility>

#include "../core/asset_kinds.hpp"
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
#include "star/physics/components/joint.hpp"
#include "star/project/project.hpp"
#include "star/rendering/components/decal.hpp"
#include "star/rendering/components/image_zone.hpp"
#include "star/rendering/components/light.hpp"
#include "star/rendering/components/material_instance.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/rendering/components/particles.hpp"
#include "star/rendering/material_property.hpp"
#include "star/resources/material_asset.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/sound/sound.hpp"
#include "star/scene/collision_meshes.hpp"
#include "star/scene/components/prefab_instance.hpp"
#include "star/scene/components/terrain.hpp"
#include "star/scene/morphing.hpp"
#include "star/scene/prefab.hpp"
#include "star/scene/prefab_library.hpp"
#include "star/scene/scene.hpp"

namespace star::editor {
    constexpr f32 SECONDS_BETWEEN_COMPARISONS = 0.25f;
    constexpr u32 NEW_TERRAIN_PATCHES = 8;
    constexpr const char* FIRST_MESH = "#m0_p0";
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
        m_preview.show_in(model);
        model.show("action", m_action);
        model.on("open_asset", [this] { m_editor.open_asset(m_editor.projects().active()->resolve(m_subject.asset)); });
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
        const auto entities = selection.entities();
        if (entities.empty())
            return {};
        const auto& entity = entities.back();
        const bool is_only = entities.size() == 1;
        Subject subject{.code_revision = m_editor.code().revision()};
        std::ranges::transform(entities, std::back_inserter(subject.entities), &ecs::Entity::id);
        if (const auto instance = scene::instance_of(entity); is_only && instance.is_valid())
            subject.prefab =
                std::filesystem::path{instance.get<components::PrefabInstance>()->prefab.name}.stem().string();
        if (const auto* animator = entity.get<components::Animator>())
            subject.graph = animator->graph;
        if (const auto* unknown = is_only ? entity.get<components::UnknownComponents>() : nullptr)
            for (const auto& name : unknown->saved | std::views::keys)
                subject.missing.push_back(name);
        for (const auto* type : component_types())
            if (std::ranges::all_of(entities, component_info(type->id)->has))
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

    PropertyOwner InspectorPanel::owner_of(const reflection::TypeId type) const {
        const auto* info = component_info(type);
        return {
            .defaults = [this, info](const std::size_t subject) -> const void* {
                const auto source = m_editor.scene().prefabs().source_of(m_entities[subject]);
                return source.is_valid() && info->has(source) ? info->data(source) : nullptr;
            },
            .path_to =
                [this](const std::size_t subject, const u64 other) {
                    return ecs::path_between(m_entities[subject], m_editor.scene().world().entity(other));
                },
            .go_to =
                [this](const std::string& path) {
                    const auto entity = ecs::find_by_path(m_editor.scene().root(), m_entities.front(), path);
                    if (entity.is_valid())
                        m_editor.selection().select(entity);
                },
            .resolve = [this](const resources::AssetId& id) { return m_editor.resources().resolve(id).value_or(id); },
            .names_for = [this, type](const std::string_view field) { return names_for(type, field); }};
    }

    std::vector<std::string> InspectorPanel::names_for(const reflection::TypeId type,
                                                       const std::string_view field) const {
        if (field == "layer")
            return m_editor.projects().active()->settings().collision_layers.names();
        const bool wants_clips = type == reflection::id_of<components::Animator>();
        if (!wants_clips && type != reflection::id_of<components::Attachment>())
            return {};
        auto body = m_entities.front();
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
        update_preview(delta_time);
        auto subject = current_subject();
        if (m_is_shown && subject == m_subject) {
            if (is_visible())
                for (const auto& entity : m_entities)
                    m_editor.mirror_scripts(entity);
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
        m_entities = m_editor.selection().entities();
        std::ranges::reverse(m_entities);
        if (resources::is_sound(m_subject.asset))
            show_sound(m_subject.asset);
        else if (m_subject.asset.ends_with(project::layout::MATERIAL_EXTENSION))
            show_material(m_subject.asset);
        else if (!m_subject.asset.empty())
            show_model(m_subject.asset);
        else if (!m_entities.empty())
            show_entities();
        else
            show_nothing("Select an entity, a model, a material or a sound to see it here.");
        m_sheet.publish();
    }

    void InspectorPanel::show_nothing(std::string hint) {
        m_kind = std::string{};
        m_hint = std::move(hint);
    }

    void InspectorPanel::change_each(const std::vector<ecs::Entity>& entities, std::string label,
                                     const EntityChange& change) const {
        m_editor.commands().group(std::move(label), [&] { std::ranges::for_each(entities, change); });
    }

    std::function<void()> InspectorPanel::edited(const Edit& edit, EntityChange change) const {
        return [this, edit, change = std::move(change)] {
            edit.begin();
            std::ranges::for_each(m_entities, change);
            edit.commit();
        };
    }

    std::function<bool()> InspectorPanel::any(std::function<bool(const ecs::Entity&)> holds) const {
        return [this, holds = std::move(holds)] { return std::ranges::any_of(m_entities, holds); };
    }

    std::function<std::string()> InspectorPanel::name_of(std::function<std::string(const ecs::Entity&)> name) const {
        std::vector<Binding<std::string>> names;
        for (const auto& entity : m_entities)
            names.push_back({.get = [name, entity] { return name(entity); }});
        return name_on_all(on_all(std::move(names)));
    }

    Binding<f32> InspectorPanel::number_on_all(const std::function<Binding<f32>(const ecs::Entity&)>& bind) const {
        std::vector<Binding<f32>> numbers;
        std::ranges::transform(m_entities, std::back_inserter(numbers), bind);
        return on_all(std::move(numbers));
    }

    Edit InspectorPanel::edit_of(const reflection::TypeId type) {
        return {.begin =
                    [this, type] {
                        m_session = {type, {}};
                        for (const auto& entity : m_entities)
                            m_session.before.push_back(clone_component(entity, type));
                    },
                .commit =
                    [this, type, label = "change to " + readable_name(runtime_type(type)->name)] {
                        if (m_session.type != type || m_session.before.size() != m_entities.size())
                            return;
                        m_editor.commands().group(label, [&] {
                            for (std::size_t i = 0; i < m_entities.size(); ++i)
                                if (auto after = clone_component(m_entities[i], type); after.has_value())
                                    m_editor.commands().push(std::make_unique<SetComponentCommand>(
                                        m_entities[i], type, std::move(m_session.before[i]), std::move(after), label));
                        });
                        m_session.before.clear();
                    }};
    }

    void InspectorPanel::show_name() {
        const auto entity = m_entities.front();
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
    }

    void InspectorPanel::show_entities() {
        const bool is_only = m_entities.size() == 1;
        const auto visual = is_only ? visual_of(m_entities.front()) : Visual{"boxes", "k"};
        m_kind = is_only ? "entity" : "entities";
        m_hint = std::string{};
        m_prefab = m_subject.prefab;
        m_is_changed = false;
        m_since_compared = SECONDS_BETWEEN_COMPARISONS;
        m_icon = std::string{"/icons/"} + visual.icon + ".svg";
        m_color = visual.star_class;
        if (is_only)
            show_name();
        else
            m_name = std::to_string(m_entities.size()) + " entities";

        for (const auto* type : component_types())
            if (std::ranges::contains(m_subject.components, type->id))
                add_component(*type);
        for (const auto& name : m_subject.missing)
            add_missing(m_entities.front(), name);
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

    void InspectorPanel::add_component(const reflection::RuntimeTypeInfo& type) {
        const auto* info = component_info(type.id);
        const auto visual = visual_of_component(type.name);
        const auto title = readable_name(type.name);
        const auto entity = m_entities.front();
        std::function<void(const Vector2&)> open_menu;
        if (!ecs::has_flag(info->flags, ecs::RegistrationFlags::Required))
            open_menu = [this, entities = m_entities, id = type.id, title,
                         name = std::string{type.name}](const Vector2& at) {
                std::vector<MenuItem> items;
                if (const auto* scripts = m_editor.code().scripts();
                    scripts && std::ranges::contains(scripts->types(), id))
                    items.push_back({.label = "Edit " + title,
                                     .action = [this, name] { m_editor.code().edit(name); },
                                     .icon = "file-code"});
                items.push_back({.label = "Remove " + title,
                                 .action =
                                     [this, entities, id, label = "Remove " + title] {
                                         change_each(entities, label, [&](const ecs::Entity& entity) {
                                             m_editor.commands().push(
                                                 std::make_unique<RemoveComponentCommand>(entity, id, label));
                                         });
                                     },
                                 .icon = "trash-2"});
                m_popups.open_menu(at, items);
            };

        auto& section = m_sheet.add_section(title, visual.icon, visual.star_class, std::move(open_menu));
        if (info->is_empty)
            return;
        const auto edit = edit_of(type.id);
        if (type.id == reflection::id_of<components::MeshRenderer>())
            add_mesh_slots(section.properties, edit);
        const bool is_animator = type.id == reflection::id_of<components::Animator>();
        if (is_animator) {
            add_model_slot(section.properties, edit);
            add_graph_slot(section.properties, edit);
        }
        if (type.id == reflection::id_of<components::Decal>())
            add_decal_material(section.properties, edit);
        const bool is_source = type.id == reflection::id_of<components::SoundSource>();
        if (is_source)
            add_sound_slot(section.properties, edit);
        const bool is_terrain = type.id == reflection::id_of<components::Terrain>();
        if (is_terrain)
            add_ground(section.properties, edit);
        const auto own = section.properties.all().size();
        std::vector<PropertyData::One> data;
        for (const auto& each : m_entities)
            data.emplace_back([info, each] { return info->data(each); });
        m_sheet.add_type(section, type, PropertyData{std::move(data)}, edit, owner_of(type.id));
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
                else if (property.label == "Radius" || property.label == "Distance" || property.label == "Doppler" ||
                         property.label == "Muffled by walls" || property.label == "Reverb")
                    property.is_enabled = [decides, entity] {
                        return decides() && entity.get<components::SoundSource>()->is_3d;
                    };
        }
        if (type.id == reflection::id_of<components::Collider>())
            add_collider_shape(section.properties, own, edit);
        if (type.id == reflection::id_of<components::Joint>())
            show_joint_kind(section.properties, own);
        if (type.id == reflection::id_of<components::Particles>())
            add_particle_texture(section.properties, edit);
        if (type.id == reflection::id_of<components::ImageZone>())
            add_zone_table(section.properties, edit);
        if (type.id == reflection::id_of<components::Light>())
            for (auto& property : section.properties.all() | std::views::drop(own))
                if (property.label == "Width" || property.label == "Height")
                    property.is_enabled = [entity] {
                        return entity.get<components::Light>()->type == components::Light::Type::Area;
                    };
        if (type.id == reflection::id_of<components::Morphs>())
            add_morphs(section.properties, edit);
        if (type.id == reflection::id_of<components::MaterialInstance>())
            add_overrides(section.properties, edit);
    }

    void InspectorPanel::add_mesh_slots(PropertyList& list, const Edit& edit) const {
        auto& resources = m_editor.resources();
        list.add_asset("Mesh", "box", name_of([&resources](const ecs::Entity& entity) {
                           return resources.id_of(entity.get<components::MeshRenderer>()->mesh).name;
                       }),
                       {.accept =
                            [this, &resources, edit](const std::string& name) {
                                const auto mesh =
                                    resources.load_mesh({.name = is_model(name) ? name + FIRST_MESH : name});
                                if (!mesh) {
                                    m_editor.notifications().error("The mesh was not used", describe(mesh.error()));
                                    return;
                                }
                                edited(edit, [&](const ecs::Entity& entity) {
                                    entity.get_mut<components::MeshRenderer>()->mesh = *mesh;
                                })();
                            },
                        .fits = is_mesh,
                        .kind = Slot::Kind::Mesh});
        list.add_asset("Material", "palette", name_of([&resources](const ecs::Entity& entity) {
                           return resources.id_of(entity.get<components::MeshRenderer>()->material).name;
                       }),
                       material_slot(edit, [](const ecs::Entity& entity) -> auto& {
                           return entity.get_mut<components::MeshRenderer>()->material;
                       }));
    }

    Slot InspectorPanel::material_slot(const Edit& edit,
                                       std::function<Handle<resources::Material>&(const ecs::Entity&)> of) const {
        return {.accept =
                    [this, edit, of](const std::string& asset) {
                        if (const auto material = m_editor.load_material(asset); material.is_valid())
                            edited(edit, [&](const ecs::Entity& entity) { of(entity) = material; })();
                    },
                .fits = is_material,
                .clear = edited(edit, [of](const ecs::Entity& entity) { of(entity) = {}; })};
    }

    void InspectorPanel::add_decal_material(PropertyList& list, const Edit& edit) const {
        const auto& resources = m_editor.resources();
        list.add_asset("Material", "palette", name_of([&resources](const ecs::Entity& entity) {
                           return resources.id_of(entity.get<components::Decal>()->material).name;
                       }),
                       material_slot(edit,
                                     [](const ecs::Entity& entity) -> auto& {
                                         return entity.get_mut<components::Decal>()->material;
                                     }))
            .tip = "The transparency of its color decides the shape of the mark";
    }

    void InspectorPanel::add_ground(PropertyList& list, const Edit& edit) const {
        auto& resources = m_editor.resources();
        const auto use = [this, &resources, edit](const std::string& asset) {
            const auto terrain = resources.load_terrain({.name = asset});
            if (!terrain) {
                m_editor.notifications().error("The terrain was not used", describe(terrain.error()));
                return;
            }
            edited(edit,
                   [&](const ecs::Entity& entity) { entity.get_mut<components::Terrain>()->terrain = *terrain; })();
        };
        auto& file = list.add_asset(
            "File", "mountain", name_of([&resources](const ecs::Entity& entity) {
                return resources.id_of(entity.get<components::Terrain>()->terrain).name;
            }),
            {.accept =
                 [this, &resources, use](const std::string& asset) {
                     if (asset.ends_with(project::layout::TERRAIN_EXTENSION)) {
                         use(asset);
                         return;
                     }
                     const auto image = resources.read_file(asset);
                     const auto terrain =
                         image ? resources::terrain_from_image(*image)
                               : Result<resources::Terrain, resources::AssetError>{std::unexpected(image.error())};
                     if (!terrain)
                         m_editor.notifications().error("No heights in this file", describe(terrain.error()));
                     else if (const auto made = m_editor.create_terrain(*terrain); !made.empty())
                         use(made);
                 },
             .fits = is_ground});
        file.tip = "A terrain, or an image where white is high";

        if (!m_entities.front().get<components::Terrain>()->terrain.is_valid()) {
            list.add_note("There is no ground yet. Start from one of these, and shape it with the brush.");
            const auto start = [this, use](const bool has_hills) {
                auto terrain = resources::Terrain::flat(NEW_TERRAIN_PATCHES, 0.25f);
                if (has_hills)
                    raise_hills(terrain, {.seed = std::random_device{}() % 10000});
                if (const auto made = m_editor.create_terrain(terrain); !made.empty())
                    use(made);
            };
            list.add_button("Hills", [start] { start(true); });
            list.add_button("Flat ground", [start] { start(false); });
        }

        add_ground_tools(list);
        list.add_group("Materials");
        static constexpr std::array NAMES{"Ground", "Cliffs", "Third", "Fourth"};
        for (std::size_t i = 0; i < NAMES.size(); ++i) {
            const auto of = [i](const ecs::Entity& entity) -> auto& {
                return entity.get_mut<components::Terrain>()->layers[i];
            };
            auto& slot = list.add_asset(NAMES[i], "palette", name_of([&resources, of](const ecs::Entity& entity) {
                                            return resources.id_of(of(entity)).name;
                                        }),
                                        material_slot(edit, of));
            if (i == 1)
                slot.tip = "It covers what is steep by itself";
        }
        list.add_group("Shape");
    }

    void InspectorPanel::add_ground_tools(PropertyList& list) const {
        const auto entity = m_entities.front();
        if (!entity.get<components::Terrain>()->terrain.is_valid())
            return;
        auto& style = m_editor.terrain_brush().style();
        const auto is_painting = [&style] { return style.tool == TerrainBrush::Tool::Paint; };
        const auto is_on = [&style] { return style.tool != TerrainBrush::Tool::None; };
        list.add_group("Brush");
        list.add_choice("Tool", {"None", "Raise", "Lower", "Smooth", "Flatten", "Paint"},
                        {.get = [&style] { return static_cast<int>(style.tool); },
                         .set = [&style](const int tool) { style.tool = static_cast<TerrainBrush::Tool>(tool); }},
                        Edit::untracked())
            .tip = "Drag over the ground in the scene. Shift does the opposite";
        list.add_choice(
                "Material", {"Ground", "Cliffs", "Third", "Fourth"},
                {.get = [&style] { return style.layer; }, .set = [&style](const int layer) { style.layer = layer; }},
                Edit::untracked())
            .is_enabled = is_painting;
        list.add_number(
                "Radius",
                {.get = [&style] { return style.radius; }, .set = [&style](const f32 to) { style.radius = to; }},
                {.step = 0.1f, .min = 0.5f, .max = 500.0f}, Edit::untracked())
            .is_enabled = is_on;
        list.add_number(
                "Strength",
                {.get = [&style] { return style.strength; }, .set = [&style](const f32 to) { style.strength = to; }},
                {.step = 0.01f, .min = 0.01f, .max = 1.0f}, Edit::untracked())
            .is_enabled = is_on;
    }

    void InspectorPanel::add_model_slot(PropertyList& list, const Edit& edit) const {
        auto& resources = m_editor.resources();
        auto& model = list.add_asset(
            "Model", "box", name_of([&resources](const ecs::Entity& entity) {
                const auto name = resources.id_of(entity.get<components::Animator>()->rig).name;
                return name.substr(0, name.find('#'));
            }),
            {.accept =
                 [this, &resources, edit](const std::string& asset) {
                     const auto rig = resources.load_rig({.name = asset + "#rig"});
                     if (!rig) {
                         m_editor.notifications().error("This model has no skeleton", describe(rig.error()));
                         return;
                     }
                     const auto& clips = resources.get(*rig)->clips;
                     edited(edit, [&](const ecs::Entity& entity) {
                         auto* animator = entity.get_mut<components::Animator>();
                         animator->rig = *rig;
                         animator->clip = clips.empty() ? std::string{} : clips.front().name;
                     })();
                 },
             .fits = is_model});
        model.tip = "A model with a skeleton";
    }

    void InspectorPanel::add_morphs(PropertyList& list, const Edit& edit) const {
        const auto& resources = m_editor.resources();
        const auto names = scene::morph_names(m_entities.front(), resources);
        const auto weights = [](const ecs::Entity& entity) -> auto& {
            return entity.get_mut<components::Morphs>()->weights;
        };
        const auto animated = [&resources](const ecs::Entity& entity, const std::string& name) {
            const auto* pose = animation::pose_above(entity).pose;
            const auto* rig = pose ? resources.get(pose->rig) : nullptr;
            const auto morph = rig ? rig->morph(name) : std::nullopt;
            return morph && *morph < pose->morphs.size() ? pose->morphs[*morph] : 0.0f;
        };
        for (const auto& name : names) {
            const auto weight = number_on_all([&](const ecs::Entity& entity) {
                return Binding<f32>{
                    .get =
                        [weights, animated, entity, name] {
                            const auto it = weights(entity).find(name);
                            return it != weights(entity).end() ? it->second : animated(entity, name);
                        },
                    .set = [weights, entity, name](const f32& value) { weights(entity)[name] = value; }};
            });
            auto& row = list.add_number(name, weight, UNIT_STYLE, edit);
            row.is_changed = any([weights, name](const ecs::Entity& entity) { return weights(entity).contains(name); });
            row.reset = edited(edit, [weights, name](const ecs::Entity& entity) { weights(entity).erase(name); });
        }
        if (names.empty())
            list.add_note("The model has no shapes to change.");
    }

    void InspectorPanel::add_graph_slot(PropertyList& list, const Edit& edit) const {
        const auto& resources = m_editor.resources();
        const auto graph_of = name_of([&resources](const ecs::Entity& entity) {
            return resources.id_of(entity.get<components::Animator>()->graph).name;
        });
        const auto give = [this](const std::string& asset) {
            change_each(m_entities, "Use an animation graph",
                        [&](const ecs::Entity& entity) { m_editor.give_graph(entity, asset); });
        };
        list.add_asset(
                "Graph", "workflow", graph_of,
                {.accept = give,
                 .fits = is_graph,
                 .clear = edited(
                     edit, [](const ecs::Entity& entity) { entity.get_mut<components::Animator>()->graph = {}; })})
            .tip = "An animation graph changes between clips with states and blends";
        const auto open = [this](const std::string& asset) {
            m_editor.open_asset(m_editor.projects().active()->resolve(asset));
        };
        const auto shown = graph_of();
        const auto entity = m_entities.front();
        if (!shown.empty() && shown != MIXED)
            list.add_button("Open the graph", [open, graph_of] { open(graph_of()); });
        else if (shown.empty() && entity.get<components::Animator>()->rig.is_valid())
            list.add_button("New graph", [this, entity, open, give] {
                const auto& now = *entity.get<components::Animator>();
                const auto asset = m_editor.create_graph(m_editor.resources().id_of(now.rig), now.clip);
                if (asset.empty())
                    return;
                give(asset);
                open(asset);
            });
    }

    void InspectorPanel::show_joint_kind(PropertyList& list, const std::size_t own) const {
        using physics::JointKind;
        const auto when = [entity = m_entities.front()](const std::initializer_list<JointKind> kinds,
                                                        const bool needs_limits = false) {
            return [entity, needs_limits, wanted = std::vector<JointKind>{kinds}] {
                const auto& joint = *entity.get<components::Joint>();
                return std::ranges::contains(wanted, joint.kind) && (!needs_limits || joint.has_limits);
            };
        };
        for (auto& property : list.all() | std::views::drop(own)) {
            const auto& label = property.label;
            if (label == "Axis" || label == "Friction")
                property.is_enabled = when({JointKind::Ball, JointKind::Hinge, JointKind::Slider});
            else if (label == "Has limits")
                property.is_enabled = when({JointKind::Ball, JointKind::Hinge, JointKind::Slider});
            else if (label == "Lowest" || label == "Highest")
                property.is_enabled = when({JointKind::Ball, JointKind::Hinge, JointKind::Slider}, true);
            else if (label == "Swing")
                property.is_enabled = when({JointKind::Ball}, true);
            else if (label == "Length")
                property.is_enabled = when({JointKind::Spring, JointKind::Rope});
            else if (label == "Bounces" || label == "Damping")
                property.is_enabled = when({JointKind::Spring});
            else if (label == "Motor" || label == "Goal" || label == "Strength")
                property.is_enabled = when({JointKind::Hinge, JointKind::Slider});
        }
    }

    void InspectorPanel::add_collider_shape(PropertyList& list, const std::size_t own, const Edit& edit) const {
        using physics::ColliderShape;
        auto& resources = m_editor.resources();
        const auto shape_is = [entity = m_entities.front()](const std::initializer_list<ColliderShape> shapes) {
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
            "Mesh", "box", name_of([&resources](const ecs::Entity& entity) {
                const auto own_mesh = entity.get<components::Collider>()->mesh;
                std::vector<physics::PlacedMesh> shown;
                if (!own_mesh.is_valid())
                    scene::meshes_shown_by(entity, shown);
                return resources.id_of(shown.empty() ? own_mesh : shown.front().mesh).name;
            }),
            {.accept =
                 [this, &resources, edit](const std::string& name) {
                     const auto mesh = resources.load_mesh({.name = is_model(name) ? name + FIRST_MESH : name});
                     if (!mesh) {
                         m_editor.notifications().error("The mesh was not used", describe(mesh.error()));
                         return;
                     }
                     edited(edit,
                            [&](const ecs::Entity& entity) { entity.get_mut<components::Collider>()->mesh = *mesh; })();
                 },
             .fits = is_mesh,
             .clear =
                 edited(edit, [](const ecs::Entity& entity) { entity.get_mut<components::Collider>()->mesh = {}; }),
             .kind = Slot::Kind::Mesh});
        slot.tip = "A simpler model to collide with, instead of the mesh that shows";
        slot.is_enabled = shape_is({ColliderShape::Hull, ColliderShape::Mesh});
        slot.is_changed =
            any([](const ecs::Entity& entity) { return entity.get<components::Collider>()->mesh.is_valid(); });
        list.add_button("Fit to the mesh", edited(edit, [&resources](const ecs::Entity& entity) {
                            auto* collider = entity.get_mut<components::Collider>();
                            *collider = fitted_to_mesh(entity, *collider, resources);
                        }));
    }

    void InspectorPanel::add_sound_slot(PropertyList& list, const Edit& edit) const {
        const auto& resources = m_editor.resources();
        auto& slot = list.add_asset("Sound", "volume-2", name_of([&resources](const ecs::Entity& entity) {
                                        return resources.id_of(entity.get<components::SoundSource>()->sound).name;
                                    }),
                                    {.accept =
                                         [this](const std::string& asset) {
                                             change_each(m_entities, "Use a sound", [&](const ecs::Entity& entity) {
                                                 m_editor.give_sound(entity, asset);
                                             });
                                         },
                                     .fits = [](const std::string& name) { return resources::is_sound(name); },
                                     .clear = edited(edit, [](const ecs::Entity& entity) {
                                         entity.get_mut<components::SoundSource>()->sound = {};
                                     })});
        slot.tip = "A .starsound decides its own mixer and how far it is heard";
    }

    void InspectorPanel::add_zone_table(PropertyList& list, const Edit& edit) const {
        auto& resources = m_editor.resources();
        auto& slot = list.add_asset(
            "Color table", "palette", name_of([&resources](const ecs::Entity& entity) {
                return resources.id_of(entity.get<components::ImageZone>()->color_table).name;
            }),
            {.accept =
                 [this, &resources, edit](const std::string& asset) {
                     const auto table = resources.load_texture({.name = asset}, resources::TextureUse::Table);
                     if (!table) {
                         m_editor.notifications().error("The color table was not used", describe(table.error()));
                         return;
                     }
                     edited(edit, [&](const ecs::Entity& entity) {
                         entity.get_mut<components::ImageZone>()->color_table = *table;
                     })();
                 },
             .fits = is_color_table,
             .clear = edited(
                 edit, [](const ecs::Entity& entity) { entity.get_mut<components::ImageZone>()->color_table = {}; })});
        slot.tip = "A .cube file, or a strip of squares such as 1024 by 32";
    }

    void InspectorPanel::add_particle_texture(PropertyList& list, const Edit& edit) const {
        auto& resources = m_editor.resources();
        auto& slot = list.add_asset(
            "Texture", "image", name_of([&resources](const ecs::Entity& entity) {
                return resources.id_of(entity.get<components::Particles>()->texture).name;
            }),
            {.accept =
                 [this, &resources, edit](const std::string& asset) {
                     const auto texture = resources.load_texture({.name = asset}, resources::TextureUse::Color);
                     if (!texture) {
                         m_editor.notifications().error("The texture was not used", describe(texture.error()));
                         return;
                     }
                     edited(edit, [&](const ecs::Entity& entity) {
                         entity.get_mut<components::Particles>()->texture = *texture;
                     })();
                 },
             .fits = is_picture,
             .clear = edited(
                 edit, [](const ecs::Entity& entity) { entity.get_mut<components::Particles>()->texture = {}; })});
        slot.tip = "A picture in the place of the sprite";
        list.add_button("Play again", [this] {
            for (const auto& entity : m_entities)
                ++entity.get_mut<components::Particles>()->restarts;
        });

        using Shape = components::Particles::Shape;
        const auto entity = m_entities.front();
        const auto shape_is = [entity](const std::initializer_list<Shape> shapes) {
            return [entity, wanted = std::vector<Shape>{shapes}] {
                return std::ranges::contains(wanted, entity.get<components::Particles>()->shape);
            };
        };
        const auto has_texture = [entity] { return entity.get<components::Particles>()->texture.is_valid(); };
        for (auto& property : list.all())
            if (property.label == "Radius")
                property.is_enabled = shape_is({Shape::Sphere, Shape::Dome, Shape::Cone, Shape::Ring});
            else if (property.label == "Angle")
                property.is_enabled = shape_is({Shape::Cone});
            else if (property.label == "Box size")
                property.is_enabled = shape_is({Shape::Box});
            else if (property.label == "Columns" || property.label == "Rows" || property.label == "Frames per second")
                property.is_enabled = has_texture;
            else if (property.label == "Sprite")
                property.is_enabled = [has_texture] { return !has_texture(); };
    }

    static Vector4* own_parameter(const ecs::Entity& entity, const std::string_view name) {
        for (auto& property : entity.get_mut<components::MaterialInstance>()->parameters)
            if (property.name == name)
                return std::get_if<Vector4>(&property.value);
        return nullptr;
    }

    static void set_parameter(const ecs::Entity& entity, const std::string_view name, const Vector4& value) {
        if (auto* existing = own_parameter(entity, name))
            *existing = value;
        else
            entity.get_mut<components::MaterialInstance>()->parameters.push_back({std::string{name}, value});
    }

    static const resources::Material* worn_material(const ecs::Entity& entity,
                                                    const resources::ResourceManager& resources) {
        const auto own = entity.get<components::MaterialInstance>()->material;
        const auto* renderer = entity.get<components::MeshRenderer>();
        return resources.get(own.is_valid() || !renderer ? own : renderer->material);
    }

    static Binding<Vector4> albedo_of(const ecs::Entity& entity, const resources::ResourceManager& resources) {
        return {
            .get =
                [&resources, entity] {
                    if (const auto* own = own_parameter(entity, rendering::uniforms::BASE_COLOR))
                        return *own;
                    const auto* material = worn_material(entity, resources);
                    return material ? material->albedo_color : Vector4{1.0f, 1.0f, 1.0f, 1.0f};
                },
            .set = [entity](const Vector4& color) { set_parameter(entity, rendering::uniforms::BASE_COLOR, color); }};
    }

    static Binding<f32> surface_of(const ecs::Entity& entity, const resources::ResourceManager& resources,
                                   f32 Vector4::* part) {
        const auto surface = [&resources, entity] {
            if (const auto* own = own_parameter(entity, rendering::uniforms::MATERIAL_PARAMS))
                return *own;
            const auto* material = worn_material(entity, resources);
            return material ? Vector4{material->metallic, material->roughness, 0.0f, 0.0f}
                            : Vector4{0.0f, 0.5f, 0.0f, 0.0f};
        };
        return {.get = [surface, part] { return surface().*part; },
                .set =
                    [surface, entity, part](const f32& value) {
                        auto whole = surface();
                        whole.*part = value;
                        set_parameter(entity, rendering::uniforms::MATERIAL_PARAMS, whole);
                    }};
    }

    void InspectorPanel::add_overrides(PropertyList& list, const Edit& edit) const {
        const auto& resources = m_editor.resources();
        std::vector<Binding<Vector4>> albedos;
        for (const auto& entity : m_entities)
            albedos.push_back(albedo_of(entity, resources));
        list.add_color("Albedo", on_all(std::move(albedos)), true, edit);

        const auto part = [&](f32 Vector4::* member) {
            return number_on_all(
                [&resources, member](const ecs::Entity& entity) { return surface_of(entity, resources, member); });
        };
        list.add_number("Metallic", part(&Vector4::x), UNIT_STYLE, edit);
        list.add_number("Roughness", part(&Vector4::y), UNIT_STYLE, edit);

        list.add_button("Use the material as it is", edited(edit, [](const ecs::Entity& entity) {
                            entity.get_mut<components::MaterialInstance>()->parameters.clear();
                        }));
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
        std::vector<MenuItem> items;
        for (const char* category :
             {"Rendering", "Animation", "Physics", "Navigation", "Sound", "Interface", "Network", "Scripts"}) {
            MenuItem group{.label = category};
            for (const auto* type : component_types()) {
                const auto* info = component_info(type->id);
                if (ecs::has_flag(info->flags, ecs::RegistrationFlags::Hidden) ||
                    std::ranges::all_of(m_entities, info->has) || category_of_component(type->name) != category)
                    continue;
                const auto title = readable_name(type->name);
                group.items.push_back({.label = title,
                                       .action =
                                           [this, entities = m_entities, id = type->id, label = "Add " + title] {
                                               change_each(entities, label, [&](const ecs::Entity& entity) {
                                                   if (!component_info(id)->has(entity))
                                                       m_editor.commands().push(
                                                           add_command(entity, id, label, m_editor.resources()));
                                               });
                                           },
                                       .icon = visual_of_component(type->name).icon});
            }
            if (!group.items.empty())
                items.push_back(std::move(group));
        }
        if (!items.empty())
            items.emplace_back();
        items.push_back({.label = "New script...",
                         .action = [this, at, entity = m_entities.front()] { m_scripts.open(at, entity); },
                         .icon = "plus"});
        m_popups.open_menu(at, items);
    }

    void InspectorPanel::update_preview(const f32 delta_time) {
        const bool is_wanted = is_visible() && !m_subject.asset.empty();
        const auto file = is_wanted ? m_editor.projects().active()->resolve(m_subject.asset) : std::filesystem::path{};
        if (file != m_previewed) {
            m_previewed = file;
            m_worn.clear();
            m_preview.show(file);
        }
        m_preview.update(delta_time);
        m_since_worn += delta_time;
        if (*m_kind != "material" || !m_preview.is_ready() || m_since_worn < SECONDS_BETWEEN_COMPARISONS)
            return;
        m_since_worn = 0.0f;
        const auto& resources = m_editor.resources();
        const auto* material = resources.get(resources.find<resources::Material>(m_subject.asset));
        if (!material)
            return;
        const auto look = resources::material_to_json(*material, resources);
        if (auto text = look.dump(); text != std::exchange(m_worn, text))
            m_preview.wear(look);
    }

    void InspectorPanel::show_model(const std::string& name) {
        const bool is_prefab = name.ends_with(project::layout::PREFAB_EXTENSION);
        m_kind = "asset";
        m_hint = std::string{};
        m_name = std::filesystem::path{name}.stem().string();
        m_icon = is_prefab ? "/icons/package.svg" : "/icons/box.svg";
        m_color = "o";
        m_action = is_prefab ? "Open the prefab" : "Add to the scene";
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
        look.add_asset("Shader", "sparkles",
                       [&resources, shader, is_standard] {
                           return is_standard ? std::string{"Standard"} : resources.id_of(shader).name;
                       },
                       {.accept =
                            [this, material, &resources](const std::string& asset) {
                                if (const auto loaded = resources.load_shader({.name = asset}))
                                    material().shader = *loaded;
                                else
                                    m_editor.notifications().error("The shader was not loaded",
                                                                   describe(loaded.error()));
                            },
                        .fits = is_shader})
            .tip = "A .starshader file of the project";
        add_shader_fields(look, resources, shader, [material] { return &material().inputs; }, edit);

        auto& surface = m_sheet.add_section("Surface", "palette", "k").properties;
        surface.add_color("Albedo", color(&resources::Material::albedo_color), true, edit);
        surface.add_number("Metallic", number(&resources::Material::metallic), UNIT_STYLE, edit);
        surface.add_number("Roughness", number(&resources::Material::roughness), UNIT_STYLE, edit);
        surface.add_number("Clearcoat", number(&resources::Material::clearcoat), UNIT_STYLE, edit);
        surface.add_number("Coat roughness", number(&resources::Material::clearcoat_roughness), UNIT_STYLE, edit)
            .is_enabled = [material] { return material().clearcoat > 0.0f; };
        surface.add_number("Glass", number(&resources::Material::transmission), UNIT_STYLE, edit).tip =
            "How much light goes through. The roughness frosts it";
        surface.add_number("Bends light", number(&resources::Material::refraction), UNIT_STYLE, edit).is_enabled =
            [material] { return material().transmission > 0.0f; };
        surface.add_number("Cloth", number(&resources::Material::sheen), UNIT_STYLE, edit).tip =
            "A soft glow at the edges, such as velvet";
        surface.add_color("Cloth color", color(&resources::Material::sheen_color), false, edit).is_enabled =
            [material] { return material().sheen > 0.0f; };
        surface.add_number("Skin", number(&resources::Material::subsurface), UNIT_STYLE, edit).tip =
            "Light goes in and comes out around it, such as skin, wax and leaves";
        surface.add_color("Inside color", color(&resources::Material::subsurface_color), false, edit).is_enabled =
            [material] { return material().subsurface > 0.0f; };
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
        const auto texture = [&](const char* label, Handle<resources::Texture> resources::Material::* member,
                                 const resources::TextureUse use) {
            maps.add_asset(
                label, "image", [&resources, material, member] { return resources.id_of(material().*member).name; },
                {.accept =
                     [this, &resources, material, member, use](const std::string& name) {
                         if (const auto loaded = resources.load_texture({.name = name}, use))
                             material().*member = *loaded;
                         else
                             m_editor.notifications().error("The texture was not used", describe(loaded.error()));
                     },
                 .fits = is_picture,
                 .clear = [material, member] { material().*member = {}; }});
        };
        using enum resources::TextureUse;
        texture("Albedo", &resources::Material::albedo_texture, Color);
        texture("Normal", &resources::Material::normal_texture, Normal);
        texture("Metal, rough", &resources::Material::metallic_roughness_texture, Data);
        texture("Occlusion", &resources::Material::occlusion_texture, Data);
        texture("Emissive", &resources::Material::emissive_texture, Color);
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

        const auto is_clip = [](const std::string& asset) { return resources::is_sound_file(asset); };
        auto& files = m_sheet.add_section("Files", "audio-lines", "b").properties;
        for (std::size_t i = 0; i < m_subject.clips; ++i) {
            auto& slot = files.add_asset(std::to_string(i + 1), "audio-lines",
                                         [&resources, sound, i] {
                                             return i < sound().clips.size() ? resources.id_of(sound().clips[i]).name
                                                                             : std::string{};
                                         },
                                         {.accept =
                                              [sound, save, load, i](const std::string& asset) {
                                                  if (const auto clip = load(asset); clip.is_valid()) {
                                                      sound().clips[i] = clip;
                                                      save();
                                                  }
                                              },
                                          .fits = is_clip});
            slot.is_changed = [] { return true; };
            slot.reset = [sound, save, i] {
                sound().clips.erase(sound().clips.begin() + static_cast<std::ptrdiff_t>(i));
                save();
            };
        }
        files
            .add_asset("Add", "plus", [] { return std::string{}; },
                       {.accept =
                            [sound, save, load](const std::string& asset) {
                                if (const auto clip = load(asset); clip.is_valid()) {
                                    sound().clips.push_back(clip);
                                    save();
                                }
                            },
                        .fits = is_clip})
            .tip = "A .wav, .ogg, .mp3 or .flac. Each play picks one of the files, never the same twice in a row";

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
