#pragma once

#include <optional>
#include <string>
#include <vector>

#include "star/core/handle.hpp"
#include "star/ecs/entity.hpp"
#include "star/math/math.hpp"
#include "star/resources/terrain/terrain.hpp"

namespace star::rendering {
    class DebugRenderer;
} // namespace star::rendering

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::editor {
    class CommandStack;

    class TerrainBrush {
      public:
        enum class Tool : int {
            None,
            Raise,
            Lower,
            Smooth,
            Flatten,
            Paint
        };

        struct Style {
            Tool tool{Tool::None};
            int layer{2};
            f32 radius{8.0f};
            f32 strength{0.5f};
        };

        struct Hand {
            Ray ray;
            bool is_over{false};
            bool is_pressed{false};
            bool is_reversed{false};
        };

        [[nodiscard]] Style& style() noexcept {
            return m_style;
        }

        [[nodiscard]] bool is_ready_for(const ecs::Entity& entity) const;

        [[nodiscard]] bool is_painting() const noexcept {
            return m_stroke.has_value();
        }

        void update(const ecs::Entity& entity, const Hand& hand, f32 delta_time, resources::ResourceManager& resources,
                    CommandStack& commands);
        void draw(const ecs::Entity& entity, const resources::ResourceManager& resources,
                  rendering::DebugRenderer& debug) const;

      private:
        struct Stroke {
            Handle<resources::Terrain> terrain;
            resources::Terrain before;
            std::vector<f32> heights;
            resources::TerrainArea area;
            f32 level{0.0f};
        };

        void press(resources::Terrain& terrain, const resources::TerrainPlace& ground, const Vector3& place,
                   bool is_reversed, f32 delta_time);
        void lift(resources::ResourceManager& resources, CommandStack& commands);

        Style m_style;
        std::optional<Vector3> m_place;
        std::optional<Stroke> m_stroke;
    };
} // namespace star::editor
