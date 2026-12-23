#include "star/publish/asset_cooker.hpp"

#include <expected>
#include <set>

#include "star/resources/animation/animation_graph.hpp"
#include "star/resources/asset_meta.hpp"
#include "star/resources/material_asset.hpp"
#include "star/resources/pack/asset_codec.hpp"
#include "star/resources/pack/asset_pack_writer.hpp"
#include "star/resources/sound/sound_asset.hpp"
#include "star/resources/source/project_asset_source.hpp"
#include "star/runtime/game_manifest.hpp"
#include "star/scene/scene_serializer.hpp"

namespace star::publish {
    class Cooker {
      public:
        Cooker(const project::Project& project, const std::filesystem::path& pack_file,
               const scripting::CompiledCode& code, const CookProgress& progress)
            : m_project(project), m_source(project.root()), m_writer(pack_file), m_code(code), m_progress(progress) {}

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
            add_references(scene);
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
                add_prefab({.name = name});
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
                add_sound({.name = name});
        }

        void add_references(const nlohmann::json& node) {
            if (!node.is_structured())
                return;

            if (node.is_object()) {
                add_prefab(node.value("prefab", resources::AssetId{}));
                add_mesh(node.value("mesh", resources::AssetId{}));
                add_rig(node.value("rig", resources::AssetId{}));
                add_animation_graph(node.value("animation_graph", resources::AssetId{}));
                add_material(node.value("material", resources::AssetId{}));
                if (const auto terrain = node.find("terrain"); terrain != node.end() && terrain->is_object())
                    add(resources::AssetKind::File, terrain->get<resources::AssetId>(),
                        [this](const std::string& name) { return m_source.read_file(name); });
                if (const auto sound = node.find("sound"); sound != node.end() && sound->is_object())
                    add_sound(sound->get<resources::AssetId>());
                if (const auto texture = node.find("texture"); texture != node.end() && texture->is_object())
                    add_texture(texture->get<resources::AssetId>(), resources::TextureUse::Color);
                if (const auto shader = node.find("shader"); shader != node.end() && shader->is_object())
                    add_shader(shader->get<resources::AssetId>(), node.value("inputs", nlohmann::json::object()));
                add_texture(node.value("environment", resources::AssetId{}), resources::TextureUse::Environment);
                add_texture(node.value("color_table", resources::AssetId{}), resources::TextureUse::Table);
            }
            for (const auto& child : node)
                add_references(child);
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

        void add_prefab(const resources::AssetId& reference) {
            if (const auto asset = m_source.resolve(reference); asset && !m_prefabs.insert(asset->name).second)
                return;
            add(resources::AssetKind::Prefab, reference, [this](const std::string& name) {
                const auto document = m_source.load_document(resources::AssetKind::Prefab, name);
                if (document)
                    add_references(document->value("prefab", nlohmann::json::object()));
                return document.transform(resources::encode_document);
            });
        }

        void add_mesh(const resources::AssetId& reference) {
            add(resources::AssetKind::Mesh, reference,
                [this](const std::string& name) { return m_source.load_mesh(name).transform(resources::encode_mesh); });
        }

        void add_rig(const resources::AssetId& reference) {
            add(resources::AssetKind::Rig, reference,
                [this](const std::string& name) { return m_source.load_rig(name).transform(resources::encode_rig); });
        }

        void add_animation_graph(const resources::AssetId& reference) {
            add(resources::AssetKind::AnimationGraph, reference, [this](const std::string& name) {
                const auto document = m_source.load_document(resources::AssetKind::AnimationGraph, name);
                if (document) {
                    std::vector<std::string> problems;
                    const auto graph = resources::graph_from_json(*document, problems);
                    add_rig(graph.model);
                    for (const auto& more : graph.more_clips)
                        add_rig(more);
                }
                return document.transform(resources::encode_document);
            });
        }

        void add_sound(const resources::AssetId& reference) {
            const auto asset = m_source.resolve(reference);
            if (asset && resources::is_sound_file(asset->name)) {
                add(resources::AssetKind::File, *asset,
                    [this](const std::string& name) { return m_source.read_file(name); });
                return;
            }
            add(resources::AssetKind::Sound, reference, [this](const std::string& name) {
                const auto document = m_source.load_document(resources::AssetKind::Sound, name);
                if (document)
                    for (const auto& clip : resources::sound_clips(*document))
                        add_sound(clip);
                return document.transform(resources::encode_document);
            });
        }

        void add_material(const resources::AssetId& reference) {
            add(resources::AssetKind::Material, reference, [this](const std::string& name) {
                const auto document = m_source.load_document(resources::AssetKind::Material, name);
                if (document) {
                    for (const auto& [texture, use] : resources::material_textures(*document))
                        add_texture({.name = texture}, use);
                    const auto& body = resources::material_body(*document);
                    add_shader({.name = body.value("shader", std::string{})},
                               body.value("inputs", nlohmann::json::object()));
                }
                return document.transform(resources::encode_document);
            });
        }

        void add_shader(const resources::AssetId& reference, const nlohmann::json& inputs) {
            using Kind = resources::ShaderParameter::Kind;
            const auto asset = m_source.resolve(reference);
            const auto source = asset ? m_source.read_file(asset->name) : fail(resources::AssetError::NotFound);
            if (source)
                for (const auto& parameter :
                     resources::ShaderCompiler::parameters_of(std::string{source->begin(), source->end()}))
                    if (parameter.is_texture())
                        add_texture({.name = inputs.value(parameter.name, std::string{})},
                                    parameter.kind == Kind::ColorTexture ? resources::TextureUse::Color
                                                                         : resources::TextureUse::Data);
            add(resources::AssetKind::Shader, reference, [this](const std::string& name) {
                return m_source.load_shader(name, resources::ShaderCompiler::languages_of_this_system())
                    .transform(resources::encode_shader);
            });
        }

        void add_texture(const resources::AssetId& reference, const resources::TextureUse use) {
            add(resources::kind_of(use), reference, [this, use](const std::string& name) {
                return m_source.load_texture(name, use).transform(resources::encode_texture);
            });
        }

        template<typename Encode>
        void add(const resources::AssetKind kind, const resources::AssetId& reference, const Encode& encode) {
            if (reference.is_empty() || resources::is_builtin(reference.name))
                return;

            const auto asset = m_source.resolve(reference);
            if (asset && m_writer.contains(kind, asset->name))
                return;

            if (const auto bytes = asset ? encode(asset->name) : fail(resources::AssetError::NotFound); bytes)
                write(kind, *asset, *bytes);
            else
                m_missing.insert(reference.name.empty() ? reference.uuid.to_string() : reference.name);
        }

        void write(const resources::AssetKind kind, const resources::AssetId& asset, const std::vector<u8>& bytes) {
            m_writer.add(kind, asset.uuid, asset.name, bytes);
            ++m_asset_count;
            if (m_progress)
                m_progress(asset.name);
        }

        const project::Project& m_project;
        resources::ProjectAssetSource m_source;
        resources::AssetPackWriter m_writer;
        const scripting::CompiledCode& m_code;
        const CookProgress& m_progress;
        std::set<std::string> m_missing;
        std::set<std::string> m_prefabs;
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
                                               const scripting::CompiledCode& code, const CookProgress& progress) {
        return Cooker{project, pack_file, code, progress}.cook();
    }
} // namespace star::publish
