#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "star/animation/pose.hpp"
#include "star/core/types.hpp"

namespace star::ecs {
    class World;
} // namespace star::ecs

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::animation {
    struct ClipShelf;

    struct AnimationEvent {
        ecs::Entity entity;
        std::string name;
    };

    class AnimationSystem {
      public:
        using ChangePose = std::function<void(const ecs::Entity&, const resources::Rig&, std::vector<Matrix4>&)>;

        void update(ecs::World& world, resources::ResourceManager& resources, f32 delta_time,
                    const ChangePose& change_pose = {});
        void preview(ecs::Entity entity, resources::ResourceManager& resources, f32 delta_time);
        void rewind(ecs::World& world);

        [[nodiscard]] GraphPlayer* player_of(ecs::Entity entity, resources::ResourceManager& resources);
        [[nodiscard]] std::vector<AnimationEvent> take_events();

      private:
        struct Shelf {
            GraphSource source;
            std::shared_ptr<const ClipShelf> clips;
        };

        void animate(const ecs::Entity& entity, resources::ResourceManager& resources, f32 delta_time);
        [[nodiscard]] std::shared_ptr<const ClipShelf> shelf_for(const GraphSource& source,
                                                                 resources::ResourceManager& resources);

        std::vector<Shelf> m_shelves;
        std::vector<AnimationEvent> m_events;
    };
} // namespace star::animation
