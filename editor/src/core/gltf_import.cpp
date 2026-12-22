#include "gltf_import.hpp"

#include <filesystem>

#include "star/ecs/components/transform.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/resources/import/gltf_importer.hpp"
#include "star/scene/scene.hpp"

namespace star::editor {
    static components::MeshRenderer renderer_for(const resources::ImportedModel& model,
                                                 const resources::ModelPrimitive& primitive) {
        return {.mesh = model.meshes[primitive.mesh], .material = model.materials[primitive.material]};
    }

    static void spawn_node(scene::Scene& scene, const resources::ImportedModel& model, const u32 index,
                           const ecs::Entity& parent) {
        const auto& node = model.nodes[index];
        auto entity = scene.create_entity(node.name, parent);
        entity.set<components::Transform>({.position = node.position, .rotation = node.rotation, .scale = node.scale});

        if (node.primitives.size() == 1) {
            entity.set(renderer_for(model, node.primitives.front()));
        } else {
            for (std::size_t i = 0; i < node.primitives.size(); ++i)
                scene.create_entity(node.name + "_prim" + std::to_string(i), entity)
                    .set<components::Transform>({})
                    .set(renderer_for(model, node.primitives[i]));
        }

        for (const u32 child : node.children)
            spawn_node(scene, model, child, entity);
    }

    ecs::Entity instantiate_model(scene::Scene& scene, const resources::ImportedModel& model,
                                  const ecs::Entity& parent) {
        const auto container = scene.create_entity(std::filesystem::path{model.name}.stem().string(), parent);
        container.set<components::Transform>({});
        for (const u32 root : model.roots)
            spawn_node(scene, model, root, container);
        return container;
    }
} // namespace star::editor
