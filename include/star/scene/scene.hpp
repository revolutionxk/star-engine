#pragma once

#include <memory>
#include <string>

#include "star/ecs/entity.hpp"
#include "star/ecs/world.hpp"
#include "star/rendering/render_settings.hpp"

namespace star::scene {
    class PrefabLibrary;
    class Scattering;

    class Scene {
      public:
        explicit Scene(std::string name);
        ~Scene();

        Scene(const Scene&) = delete;
        Scene& operator=(const Scene&) = delete;

        ecs::Entity create_entity(const std::string& name = {});
        ecs::Entity create_entity(const std::string& name, const ecs::Entity& parent);
        [[nodiscard]] ecs::Entity find_entity(const std::string& name) const;

        void update(f32 delta_time);

        [[nodiscard]] const std::string& name() const {
            return m_name;
        }

        [[nodiscard]] bool is_active() const {
            return m_active;
        }

        void set_active(const bool active) {
            m_active = active;
        }

        [[nodiscard]] ecs::World& world() noexcept {
            return m_world;
        }

        [[nodiscard]] const ecs::World& world() const noexcept {
            return m_world;
        }

        [[nodiscard]] ecs::Entity root() const {
            return m_root;
        }

        [[nodiscard]] rendering::RenderSettings& render_settings() {
            return m_render_settings;
        }

        [[nodiscard]] const rendering::RenderSettings& render_settings() const {
            return m_render_settings;
        }

        [[nodiscard]] PrefabLibrary& prefabs() const noexcept {
            return *m_prefabs;
        }

        [[nodiscard]] Scattering& scattering() const noexcept {
            return *m_scattering;
        }

      private:
        std::string m_name;
        std::unique_ptr<PrefabLibrary> m_prefabs;
        std::unique_ptr<Scattering> m_scattering;
        ecs::World m_world;
        ecs::Entity m_root;
        rendering::RenderSettings m_render_settings;

        bool m_active{true};
    };
} // namespace star::scene
