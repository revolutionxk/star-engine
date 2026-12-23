#include "star/resources/source/asset_references.hpp"

#include <algorithm>
#include <array>

#include "star/graphics/device.hpp"
#include "star/resources/animation/animation_graph.hpp"
#include "star/resources/import/shader_compiler.hpp"
#include "star/resources/material_asset.hpp"
#include "star/resources/sound/sound_asset.hpp"

namespace star::resources {
    constexpr std::array DOCUMENTS{AssetKind::Prefab, AssetKind::Material, AssetKind::AnimationGraph, AssetKind::Sound};

    static AssetId asset_in(const nlohmann::json& node, const char* key) {
        const auto found = node.find(key);
        return found != node.end() && found->is_object() ? found->get<AssetId>() : AssetId{};
    }

    bool is_raw(const AssetKind kind) noexcept {
        switch (kind) {
            case AssetKind::Mesh:
            case AssetKind::Rig:
            case AssetKind::ColorTexture:
            case AssetKind::DataTexture:
            case AssetKind::NormalTexture:
            case AssetKind::Environment:
            case AssetKind::File:
            case AssetKind::Shader:
                return true;
            default:
                return false;
        }
    }

    static Result<RawShader, AssetError> read_ready_shader(AssetSource& source, const graphics::Device& device,
                                                           const std::string& name) {
        const std::vector languages{device.caps().shader_language};
        if (!source.has_shader_ready(name, languages))
            return fail(AssetError::Unsupported, name, "it still has to be compiled");
        auto shader = source.load_shader(name, languages);
        if (shader)
            compile_ahead(device, *shader);
        return shader;
    }

    Result<RawAsset, AssetError> read_raw(AssetSource& source, const graphics::Device& device,
                                          const AssetReference& reference) {
        const auto as_raw = [](auto asset) { return RawAsset{std::move(asset)}; };
        const auto& name = reference.asset.name;
        switch (reference.kind) {
            case AssetKind::Mesh:
                return source.load_mesh(name).transform(as_raw);
            case AssetKind::Rig:
                return source.load_rig(name).transform(as_raw);
            case AssetKind::File:
                return source.read_file(name).transform(as_raw);
            case AssetKind::Shader:
                return read_ready_shader(source, device, name).transform(as_raw);
            default:
                return source.load_texture(name, reference.use).transform(as_raw);
        }
    }

    AssetReferences::AssetReferences(AssetSource& source, Found found, Missing missing)
        : m_source(source), m_found(std::move(found)), m_missing(std::move(missing)) {}

    void AssetReferences::follow(const nlohmann::json& node) {
        look_in(node);
        open_documents();
    }

    void AssetReferences::follow_prefab(const AssetId& prefab) {
        add(AssetKind::Prefab, prefab);
        open_documents();
    }

    void AssetReferences::follow_sound(const AssetId& sound) {
        add_sound(sound);
        open_documents();
    }

    void AssetReferences::look_in(const nlohmann::json& node) {
        if (!node.is_structured())
            return;

        if (node.is_object()) {
            add(AssetKind::Mesh, asset_in(node, "mesh"));
            add(AssetKind::Rig, asset_in(node, "rig"));
            add(AssetKind::Prefab, asset_in(node, "prefab"));
            add(AssetKind::Material, asset_in(node, "material"));
            add(AssetKind::AnimationGraph, asset_in(node, "animation_graph"));
            add(AssetKind::File, asset_in(node, "terrain"));
            add_sound(asset_in(node, "sound"));
            add_shader(asset_in(node, "shader"), node.value("inputs", nlohmann::json::object()));
            add_texture(asset_in(node, "texture"), TextureUse::Color);
            add_texture(asset_in(node, "environment"), TextureUse::Environment);
            add_texture(asset_in(node, "color_table"), TextureUse::Table);
        }
        for (const auto& child : node)
            look_in(child);
    }

    void AssetReferences::add(const AssetKind kind, const AssetId& id, const TextureUse use) {
        if (id.is_empty() || is_builtin(id.name))
            return;
        const auto asset = m_source.resolve(id);
        if (!asset) {
            m_missing(id.name.empty() ? id.uuid.to_string() : id.name);
            return;
        }
        const AssetReference reference{kind, *asset, use};
        if (!m_seen.insert(reference.key()).second)
            return;
        m_found(reference);
        if (std::ranges::contains(DOCUMENTS, kind))
            m_documents.push_back(reference);
    }

    void AssetReferences::add_texture(const AssetId& id, const TextureUse use) {
        add(kind_of(use), id, use);
    }

    void AssetReferences::add_sound(const AssetId& id) {
        const auto asset = id.is_empty() ? std::nullopt : m_source.resolve(id);
        add(asset && is_sound_file(asset->name) ? AssetKind::File : AssetKind::Sound, id);
    }

    void AssetReferences::add_shader(const AssetId& id, const nlohmann::json& inputs) {
        if (id.is_empty() || is_builtin(id.name))
            return;
        const auto asset = m_source.resolve(id);
        const auto source = asset ? m_source.read_file(asset->name) : fail(AssetError::NotFound);
        if (source)
            for (const auto& parameter : ShaderCompiler::parameters_of(std::string{source->begin(), source->end()}))
                if (parameter.is_texture())
                    add_texture({.name = inputs.value(parameter.name, std::string{})},
                                parameter.kind == ShaderParameter::Kind::ColorTexture ? TextureUse::Color
                                                                                      : TextureUse::Data);
        add(AssetKind::Shader, id);
    }

    void AssetReferences::open_documents() {
        while (!m_documents.empty()) {
            const auto [kind, asset, use] = m_documents.front();
            m_documents.pop_front();
            if (const auto document = m_source.load_document(kind, asset.name))
                look_in_document(kind, *document);
        }
    }

    void AssetReferences::look_in_document(const AssetKind kind, const nlohmann::json& document) {
        if (kind == AssetKind::Prefab) {
            look_in(document.value("prefab", nlohmann::json::object()));
        } else if (kind == AssetKind::Material) {
            for (const auto& [texture, use] : material_textures(document))
                add_texture({.name = texture}, use);
            const auto& body = material_body(document);
            add_shader({.name = body.value("shader", std::string{})}, body.value("inputs", nlohmann::json::object()));
        } else if (kind == AssetKind::Sound) {
            for (const auto& clip : sound_clips(document))
                add_sound(clip);
        } else {
            std::vector<std::string> problems;
            const auto graph = graph_from_json(document, problems);
            add(AssetKind::Rig, graph.model);
            for (const auto& more : graph.more_clips)
                add(AssetKind::Rig, more);
        }
    }
} // namespace star::resources
