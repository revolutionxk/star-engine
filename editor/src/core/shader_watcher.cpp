#include "shader_watcher.hpp"

#include "star/resources/resource_manager.hpp"

namespace star::editor {
    constexpr f32 SECONDS_BETWEEN_LOOKS = 0.4f;

    void ShaderWatcher::update(const std::filesystem::path& project, const f32 delta_time) {
        for (const auto& [shader, name, result, is_new] : m_resources.collect_shaders())
            m_compiled(name, result, is_new);

        m_waited += delta_time;
        if (m_waited < SECONDS_BETWEEN_LOOKS)
            return;
        m_waited = 0.0f;

        for (const auto shader : m_resources.all<resources::Shader>()) {
            const auto name = m_resources.id_of(shader).name;
            std::error_code ec;
            const auto written = std::filesystem::last_write_time(project / name, ec);
            if (ec)
                continue;
            const auto [seen, is_new] = m_seen.try_emplace(name, written);
            if (is_new || seen->second == written)
                continue;
            seen->second = written;
            m_resources.reload_shader_aside(shader);
        }
    }
} // namespace star::editor
