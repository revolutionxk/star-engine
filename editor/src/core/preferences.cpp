#include "preferences.hpp"

#include "project_manager.hpp"
#include "star/core/json_file.hpp"
#include "star/core/logger.hpp"

namespace star::editor {
    std::filesystem::path Preferences::file() {
        return ProjectManager::config_dir() / "editor.json";
    }

    Preferences Preferences::load(const std::filesystem::path& file) {
        Preferences preferences;
        const auto document = read_json(file);
        if (!document || !document->is_object())
            return preferences;
        describe([&](const char* name, auto member) {
            auto& value = preferences.*member;
            const auto saved = document->find(name);
            if (saved != document->end() && saved->type() == nlohmann::json(value).type())
                value = saved->template get<std::remove_reference_t<decltype(value)>>();
        });
        preferences.layout = document->value("layout", nlohmann::json::object());
        preferences.own_layout = document->value("own_layout", nlohmann::json{});
        return preferences;
    }

    void Preferences::save(const std::filesystem::path& file) const {
        nlohmann::json document{{"layout", layout}, {"own_layout", own_layout}};
        describe([&](const char* name, auto member) { document[name] = this->*member; });
        if (const auto error = write_file(file, document.dump(2)))
            STAR_LOG_WARN(LogCategory::Editor, "The preferences were not saved. {}", error.message());
    }
} // namespace star::editor
