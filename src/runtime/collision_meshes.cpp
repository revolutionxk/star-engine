#include "star/runtime/collision_meshes.hpp"

#include "star/physics/components/collider.hpp"
#include "star/physics/components/rigid_body.hpp"
#include "star/rendering/components/mesh_renderer.hpp"

namespace star::runtime {
    static void add_below(const ecs::Entity& entity, const Matrix4& place, std::vector<physics::PlacedMesh>& found) {
        for (const auto& child : entity.children()) {
            if (child.has<components::Collider>() || child.has<components::RigidBody>())
                continue;
            const auto* transform = child.get<components::Transform>();
            const auto at = transform ? place * transform->to_matrix() : place;
            if (const auto* renderer = child.get<components::MeshRenderer>(); renderer && renderer->mesh.is_valid())
                found.push_back({renderer->mesh, at});
            add_below(child, at, found);
        }
    }

    void meshes_shown_by(const ecs::Entity& collider, std::vector<physics::PlacedMesh>& found) {
        if (const auto* renderer = collider.get<components::MeshRenderer>(); renderer && renderer->mesh.is_valid())
            found.push_back({renderer->mesh});
        else
            add_below(collider, Matrix4::identity(), found);
    }
} // namespace star::runtime
