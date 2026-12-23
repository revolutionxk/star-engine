#include "star/ecs/asset_fields.hpp"
#include "star/physics/components/collider.hpp"

namespace star::components {
    nlohmann::json to_json(const Collider& value, const ecs::WriteContext& context) {
        auto j = ecs::to_json(value, context);
        if (value.mesh.is_valid())
            j["mesh"] = context.resources.id_of(value.mesh);
        return j;
    }

    void from_json(const nlohmann::json& j, Collider& value, ecs::ReadContext& context) {
        ecs::from_json(j, value, context);
        ecs::read_asset(j, "mesh", value.mesh, context,
                        [&](const auto& id) { return context.resources.load_mesh(id); });
    }
} // namespace star::components
