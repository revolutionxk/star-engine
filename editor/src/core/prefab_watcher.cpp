#include "prefab_watcher.hpp"

#include "star/scene/prefab.hpp"
#include "star/scene/prefab_library.hpp"
#include "star/scene/scene.hpp"

namespace star::editor {
    constexpr f32 SECONDS_BETWEEN_LOOKS = 0.4f;

    void PrefabWatcher::update(const std::filesystem::path& project, scene::Scene& scene,
                               resources::ResourceManager& resources, const f32 delta_time) {
        m_waited += delta_time;
        if (m_waited < SECONDS_BETWEEN_LOOKS)
            return;
        m_waited = 0.0f;

        bool has_changed = false;
        for (const auto& name : scene.prefabs().opened()) {
            std::error_code ec;
            const auto written = std::filesystem::last_write_time(project / name, ec);
            if (ec)
                continue;
            const auto [seen, is_new] = m_seen.try_emplace(name, written);
            has_changed |= !is_new && seen->second != written;
            seen->second = written;
        }
        if (has_changed)
            scene::refresh_instances(scene, resources);
    }
} // namespace star::editor
