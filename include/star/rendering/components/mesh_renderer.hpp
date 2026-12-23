#pragma once
#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/ecs/component_registry.hpp"

namespace star::resources {
    struct Mesh;
    struct Material;
} // namespace star::resources

namespace star::components {
    struct MeshRenderer {
        Handle<resources::Mesh> mesh{};
        Handle<resources::Material> material{};
        bool visible{true};
        u8 layer{0};
        bool cast_shadow{true};
        bool receive_shadow{true};
        bool receives_decals{true};
    };
} // namespace star::components

namespace star {
    template<>
    struct reflection::TypeInfo<components::MeshRenderer> {
        static constexpr std::string_view name = "MeshRenderer";
        static constexpr bool is_component = true;
        static constexpr auto fields =
            std::make_tuple(field("visible", "Visible", &components::MeshRenderer::visible),
                            field("layer", "Layer", &components::MeshRenderer::layer),
                            field("cast_shadow", "Casts shadows", &components::MeshRenderer::cast_shadow),
                            field("receive_shadow", "Receives shadows", &components::MeshRenderer::receive_shadow),
                            field("receives_decals", "Receives decals", &components::MeshRenderer::receives_decals));
    };
} // namespace star

namespace star::components {
    [[nodiscard]] nlohmann::json to_json(const MeshRenderer& value, const ecs::WriteContext& context);
    void from_json(const nlohmann::json& j, MeshRenderer& value, ecs::ReadContext& context);
} // namespace star::components

STAR_REGISTER_COMPONENT(star::components::MeshRenderer);
