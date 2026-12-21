#include "star/publish/asset_cooker.hpp"

#include <set>

#include "star/resources/material_asset.hpp"
#include "star/resources/pack/asset_codec.hpp"
#include "star/resources/pack/asset_pack_writer.hpp"
#include "star/resources/source/project_asset_source.hpp"
#include "star/runtime/game_manifest.hpp"

namespace star::publish {
    namespace detail {
        class Cooker {
          public:
            Cooker(const project::Project& project, const std::filesystem::path& pack_file,
                   const CookProgress& progress)
                : m_project(project), m_source(project.root()), m_writer(pack_file), m_progress(progress) {}

            std::expected<CookReport, CookError> cook() {
                const auto& first_scene = m_project.default_scene();
                const auto scene = m_source.load_document(resources::AssetKind::Scene, first_scene);
                if (!scene)
                    return std::unexpected(CookError::SceneMissing);

                const runtime::GameManifest manifest{.title = m_project.name(), .default_scene = first_scene};
                m_writer.add(resources::AssetKind::Project, {}, runtime::MANIFEST_NAME,
                             resources::encode_document(runtime::to_json(manifest)));
                write(resources::AssetKind::Scene, {.name = first_scene}, resources::encode_document(*scene));
                add_references(*scene);

                if (!m_writer.finish())
                    return std::unexpected(CookError::WriteFailed);
                return CookReport{m_asset_count, {m_missing.begin(), m_missing.end()}};
            }

          private:
            void add_references(const nlohmann::json& node) {
                if (!node.is_structured())
                    return;

                const auto reference = [&node](const char* key) {
                    const auto it = node.find(key);
                    return it != node.end() && it->is_string() ? resources::read_asset_id(node, key)
                                                               : resources::AssetId{};
                };
                if (node.is_object()) {
                    add_mesh(reference("Mesh"));
                    add_material(reference("Material"));
                    add_texture(reference("Environment"), resources::TextureUse::Environment);
                }
                for (const auto& child : node)
                    add_references(child);
            }

            void add_mesh(const resources::AssetId& reference) {
                add(resources::AssetKind::Mesh, reference, [this](const std::string& name) {
                    return m_source.load_mesh(name).transform(resources::encode_mesh);
                });
            }

            void add_material(const resources::AssetId& reference) {
                add(resources::AssetKind::Material, reference, [this](const std::string& name) {
                    const auto document = m_source.load_document(resources::AssetKind::Material, name);
                    if (document)
                        for (const auto& [texture, use] : resources::material_textures(*document))
                            add_texture({.name = texture}, use);
                    return document.transform(resources::encode_document);
                });
            }

            void add_texture(const resources::AssetId& reference, const resources::TextureUse use) {
                add(resources::kind_of(use), reference, [this, use](const std::string& name) {
                    return m_source.load_texture(name, use).transform(resources::encode_texture);
                });
            }

            template<typename Encode>
            void add(const resources::AssetKind kind, const resources::AssetId& reference, const Encode& encode) {
                const bool is_set = reference.uuid.is_valid() || !reference.name.empty();
                if (!is_set || resources::is_builtin(reference.name))
                    return;

                const auto asset = m_source.resolve(reference);
                if (asset && m_writer.contains(kind, asset->name))
                    return;

                const auto bytes = asset ? encode(asset->name) : std::nullopt;
                if (bytes)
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
            const CookProgress& m_progress;
            std::set<std::string> m_missing;
            std::size_t m_asset_count{0};
        };
    } // namespace detail

    std::expected<CookReport, CookError> cook_project(const project::Project& project,
                                                      const std::filesystem::path& pack_file,
                                                      const CookProgress& progress) {
        return detail::Cooker{project, pack_file, progress}.cook();
    }
} // namespace star::publish
