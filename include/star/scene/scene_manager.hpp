#pragma once

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>

#include "scene.hpp"

namespace star::scene {
    class SceneManager {
      public:
        using ActiveSceneCallback = std::function<void(Scene*)>;

        Scene& create_scene(const std::string& name);
        void destroy_scene(const std::string& name);

        [[nodiscard]] Scene* scene(const std::string& name) const;

        [[nodiscard]] Scene* active_scene() const noexcept {
            return m_active_scene;
        }

        bool set_active_scene(const std::string& name);

        void on_active_scene_changed(ActiveSceneCallback callback) {
            m_active_scene_changed = std::move(callback);
        }

        void update(f32 delta_time) const;

      private:
        void activate(Scene* scene);

        std::unordered_map<std::string, std::unique_ptr<Scene>> m_scenes;
        Scene* m_active_scene{nullptr};
        ActiveSceneCallback m_active_scene_changed;
    };
} // namespace star::scene
