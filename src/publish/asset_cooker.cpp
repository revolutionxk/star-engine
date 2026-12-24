#include "star/publish/asset_cooker.hpp"

#include <expected>
#include <set>

#include "star/resources/asset_meta.hpp"
#include "star/resources/pack/asset_codec.hpp"
#include "star/resources/pack/asset_pack_writer.hpp"
#include "star/resources/sound/sound_asset.hpp"
#include "star/resources/source/asset_references.hpp"
#include "star/resources/source/project_asset_source.hpp"
#include "star/runtime/game_manifest.hpp"
#include "star/scene/scene_serializer.hpp"

namespace star::publish {
    class Cooker {
      public:
        Cooker(const project::Project& project, const std::filesystem::path& pack_file,
               const scripting::CompiledCode& code, const CookProgress& progress, const graphics::BlockFamily textures)
            : m_project(project), m_source(project.root(), textures),
              m_references(
                  m_source, [this](const auto& reference) { add(reference); },
                  [this](const std::string& name) { m_missing.insert(name); }),
              m_writer(pack_file), m_code(code), m_progress(progress) {}

        Result<CookReport, CookError> cook() {
            const auto& first_scene = m_project.default_scene();
            const auto scene = read_scene(first_scene);
            if (!scene)
                return fail(CookError::SceneMissing, first_scene, scene.error());

            const runtime::GameManifest manifest{
                .title = m_project.name(), .default_scene = first_scene, .settings = m_project.settings()};
            m_writer.add(resources::AssetKind::Project, {}, runtime::MANIFEST_NAME,
                         resources::encode_document(runtime::to_json(manifest)));
            add_scene(first_scene, *scene);
            if (m_code.is_usable()) {
                add_what_scripts_open();
                for (const auto extension : project::layout::STYLE_EXTENSIONS)
                    for (const auto& name : files_of_kind(m_project.code_dir(), extension))
                        add_file(name);
                write(resources::AssetKind::File, {.name = runtime::CODE_FILE}, m_code.code);
                write(resources::AssetKind::File, {.name = runtime::SYMBOLS_FILE}, m_code.symbols);
            }
            add_ui_files();
            if (const auto written = m_writer.finish(); !written)
                return fail(CookError::WriteFailed, written.error().subject, written.error().detail);
            return CookReport{m_asset_count, {m_missing.begin(), m_missing.end()}};
        }

      private:
        [[nodiscard]] std::expected<nlohmann::json, std::string> read_scene(const std::string& name) {
            auto document = m_source.load_document(resources::AssetKind::Scene, name);
            if (!document)
                return std::unexpected(std::string{describe(document.error().code)});
            return scene::upgrade_scene(std::move(*document)).transform_error([](const auto& error) {
                return std::string{describe(error.code)};
            });
        }

        void add_scene(const std::string& name, const nlohmann::json& scene) {
            write(resources::AssetKind::Scene, {.name = name}, resources::encode_document(scene));
            m_references.follow(scene);
        }

        template<typename Predicate>
        [[nodiscard]] std::vector<std::string> files_where(const std::filesystem::path& folder,
                                                           const Predicate& is_wanted) const {
            std::vector<std::string> names;
            std::error_code ec;
            for (std::filesystem::recursive_directory_iterator it{folder, ec}, end; !ec && it != end; it.increment(ec))
                if (is_wanted(it->path()))
                    names.push_back(m_project.to_relative(it->path()).generic_string());
            return names;
        }

        [[nodiscard]] std::vector<std::string> files_of_kind(const std::filesystem::path& folder,
                                                             const std::string_view extension) const {
            return files_where(folder, [extension](const auto& file) { return file.extension() == extension; });
        }

        void add_what_scripts_open() {
            for (const auto& name : files_of_kind(m_project.assets_dir(), project::layout::PREFAB_EXTENSION))
                m_references.follow_prefab({.name = name});
            add_sounds();
            for (const auto& name : files_of_kind(m_project.assets_dir(), project::layout::SCENE_EXTENSION)) {
                if (name == m_project.default_scene())
                    continue;
                if (const auto scene = read_scene(name))
                    add_scene(name, *scene);
                else
                    m_missing.insert(name);
            }
        }

        void add_sounds() {
            const auto is_sound = [](const auto& file) { return resources::is_sound(file.filename().string()); };
            for (const auto& name : files_where(m_project.resolve(project::layout::SOUNDS), is_sound))
                m_references.follow_sound({.name = name});
        }

        void add_ui_files() {
            std::error_code ec;
            for (std::filesystem::recursive_directory_iterator it{m_project.root() / project::layout::UI, ec}, end;
                 !ec && it != end; it.increment(ec)) {
                if (!it->is_regular_file(ec) || it->path().extension() == resources::META_EXTENSION)
                    continue;
                add_file(m_project.to_relative(it->path()).generic_string());
            }
        }

        void add_file(const std::string& name) {
            if (const auto bytes = m_source.read_file(name))
                write(resources::AssetKind::File, {.name = name}, *bytes);
            else
                m_missing.insert(name);
        }

        [[nodiscard]] Result<std::vector<u8>, resources::AssetError>
        encoded(const resources::AssetReference& reference) {
            using resources::AssetKind;
            const auto& name = reference.asset.name;
            switch (reference.kind) {
                case AssetKind::Mesh:
                    return m_source.load_mesh(name).transform(resources::encode_mesh);
                case AssetKind::Rig:
                    return m_source.load_rig(name).transform(resources::encode_rig);
                case AssetKind::File:
                    return m_source.read_file(name);
                case AssetKind::Shader:
                    return m_source.load_shader(name, resources::ShaderCompiler::languages_of_this_system())
                        .transform(resources::encode_shader);
                case AssetKind::Prefab:
                case AssetKind::Material:
                case AssetKind::AnimationGraph:
                case AssetKind::Sound:
                    return m_source.load_document(reference.kind, name).transform(resources::encode_document);
                default:
                    return m_source.load_texture(name, reference.use).transform(resources::encode_texture);
            }
        }

        void add(const resources::AssetReference& reference) {
            if (const auto bytes = encoded(reference))
                write(reference.kind, reference.asset, *bytes);
            else
                m_missing.insert(reference.asset.name);
        }

        void write(const resources::AssetKind kind, const resources::AssetId& asset, const std::vector<u8>& bytes) {
            m_writer.add(kind, asset.uuid, asset.name, bytes);
            ++m_asset_count;
            if (m_progress)
                m_progress(asset.name);
        }

        const project::Project& m_project;
        resources::ProjectAssetSource m_source;
        resources::AssetReferences m_references;
        resources::AssetPackWriter m_writer;
        const scripting::CompiledCode& m_code;
        const CookProgress& m_progress;
        std::set<std::string> m_missing;
        std::size_t m_asset_count{0};
    };

    std::string_view describe(const CookError error) {
        switch (error) {
            case CookError::SceneMissing:
                return "the first scene is missing or damaged";
            case CookError::WriteFailed:
                return "the game files could not be written";
        }
        return "unknown error";
    }

    Result<CookReport, CookError> cook_project(const project::Project& project, const std::filesystem::path& pack_file,
                                               const scripting::CompiledCode& code, const CookProgress& progress,
                                               const graphics::BlockFamily textures) {
        return Cooker{project, pack_file, code, progress, textures}.cook();
    }
} // namespace star::publish
