#include "star/scene/scene.hpp"

#include "star/core/common.hpp"
#include "star/scene/prefab_library.hpp"
#include "star/scene/scattering.hpp"
#include "world_module.hpp"

namespace star::scene {
    Scene::Scene(std::string name)
        : m_name(std::move(name)), m_prefabs(std::make_unique<PrefabLibrary>()),
          m_scattering(std::make_unique<Scattering>()) {
        STAR_LOG_INFO(LogCategory::Scene, "Creating scene '{}'", m_name);

        auto& world = m_world.native();
        world.import<WorldModule>();

        m_root = world.entity((m_name + "_Root").c_str());
    }

    Scene::~Scene() = default;

    ecs::Entity Scene::create_entity(const std::string& name) {
        return create_entity(name, m_root);
    }

    ecs::Entity Scene::create_entity(const std::string& name, const ecs::Entity& parent) {
        const auto entity = m_world.create();
        ecs::reparent(entity.native(), parent.id(), name);
        return entity;
    }

    ecs::Entity Scene::find_entity(const std::string& name) const {
        const auto& world = m_world.native();
        return m_world.entity(ecs_lookup_child(world, m_root.id(), name.c_str()));
    }

    void Scene::update(const f32 delta_time) {
        if (m_active)
            m_world.progress(delta_time);
    }
} // namespace star::scene
