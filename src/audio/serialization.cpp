#include "star/audio/components/sound_source.hpp"
#include "star/ecs/asset_fields.hpp"

namespace star::components {
    nlohmann::json to_json(const SoundSource& value, const ecs::WriteContext& context) {
        auto j = ecs::to_json(value, context);
        j["sound"] = context.resources.id_of(value.sound);
        return j;
    }

    void from_json(const nlohmann::json& j, SoundSource& value, ecs::ReadContext& context) {
        ecs::from_json(j, value, context);
        ecs::read_asset(j, "sound", value.sound, context,
                        [&](const auto& id) { return context.resources.load_sound(id); });
    }
} // namespace star::components
