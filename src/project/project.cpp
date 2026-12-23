#include "star/project/project.hpp"

#include "star/core/json_file.hpp"
#include "star/core/version.hpp"

namespace star::project {
    constexpr const char* MANIFEST_KEY = "star_project";

    static std::filesystem::path find_manifest(const std::filesystem::path& dir) {
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
            if (entry.path().extension() == layout::PROJECT_EXTENSION &&
                !entry.path().filename().string().starts_with('.'))
                return entry.path();
        }
        return {};
    }

    std::string scene_file(const std::string& name) {
        std::filesystem::path file{name};
        if (file.extension() != layout::SCENE_EXTENSION)
            file += layout::SCENE_EXTENSION;
        if (file.empty() || *file.begin() != layout::ASSETS)
            file = layout::SCENES / file;
        return file.generic_string();
    }

    std::string_view describe(const ProjectError error) {
        switch (error) {
            case ProjectError::NameMissing:
                return "a project needs a name";
            case ProjectError::AlreadyExists:
                return "there is already something in this folder";
            case ProjectError::NotFound:
                return "there is no project here";
            case ProjectError::Malformed:
                return "the project file is damaged";
            case ProjectError::WriteFailed:
                return "the project could not be written";
        }
        return "unknown error";
    }

    std::filesystem::path free_path(const std::filesystem::path& folder, const std::string& name,
                                    const std::string_view extension) {
        const std::string ending{extension};
        auto path = folder / (name + ending);
        std::error_code ec;
        for (u32 number = 2; std::filesystem::exists(path, ec); ++number)
            path = folder / (name + " " + std::to_string(number) + ending);
        return path;
    }

    Result<Project, ProjectError> Project::create(const std::filesystem::path& parent_dir,
                                                  const std::string_view name) {
        if (name.empty())
            return fail(ProjectError::NameMissing);

        Project project;
        project.m_root = parent_dir / name;
        project.m_name = std::string{name};
        project.m_engine_version = std::string{VERSION};
        project.m_default_scene = std::string{layout::SCENES} + "/Main" + std::string{layout::SCENE_EXTENSION};

        std::error_code ec;
        if (std::filesystem::exists(project.m_root, ec))
            return fail(ProjectError::AlreadyExists, project.m_root.string());

        for (const std::string_view folder :
             {layout::CODE, layout::ASSETS, layout::SCENES, layout::CONFIG, layout::CACHE}) {
            std::filesystem::create_directories(project.m_root / folder, ec);
            if (ec)
                return fail(ProjectError::WriteFailed, (project.m_root / folder).string(), ec.message());
        }
        return project.save().transform([&project] { return std::move(project); });
    }

    Result<Project, ProjectError> Project::load(const std::filesystem::path& path) {
        std::error_code ec;
        const auto manifest = std::filesystem::is_directory(path, ec) ? find_manifest(path) : path;
        if (manifest.empty())
            return fail(ProjectError::NotFound, path.string());

        const auto document = read_json(manifest);
        if (!document) {
            const auto code =
                document.error() == JsonError::Unreadable ? ProjectError::NotFound : ProjectError::Malformed;
            return fail(code, manifest.string(), document.error().detail);
        }

        try {
            const auto& body = document->contains(MANIFEST_KEY) ? document->at(MANIFEST_KEY) : *document;
            Project project;
            project.m_root = manifest.parent_path();
            project.m_name = body.value("name", manifest.stem().string());
            project.m_engine_version = body.value("engine_version", std::string{VERSION});
            project.m_default_scene = body.value("default_scene", std::string{});
            project.m_settings = read_settings(body);
            return project;
        } catch (const nlohmann::json::exception& error) {
            return fail(ProjectError::Malformed, manifest.string(), error.what());
        }
    }

    Result<void, ProjectError> Project::save() const {
        nlohmann::json body{{"name", m_name}, {"engine_version", m_engine_version}, {"default_scene", m_default_scene}};
        write_settings(m_settings, body);
        const nlohmann::json document{{MANIFEST_KEY, std::move(body)}};
        if (const auto error = write_file(manifest_path(), document.dump(4)))
            return fail(ProjectError::WriteFailed, manifest_path().string(), error.message());
        return {};
    }

    std::filesystem::path Project::manifest_path() const {
        return m_root / (m_name + std::string{layout::PROJECT_EXTENSION});
    }

    std::filesystem::path Project::resolve(const std::filesystem::path& relative) const {
        if (relative.is_absolute())
            return relative;
        return m_root / relative;
    }

    std::filesystem::path Project::to_relative(const std::filesystem::path& absolute) const {
        std::error_code ec;
        const std::filesystem::path rel = std::filesystem::relative(absolute, m_root, ec);
        if (ec || rel.empty() || *rel.begin() == "..")
            return absolute;
        return rel;
    }

    std::filesystem::path Project::new_scene_path(const std::string& name) const {
        return free_path(scenes_dir(), name, layout::SCENE_EXTENSION);
    }
} // namespace star::project
