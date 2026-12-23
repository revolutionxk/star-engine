#include "star/animation/components/animator.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::components {
    nlohmann::json to_json(const Animator& value, const ecs::WriteContext& context) {
        auto j = ecs::to_json(value, context);
        j["rig"] = context.resources.id_of(value.rig);
        return j;
    }

    void from_json(const nlohmann::json& j, Animator& value, ecs::ReadContext& context) {
        ecs::from_json(j, value, context);
        if (!j.contains("rig"))
            return;
        const auto id = j.value("rig", resources::AssetId{});
        if (id.is_empty()) {
            value.rig = {};
            return;
        }
        if (const auto rig = context.resources.load_rig(id)) {
            value.rig = *rig;
        } else {
            value.rig = context.resources.missing<resources::Rig>(id);
            context.report("'rig' is missing, " + describe(rig.error()));
        }
    }
} // namespace star::components
