#include "star/scene/scene_manager.hpp"

#include "star/core/logger.hpp"

namespace star::scene {
    Scene& SceneManager::create_scene(const std::string& name) {
        const auto [it, created] = m_scenes.try_emplace(name);
        if (created) {
            it->second = std::make_unique<Scene>(name);
            if (!m_active_scene)
                activate(it->second.get());
        }
        return *it->second;
    }

    void SceneManager::destroy_scene(const std::string& name) {
        const auto it = m_scenes.find(name);
        if (it == m_scenes.end())
            return;

        if (m_active_scene == it->second.get())
            activate(nullptr);
        m_scenes.erase(it);
        STAR_LOG_INFO(LogCategory::Scene, "Destroyed the scene '{}'", name);
    }

    Scene* SceneManager::scene(const std::string& name) const {
        const auto it = m_scenes.find(name);
        return it != m_scenes.end() ? it->second.get() : nullptr;
    }

    bool SceneManager::set_active_scene(const std::string& name) {
        auto* target = scene(name);
        if (!target) {
            STAR_LOG_ERROR(LogCategory::Scene, "There is no scene '{}' to make active", name);
            return false;
        }
        if (target != m_active_scene)
            activate(target);
        return true;
    }

    void SceneManager::update(const f32 delta_time) const {
        if (m_active_scene)
            m_active_scene->update(delta_time);
    }

    void SceneManager::activate(Scene* scene) {
        if (m_active_scene)
            m_active_scene->set_active(false);
        m_active_scene = scene;
        if (m_active_scene) {
            m_active_scene->set_active(true);
            STAR_LOG_INFO(LogCategory::Scene, "The active scene is '{}'", m_active_scene->name());
        }
        if (m_active_scene_changed)
            m_active_scene_changed(m_active_scene);
    }
} // namespace star::scene
