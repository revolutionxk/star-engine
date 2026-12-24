#include "star/application/graphics_settings.hpp"

#include "star/core/json_file.hpp"
#include "star/core/logger.hpp"
#include "star/core/platform.hpp"
#include "star/core/reflection/json.hpp"

namespace star::application {
    static void warn(const std::string& problem) {
        STAR_LOG_WARN(LogCategory::Application, "Graphics settings: {}", problem);
    }

    void to_json(nlohmann::json& j, const GraphicsSettings& settings) {
        j = reflection::write_json(settings);
        j["quality"] = reflection::write_json(settings.quality);
    }

    void from_json(const nlohmann::json& j, GraphicsSettings& settings) {
        reflection::read_json(j, settings, warn);
        reflection::read_json(j.value("quality", nlohmann::json::object()), settings.quality, warn);
    }

    static GraphicsSettings first_settings() {
#ifdef STAR_PLATFORM_MOBILE
        return {.quality = rendering::RenderQuality::of(rendering::QualityLevel::Low)};
#else
        return {};
#endif
    }

    GraphicsSettings GraphicsSettings::load(const std::filesystem::path& file) {
        const auto document = read_json(file);
        return document && document->is_object() ? document->get<GraphicsSettings>() : first_settings();
    }

    void GraphicsSettings::save(const std::filesystem::path& file) const {
        if (const auto error = write_file(file, nlohmann::json(*this).dump(2)))
            warn(error.message());
    }
} // namespace star::application
