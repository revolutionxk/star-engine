#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "commands/command_stack.hpp"
#include "placement.hpp"
#include "star/core/handle.hpp"

namespace star::ecs {
    class World;
} // namespace star::ecs

namespace star::resources {
    struct Material;
} // namespace star::resources

namespace star::editor {
    struct Spot {
        ecs::RaycastHit surface;
        f32 step{0.0f};
    };

    class Carried {
      public:
        Carried() = default;
        virtual ~Carried() = default;

        Carried(const Carried&) = delete;
        Carried& operator=(const Carried&) = delete;

        virtual void hover(const Spot& spot) = 0;

        virtual void leave() {}

        virtual std::optional<ecs::Entity> drop(CommandStack& commands) = 0;

        [[nodiscard]] virtual std::string hint() const = 0;

        [[nodiscard]] virtual ecs::Entity entity() const {
            return {};
        }
    };

    class CarriedEntity final : public Carried {
      public:
        using Spawn = std::function<std::optional<ecs::Entity>()>;

        CarriedEntity(ecs::World& world, const resources::ResourceManager& resources, Spawn spawn);
        ~CarriedEntity() override;

        void hover(const Spot& spot) override;
        void leave() override;
        std::optional<ecs::Entity> drop(CommandStack& commands) override;

        [[nodiscard]] std::string hint() const override;

        [[nodiscard]] ecs::Entity entity() const override {
            return m_entity;
        }

      private:
        ecs::World& m_world;
        const resources::ResourceManager& m_resources;
        Spawn m_spawn;
        Spot m_spot;
        ecs::Entity m_entity;
        bool m_is_ready{false};
    };

    class CarriedMaterial final : public Carried {
      public:
        explicit CarriedMaterial(Handle<resources::Material> material) : m_material(material) {}

        ~CarriedMaterial() override;

        void hover(const Spot& spot) override;
        void leave() override;
        std::optional<ecs::Entity> drop(CommandStack& commands) override;

        [[nodiscard]] std::string hint() const override;

      private:
        Handle<resources::Material> m_material;
        ecs::Entity m_wearer;
        std::unique_ptr<Command> m_fitting;
    };

    [[nodiscard]] std::unique_ptr<Command> wear_material(const ecs::Entity& entity,
                                                         Handle<resources::Material> material);
} // namespace star::editor
