#include "gltf_import.hpp"

#include <algorithm>
#include <filesystem>
#include <utility>

#include "star/animation/components/animator.hpp"
#include "star/animation/components/attachment.hpp"
#include "star/animation/components/morphs.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/resources/import/gltf_importer.hpp"
#include "star/scene/scene.hpp"

namespace star::editor {
    static components::MeshRenderer renderer_for(const resources::ImportedModel& model,
                                                 const resources::ModelPrimitive& primitive) {
        return {.mesh = model.meshes[primitive.mesh], .material = model.materials[primitive.material]};
    }

    class ModelSpawner {
      public:
        ModelSpawner(scene::Scene& scene, const resources::ImportedModel& model, ecs::Entity body)
            : m_scene(scene), m_model(model), m_body(std::move(body)) {}

        void spawn(const u32 index, const ecs::Entity& parent) {
            const auto& node = m_model.nodes[index];
            if (node.has_skin) {
                auto skin = create(node.name, m_body);
                add_meshes(skin, node);
                spawn_children(node, parent);
            } else if (node.is_joint) {
                spawn_joint(node);
            } else {
                auto entity = create(node.name, parent,
                                     {.position = node.position, .rotation = node.rotation, .scale = node.scale});
                add_meshes(entity, node);
                spawn_children(node, entity);
            }
        }

      private:
        ecs::Entity create(const std::string& name, const ecs::Entity& parent,
                           const components::Transform& transform = {}) const {
            auto entity = m_scene.create_entity(name, parent);
            entity.set(transform);
            return entity;
        }

        void add_meshes(ecs::Entity& entity, const resources::ModelNode& node) const {
            if (node.primitives.size() == 1) {
                entity.set(renderer_for(m_model, node.primitives.front()));
                return;
            }
            for (std::size_t i = 0; i < node.primitives.size(); ++i)
                create(node.name + "_prim" + std::to_string(i), entity).set(renderer_for(m_model, node.primitives[i]));
        }

        void spawn_children(const resources::ModelNode& node, const ecs::Entity& parent) {
            for (const u32 child : node.children)
                spawn(child, parent);
        }

        void spawn_joint(const resources::ModelNode& node) {
            const bool is_followed =
                !node.primitives.empty() || std::ranges::any_of(node.children, [this](const u32 i) {
                    return !m_model.nodes[i].is_joint && !m_model.nodes[i].has_skin;
                });
            auto follower = m_body;
            if (is_followed) {
                follower = create(node.name, m_body);
                follower.set<components::Attachment>({.joint = node.name});
                add_meshes(follower, node);
            }
            spawn_children(node, follower);
        }

        scene::Scene& m_scene;
        const resources::ImportedModel& m_model;
        ecs::Entity m_body;
    };

    ecs::Entity instantiate_model(scene::Scene& scene, const resources::ImportedModel& model,
                                  const ecs::Entity& parent) {
        const auto container = scene.create_entity(std::filesystem::path{model.name}.stem().string(), parent);
        container.set<components::Transform>({});
        if (model.rig.is_valid())
            container.set<components::Animator>(
                {.rig = model.rig, .clip = model.clips.empty() ? std::string{} : model.clips.front()});
        if (model.has_morphs)
            container.set<components::Morphs>({});
        ModelSpawner spawner{scene, model, container};
        for (const u32 root : model.roots)
            spawner.spawn(root, container);
        return container;
    }
} // namespace star::editor
