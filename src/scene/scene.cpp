#include "star/scene/scene.hpp"

#include "star/core/common.hpp"
#include "world_module.hpp"

namespace star::scene {
    Scene::Scene(const std::string& name) : m_name(name) {
        STAR_LOG_INFO(LogCategory::Scene, "Creating scene '{}'", m_name);

        auto& world = m_world.native();
        world.import <WorldModule>();

        m_root = world.entity((m_name + "_Root").c_str());
    }

    Entity Scene::create_entity(const std::string& name) const {
        return create_entity(name, Entity{m_root});
    }

    Entity Scene::create_entity(const std::string& name, const Entity& parent) const {
        const auto entity = m_world.native().entity();
        ecs::reparent(entity, parent.id(), name);
        return Entity{entity};
    }

    Entity Scene::find_entity(const std::string& name) const {
        const auto& world = m_world.native();
        return Entity{world.entity(ecs_lookup_child(world, m_root, name.c_str()))};
    }

    void Scene::update(const float dt) {
        if (!m_active)
            return;

        m_world.progress(dt);
    }
} // namespace star::scene
