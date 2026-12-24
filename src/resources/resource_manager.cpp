#include "star/resources/resource_manager.hpp"

#include <algorithm>
#include <array>
#include <ranges>
#include <span>
#include <utility>

#include "shader/builtin_shader_registry.hpp"
#include "star/core/common.hpp"
#include "star/core/file.hpp"
#include "star/core/job_system.hpp"
#include "star/graphics/buffer.hpp"
#include "star/graphics/device.hpp"
#include "star/graphics/shader.hpp"
#include "star/resources/asset_meta.hpp"
#include "star/resources/import/shader_compiler.hpp"
#include "star/resources/material_asset.hpp"
#include "star/resources/sound/sound_asset.hpp"
#include "star/resources/source/project_asset_source.hpp"
#include "star/resources/texture/mipmaps.hpp"
#include "star/resources/texture/texture_store.hpp"

namespace star::resources {
    constexpr std::array INTERFACE_SHADERS{BuiltinShader::Ui,      BuiltinShader::UiGradient, BuiltinShader::UiPicture,
                                           BuiltinShader::UiBlend, BuiltinShader::UiBlur,     BuiltinShader::UiShadow,
                                           BuiltinShader::ImGui};

    static std::string_view variant_of(const TextureUse use) {
        switch (use) {
            case TextureUse::Data:
                return "data";
            case TextureUse::Normal:
                return "normal";
            case TextureUse::Environment:
                return "environment";
            case TextureUse::Table:
                return "table";
            case TextureUse::Color:
                break;
        }
        return {};
    }

    static bool can_shrink(const Texture& texture) {
        return texture.use != TextureUse::Environment && texture.use != TextureUse::Table && texture.mip_levels > 1;
    }

    static UUID uuid_for(const std::string& name, const UUID& uuid) {
        return uuid.is_valid() || is_builtin(name) ? uuid : UUID::generate();
    }

    template<typename T>
    static Result<Handle<T>, AssetError> added(const Handle<T> handle, const std::string& name) {
        if (!handle.is_valid())
            return fail(AssetError::UploadFailed, name);
        return handle;
    }

    ResourceManager::ResourceManager(graphics::Device& device)
        : m_device(device), m_asset_source(std::make_unique<ProjectAssetSource>(std::filesystem::path{})) {
        create_default_assets();
    }

    ResourceManager::~ResourceManager() {
        const auto everything = [](const AssetId&) { return true; };
        remove_if<Material>(everything);
        remove_if<Mesh>(everything);
        remove_if<Texture>(everything);
        remove_if<Shader>(everything);
        for (const auto program : m_programs)
            if (program.is_valid())
                m_device.destroy_shader(program);
    }

    void ResourceManager::compile_programs() {
        auto& jobs = *m_jobs;
        std::set<const u8*> seen;
        std::vector<std::span<const u8>> code;
        const auto add = [&](const BuiltinShader shader) {
            for (const auto stage : embedded_code(shader))
                if (!stage.empty() && seen.insert(stage.data()).second)
                    code.push_back(stage);
        };
        std::ranges::for_each(INTERFACE_SHADERS, add);
        const auto first = static_cast<u32>(code.size());
        jobs.parallel_for(first, 1, [&](const u32 begin, const u32 end) {
            for (const auto stage : std::span{code}.subspan(begin, end - begin))
                m_device.compile_ahead(stage);
        });

        for (std::size_t shader = 0; shader < m_programs.size(); ++shader)
            add(static_cast<BuiltinShader>(shader));
        *m_programs_on_the_way = static_cast<u32>(code.size()) - first;
        for (const auto stage : code | std::views::drop(first))
            jobs.dispatch_aside([stage, &device = m_device, left = m_programs_on_the_way] {
                device.compile_ahead(stage);
                --*left;
            });
    }

    void ResourceManager::set_asset_root(std::filesystem::path root) {
        m_asset_root = std::move(root);
        set_asset_source(std::make_unique<ProjectAssetSource>(m_asset_root, m_device.caps().block_family));
    }

    void ResourceManager::set_asset_source(std::unique_ptr<AssetSource> source) {
        const auto from_project = [](const AssetId& id) { return !is_builtin(id.name); };
        remove_if<Material>(from_project);
        remove_if<Mesh>(from_project);
        remove_if<Rig>(from_project);
        remove_if<AnimationGraph>(from_project);
        remove_if<Sound>(from_project);
        remove_if<SoundClip>(from_project);
        remove_if<Terrain>(from_project);
        remove_if<Texture>(from_project);
        remove_if<Shader>(from_project);
        m_shader_work.clear();
        m_asset_source = std::move(source);
    }

    Result<std::vector<u8>, AssetError> ResourceManager::read_file(const std::string& name) const {
        return m_asset_source->read_file(name);
    }

    std::optional<AssetId> ResourceManager::resolve(const AssetId& id) const {
        return m_asset_source->resolve(id);
    }

    Result<nlohmann::json, AssetError> ResourceManager::load_document(const AssetKind kind,
                                                                      const std::string& name) const {
        return m_asset_source->load_document(kind, name);
    }

    TextureStore ResourceManager::texture_store() const {
        return TextureStore::of_project(m_asset_root, m_device.caps().block_family);
    }

    void ResourceManager::set_largest_texture(const u32 side) {
        const u32 smallest_change = std::min(side, m_largest_texture);
        if (side == std::exchange(m_largest_texture, side))
            return;
        for (const auto handle : m_textures.all()) {
            auto& texture = *m_textures.get(handle);
            const auto name = m_textures.id_of(handle).name;
            if (is_builtin(name) || !can_shrink(texture) || std::max(texture.width, texture.height) <= smallest_change)
                continue;
            auto raw = m_asset_source->load_texture(name, texture.use);
            if (!raw)
                continue;
            auto resized = to_texture(std::move(*raw));
            if (!upload(resized, name))
                continue;
            resized.pixels = {};
            release(std::exchange(texture, std::move(resized)));
        }
        release_asset_cache();
    }

    void ResourceManager::release_asset_cache() const {
        m_asset_source->release_cache();
    }

    void ResourceManager::follow_moved_file(const std::string& from, const std::string& to) {
        m_asset_source->follow_moved_file(from, to);
        const auto follow = [&](auto&... assets) { (assets.follow_moved_file(from, to), ...); };
        follow(m_materials, m_meshes, m_rigs, m_animation_graphs, m_sounds, m_sound_clips, m_terrains, m_textures,
               m_shaders);
    }

    template<Asset T, typename Load>
    Result<Handle<T>, AssetError> ResourceManager::load(const AssetId& id, const std::string_view variant,
                                                        const Load& read_and_add) {
        if (is_builtin(id.name)) {
            if (const auto builtin = find<T>(id.name); builtin.is_valid())
                return builtin;
            return fail(AssetError::NotFound, id.name);
        }

        if (const auto loaded = assets<T>().find(id.uuid, variant); loaded.is_valid())
            return loaded;

        const auto asset = m_asset_source->resolve(id);
        if (const auto loaded = assets<T>().find(asset ? asset->uuid : UUID{}, variant); loaded.is_valid())
            return loaded;
        if (const auto loaded = assets<T>().find(asset ? asset->name : id.name, variant); loaded.is_valid())
            return loaded;
        if (!asset)
            return fail(AssetError::NotFound, id.name.empty() ? id.uuid.to_string() : id.name);
        return read_and_add(*asset);
    }

    Result<Handle<Mesh>, AssetError> ResourceManager::made(const AssetId& asset, RawMesh raw) {
        return added(add(asset.name, to_mesh(std::move(raw)), asset.uuid), asset.name);
    }

    Result<Handle<Rig>, AssetError> ResourceManager::made(const AssetId& asset, Rig rig) {
        return add(asset.name, std::move(rig), asset.uuid);
    }

    Result<Handle<Texture>, AssetError> ResourceManager::made(const AssetId& asset, RawTexture raw) {
        return added(add(asset.name, to_texture(std::move(raw)), asset.uuid), asset.name);
    }

    Result<Handle<Shader>, AssetError> ResourceManager::made(const AssetId& asset, const RawShader& raw) {
        return program_shader(asset.name, raw).transform([&](Shader shader) {
            return m_shaders.add(asset, std::move(shader));
        });
    }

    Result<Handle<SoundClip>, AssetError> ResourceManager::made_clip(const AssetId& asset, std::vector<u8> bytes) {
        return m_sound_clips.add(asset, {std::make_shared<const std::vector<u8>>(std::move(bytes))});
    }

    Result<Handle<Terrain>, AssetError> ResourceManager::made_terrain(const AssetId& asset,
                                                                      const std::vector<u8>& bytes) {
        auto terrain = decode_terrain(bytes);
        if (!terrain)
            return fail(AssetError::Malformed, asset.name);
        return m_terrains.add(asset, std::move(*terrain));
    }

    std::set<std::pair<AssetKind, std::string>> ResourceManager::loaded_raw() const {
        std::set<std::pair<AssetKind, std::string>> loaded;
        const auto note = [&]<Asset T>(const AssetKind kind) {
            for (const auto handle : all<T>())
                loaded.emplace(kind, id_of(handle).name);
        };
        note.template operator()<Mesh>(AssetKind::Mesh);
        note.template operator()<Rig>(AssetKind::Rig);
        note.template operator()<SoundClip>(AssetKind::File);
        note.template operator()<Terrain>(AssetKind::File);
        note.template operator()<Shader>(AssetKind::Shader);
        for (const auto handle : m_textures.all())
            loaded.emplace(kind_of(m_textures.get(handle)->use), id_of(handle).name);
        return loaded;
    }

    void ResourceManager::take_in(const AssetReference& reference, RawAsset asset) {
        const auto& id = reference.asset;
        if (auto* mesh = std::get_if<RawMesh>(&asset)) {
            (void)load<Mesh>(id, {}, [&](const AssetId& found) { return made(found, std::move(*mesh)); });
        } else if (auto* rig = std::get_if<Rig>(&asset)) {
            (void)load<Rig>(id, {}, [&](const AssetId& found) { return made(found, std::move(*rig)); });
        } else if (auto* texture = std::get_if<RawTexture>(&asset)) {
            (void)load<Texture>(id, variant_of(reference.use),
                                [&](const AssetId& found) { return made(found, std::move(*texture)); });
        } else if (const auto* shader = std::get_if<RawShader>(&asset)) {
            (void)load<Shader>(id, {}, [&](const AssetId& found) { return made(found, *shader); });
        } else if (auto& bytes = std::get<std::vector<u8>>(asset); is_sound_file(id.name)) {
            (void)load<SoundClip>(id, {}, [&](const AssetId& found) { return made_clip(found, std::move(bytes)); });
        } else {
            (void)load<Terrain>(id, {}, [&](const AssetId& found) { return made_terrain(found, bytes); });
        }
    }

    Result<Handle<Mesh>, AssetError> ResourceManager::load_mesh(const AssetId& id) {
        return load<Mesh>(id, {}, [this](const AssetId& asset) {
            return m_asset_source->load_mesh(asset.name).and_then([&](RawMesh raw) {
                return made(asset, std::move(raw));
            });
        });
    }

    Result<Handle<Rig>, AssetError> ResourceManager::load_rig(const AssetId& id) {
        return load<Rig>(id, {}, [this](const AssetId& asset) {
            return m_asset_source->load_rig(asset.name).and_then([&](Rig rig) { return made(asset, std::move(rig)); });
        });
    }

    Result<Handle<AnimationGraph>, AssetError> ResourceManager::load_animation_graph(const AssetId& id) {
        return load<AnimationGraph>(id, {}, [this](const AssetId& asset) {
            return m_asset_source->load_document(AssetKind::AnimationGraph, asset.name)
                .and_then([&](const nlohmann::json& document) -> Result<Handle<AnimationGraph>, AssetError> {
                    try {
                        std::vector<std::string> problems;
                        auto graph = graph_from_json(document, problems);
                        for (const auto& problem : problems)
                            STAR_LOG_WARN(LogCategory::Resources, "{}: {}", asset.name, problem);
                        return m_animation_graphs.add(asset, std::move(graph));
                    } catch (const nlohmann::json::exception& error) {
                        return fail(AssetError::Malformed, asset.name, error.what());
                    }
                });
        });
    }

    Result<void, AssetError> ResourceManager::save_animation_graph(const Handle<AnimationGraph> handle) const {
        const auto* graph = get(handle);
        const auto id = id_of(handle);
        if (!graph)
            return fail(AssetError::NotFound, id.name);
        if (const auto error = write_file(m_asset_root / id.name, graph_to_json(*graph).dump(4)))
            return fail(AssetError::WriteFailed, id.name, error.message());
        return {};
    }

    Result<Handle<SoundClip>, AssetError> ResourceManager::load_sound_clip(const AssetId& id) {
        return load<SoundClip>(id, {}, [this](const AssetId& asset) {
            return m_asset_source->read_file(asset.name).and_then([&](std::vector<u8> bytes) {
                return made_clip(asset, std::move(bytes));
            });
        });
    }

    Result<Handle<Sound>, AssetError> ResourceManager::load_sound(const AssetId& id) {
        return load<Sound>(id, {}, [this](const AssetId& asset) -> Result<Handle<Sound>, AssetError> {
            if (is_sound_file(asset.name))
                return load_sound_clip(asset).transform([&](const Handle<SoundClip> clip) {
                    return m_sounds.add(asset, {.clips = {clip}, .is_plain_file = true});
                });
            return m_asset_source->load_document(AssetKind::Sound, asset.name)
                .and_then([&](const nlohmann::json& document) -> Result<Handle<Sound>, AssetError> {
                    try {
                        std::vector<std::string> problems;
                        auto sound = sound_from_json(document, *this, problems);
                        for (const auto& problem : problems)
                            STAR_LOG_WARN(LogCategory::Resources, "{}: {}", asset.name, problem);
                        return m_sounds.add(asset, std::move(sound));
                    } catch (const nlohmann::json::exception& error) {
                        return fail(AssetError::Malformed, asset.name, error.what());
                    }
                });
        });
    }

    Result<void, AssetError> ResourceManager::save_sound(const Handle<Sound> handle) const {
        const auto* sound = get(handle);
        const auto id = id_of(handle);
        if (!sound || sound->is_plain_file)
            return fail(AssetError::NotFound, id.name);
        if (const auto error = write_file(m_asset_root / id.name, sound_to_json(*sound, *this).dump(4)))
            return fail(AssetError::WriteFailed, id.name, error.message());
        return {};
    }

    Result<Handle<Terrain>, AssetError> ResourceManager::load_terrain(const AssetId& id) {
        return load<Terrain>(id, {}, [this](const AssetId& asset) {
            return m_asset_source->read_file(asset.name).and_then([&](const std::vector<u8>& bytes) {
                return made_terrain(asset, bytes);
            });
        });
    }

    Result<void, AssetError> ResourceManager::save_terrain(const Handle<Terrain> handle) const {
        const auto* terrain = get(handle);
        const auto id = id_of(handle);
        if (!terrain)
            return fail(AssetError::NotFound, id.name);
        const auto bytes = encode_terrain(*terrain);
        if (const auto error =
                write_file(m_asset_root / id.name, {reinterpret_cast<const char*>(bytes.data()), bytes.size()}))
            return fail(AssetError::WriteFailed, id.name, error.message());
        return {};
    }

    Result<Handle<Texture>, AssetError> ResourceManager::load_texture(const AssetId& id, const TextureUse use) {
        return load<Texture>(id, variant_of(use), [this, use](const AssetId& asset) {
            return m_asset_source->load_texture(asset.name, use).and_then([&](RawTexture raw) {
                return made(asset, std::move(raw));
            });
        });
    }

    Result<Handle<Material>, AssetError> ResourceManager::load_material(const AssetId& id) {
        return load<Material>(id, {}, [this](const AssetId& asset) {
            return m_asset_source->load_document(AssetKind::Material, asset.name)
                .and_then([&](const nlohmann::json& document) -> Result<Handle<Material>, AssetError> {
                    try {
                        return add(asset.name, material_from_json(document, *this), asset.uuid);
                    } catch (const nlohmann::json::exception& error) {
                        return fail(AssetError::Malformed, asset.name, error.what());
                    }
                });
        });
    }

    Result<Shader, AssetError> ResourceManager::read_shader(const std::string& name) {
        return m_asset_source->load_shader(name, {m_device.caps().shader_language}).and_then([&](const RawShader& raw) {
            return program_shader(name, raw);
        });
    }

    Result<Shader, AssetError> ResourceManager::program_shader(const std::string& name, const RawShader& raw) const {
        const auto language = m_device.caps().shader_language;
        const auto variant = std::ranges::find(raw.variants, language, &RawShader::Variant::language);
        if (variant == raw.variants.end())
            return fail(AssetError::Unsupported, name, "it was not compiled for this system");

        using Stage = graphics::ShaderDescriptor::Stage;
        Shader shader{.kind = raw.kind, .parameters = raw.parameters};
        for (std::size_t pass = 0; pass < SHADER_PASS_COUNT; ++pass) {
            const auto& [vertex, fragment] = variant->programs[pass];
            if (vertex.empty() || fragment.empty())
                continue;
            shader.programs[pass] = m_device.create_shader(
                {.stages = {{Stage::Vertex, vertex}, {Stage::Fragment, fragment}}, .name = name});
            if (!shader.programs[pass].is_valid()) {
                release(shader);
                return fail(AssetError::UploadFailed, name);
            }
        }
        return shader;
    }

    Result<Shader, AssetError> ResourceManager::without_programs(const std::string& name,
                                                                 const Error<AssetError>& error) const {
        const auto source = m_asset_source->read_file(name);
        if (!source)
            return std::unexpected(error);
        STAR_LOG_ERROR(LogCategory::Resources, "A shader is not working. {}", describe(error));
        return Shader{.parameters = ShaderCompiler::parameters_of(std::string{source->begin(), source->end()}),
                      .problem = describe(error)};
    }

    Result<Handle<Shader>, AssetError> ResourceManager::load_shader(const AssetId& id) {
        return load<Shader>(id, {}, [this](const AssetId& asset) -> Result<Handle<Shader>, AssetError> {
            if (m_compiles_aside && !m_asset_source->has_shader_ready(asset.name, {m_device.caps().shader_language})) {
                const auto handle = m_shaders.add(asset, shader_on_the_way(asset.name));
                compile_aside(handle, asset.name, true);
                return handle;
            }
            return m_asset_source->load_shader(asset.name, {m_device.caps().shader_language})
                .and_then([&](const RawShader& raw) { return made(asset, raw); })
                .or_else([&](const Error<AssetError>& error) {
                    return without_programs(asset.name, error).transform([&](Shader shader) {
                        return m_shaders.add(asset, std::move(shader));
                    });
                });
        });
    }

    Result<void, AssetError> ResourceManager::reload_shader(const Handle<Shader> handle) {
        auto* shader = m_shaders.get(handle);
        const auto name = m_shaders.id_of(handle).name;
        if (!shader || is_builtin(name))
            return fail(AssetError::Unsupported, name);

        auto reloaded = read_shader(name);
        if (!reloaded) {
            shader->problem = describe(reloaded.error());
            return std::unexpected(reloaded.error());
        }
        release(std::exchange(*shader, std::move(*reloaded)));
        return {};
    }

    Shader ResourceManager::shader_on_the_way(const std::string& name) const {
        const auto bytes = m_asset_source->read_file(name);
        const std::string source = bytes ? std::string{bytes->begin(), bytes->end()} : std::string{};
        return {.kind = ShaderCompiler::kind_of(source), .parameters = ShaderCompiler::parameters_of(source)};
    }

    void ResourceManager::reload_shader_aside(const Handle<Shader> handle) {
        const auto name = m_shaders.id_of(handle).name;
        if (m_shaders.get(handle) && m_compiles_aside && !is_builtin(name))
            compile_aside(handle, name, false);
    }

    void ResourceManager::compile_aside(const Handle<Shader> handle, const std::string& name, const bool is_new) {
        std::erase_if(m_shader_work, [handle](const auto& work) { return work->shader == handle; });
        const auto work = std::make_shared<ShaderWork>();
        work->shader = handle;
        work->name = name;
        work->is_new = is_new;
        m_shader_work.push_back(work);
        start_shaders();
    }

    void ResourceManager::start_shaders() {
        constexpr u32 WORKERS_PER_SHADER = 5;
        const auto at_once = std::max(1u, m_jobs->worker_count() / WORKERS_PER_SHADER);
        for (const auto& work : m_shader_work | std::views::take(at_once)) {
            if (std::exchange(work->is_started, true))
                continue;
            m_jobs->dispatch_aside([work, source = m_asset_source, &device = m_device] {
                work->raw = source->load_shader(work->name, {device.caps().shader_language});
                if (work->raw)
                    compile_ahead(device, *work->raw);
                work->is_done.store(true, std::memory_order_release);
            });
        }
    }

    std::vector<ResourceManager::CompiledShader> ResourceManager::collect_shaders() {
        std::vector<std::shared_ptr<ShaderWork>> done;
        std::erase_if(m_shader_work, [&done](const auto& work) {
            if (work->is_done.load(std::memory_order_acquire))
                done.push_back(work);
            return !done.empty() && done.back() == work;
        });
        if (done.empty())
            return {};
        start_shaders();

        std::vector<CompiledShader> compiled;
        for (const auto& work : done) {
            auto* shader = m_shaders.get(work->shader);
            if (!shader)
                continue;
            auto made = work->raw.and_then([&](const RawShader& raw) { return program_shader(work->name, raw); });
            if (made)
                release(std::exchange(*shader, std::move(*made)));
            else
                shader->problem = describe(made.error());
            compiled.push_back({work->shader, work->name, made.transform([](const Shader&) {}), work->is_new});
        }
        return compiled;
    }

    std::vector<std::string> ResourceManager::shaders_on_the_way() const {
        std::vector<std::string> names;
        for (const auto& work : m_shader_work)
            names.push_back(work->name);
        return names;
    }

    Result<void, AssetError> ResourceManager::save_material(const Handle<Material> handle,
                                                            const std::string& name) const {
        const auto* material = get(handle);
        if (!material)
            return fail(AssetError::NotFound, name);

        const auto file = m_asset_root / name;
        if (const auto error = write_file(file, material_to_json(*material, *this).dump(4)))
            return fail(AssetError::WriteFailed, name, error.message());
        if (!read_asset_uuid(file).is_valid())
            write_asset_meta(file, {id_of(handle).uuid});
        return {};
    }

    Handle<Mesh> ResourceManager::add(const std::string& name, Mesh mesh, const UUID& uuid) {
        if (const auto existing = m_meshes.find(name); existing.is_valid()) {
            STAR_LOG_WARN(LogCategory::Resources, "Kept the mesh '{}' that was already loaded", name);
            return existing;
        }

        mesh.bounds = mesh.bounding_box();
        if (!upload(mesh, name)) {
            STAR_LOG_ERROR(LogCategory::Resources, "Mesh '{}' was refused by the graphics device", name);
            return {};
        }
        return m_meshes.add({uuid_for(name, uuid), name}, std::move(mesh));
    }

    Handle<Texture> ResourceManager::add(const std::string& name, Texture texture, const UUID& uuid) {
        if (const auto existing = find_texture(name, texture.use); existing.is_valid()) {
            STAR_LOG_WARN(LogCategory::Resources, "Kept the texture '{}' that was already loaded", name);
            return existing;
        }

        if (!upload(texture, name)) {
            STAR_LOG_ERROR(LogCategory::Resources, "Texture '{}' was refused by the graphics device", name);
            return {};
        }
        texture.pixels = {};
        const auto variant = variant_of(texture.use);
        return m_textures.add({uuid_for(name, uuid), name}, std::move(texture), variant);
    }

    Handle<Material> ResourceManager::add(const std::string& name, Material material, const UUID& uuid) {
        if (const auto existing = m_materials.find(name); existing.is_valid()) {
            STAR_LOG_WARN(LogCategory::Resources, "Kept the material '{}' that was already loaded", name);
            return existing;
        }
        return m_materials.add({uuid_for(name, uuid), name}, std::move(material));
    }

    Handle<Rig> ResourceManager::add(const std::string& name, Rig rig, const UUID& uuid) {
        if (const auto existing = m_rigs.find(name); existing.is_valid())
            return existing;
        return m_rigs.add({uuid_for(name, uuid), name}, std::move(rig));
    }

    Handle<Texture> ResourceManager::find_texture(const std::string& name, const TextureUse use) const {
        return m_textures.find(name, is_builtin(name) ? std::string_view{} : variant_of(use));
    }

    Handle<graphics::Shader> ResourceManager::program(const BuiltinShader shader) {
        auto& program = m_programs[static_cast<std::size_t>(shader)];
        if (!program.is_valid())
            program = create_embedded_program(m_device, shader);
        return program;
    }

    Handle<graphics::Buffer> ResourceManager::edges_of(const Handle<Mesh> handle) {
        auto* mesh = get(handle);
        if (!mesh)
            return {};
        if (!mesh->edge_buffer.is_valid()) {
            mesh->edge_levels.clear();
            std::vector<u32> lines;
            for (u32 number = 0; number <= mesh->coarse.levels.size(); ++number) {
                const auto edges = Mesh::edges(mesh->indices_of(mesh->level(number)));
                mesh->edge_levels.push_back(
                    {.first = static_cast<u32>(lines.size()), .count = static_cast<u32>(edges.size())});
                lines.insert(lines.end(), edges.begin(), edges.end());
            }
            mesh->edge_buffer = upload_lines(lines, id_of(handle).name);
        }
        return mesh->edge_buffer;
    }

    Handle<graphics::Buffer> ResourceManager::outline_of(const Handle<Mesh> handle) {
        auto* mesh = get(handle);
        if (!mesh)
            return {};
        if (!mesh->outline_buffer)
            mesh->outline_buffer = upload_lines(mesh->outline(), id_of(handle).name);
        return *mesh->outline_buffer;
    }

    Handle<graphics::Buffer> ResourceManager::upload_lines(const std::vector<u32>& ends,
                                                           const std::string& name) const {
        if (ends.empty())
            return {};
        return m_device.create_buffer({
            .size_in_bytes = ends.size() * sizeof(u32),
            .type = graphics::BufferDescriptor::Type::Index32,
            .initial_data = ends.data(),
            .name = name,
        });
    }

    bool ResourceManager::upload(Mesh& mesh, const std::string& name) const {
        using graphics::BufferDescriptor;

        mesh.vertex_buffer = m_device.create_buffer({
            .size_in_bytes = mesh.vertices.size() * sizeof(graphics::Vertex),
            .type = BufferDescriptor::Type::Vertex,
            .initial_data = mesh.vertices.data(),
            .name = name,
        });
        auto indices = mesh.indices;
        indices.insert(indices.end(), mesh.coarse.indices.begin(), mesh.coarse.indices.end());
        mesh.index_buffer = m_device.create_buffer({
            .size_in_bytes = indices.size() * sizeof(u32),
            .type = BufferDescriptor::Type::Index32,
            .initial_data = indices.data(),
            .name = name,
        });
        if (!mesh.skin.is_empty())
            mesh.skin_buffer = m_device.create_buffer({
                .size_in_bytes = mesh.skin.vertices.size() * sizeof(graphics::SkinVertex),
                .type = BufferDescriptor::Type::Skin,
                .initial_data = mesh.skin.vertices.data(),
                .name = name,
            });
        if (mesh.vertex_buffer.is_valid() && mesh.index_buffer.is_valid() &&
            mesh.skin_buffer.is_valid() != mesh.skin.is_empty())
            return true;
        release(mesh);
        return false;
    }

    bool ResourceManager::upload(Texture& texture, const std::string& name) const {
        if (texture.pixels.empty())
            return false;
        u32 width = texture.width;
        u32 height = texture.height;
        u32 levels = texture.mip_levels;
        std::size_t skipped = 0;
        while (can_shrink(texture) && std::max(width, height) > m_largest_texture && width % 8 == 0 &&
               height % 8 == 0) {
            skipped += level_size(width, height, texture.format);
            width /= 2;
            height /= 2;
            --levels;
        }
        texture.handle = m_device.create_texture({
            .width = width,
            .height = height,
            .mip_levels = levels,
            .format = texture.format,
            .initial_data = texture.pixels.data() + skipped,
            .size_in_bytes = texture.pixels.size() - skipped,
            .wrap = texture.use == TextureUse::Environment ? graphics::TextureWrap::Panorama
                                                           : graphics::TextureWrap::Repeat,
            .is_srgb = texture.use == TextureUse::Color,
            .name = name,
        });
        return texture.handle.is_valid();
    }

    void ResourceManager::release(const Mesh& mesh) const {
        m_device.destroy_buffer(mesh.vertex_buffer);
        m_device.destroy_buffer(mesh.index_buffer);
        for (const auto optional :
             {mesh.skin_buffer, mesh.edge_buffer, mesh.outline_buffer.value_or(Handle<graphics::Buffer>{})})
            if (optional.is_valid())
                m_device.destroy_buffer(optional);
    }

    void ResourceManager::release(const Texture& texture) const {
        m_device.destroy_texture(texture.handle);
    }

    void ResourceManager::release(const Shader& shader) const {
        for (const auto program : shader.programs)
            if (program.is_valid())
                m_device.destroy_shader(program);
    }

    template<Asset T, typename Predicate>
    void ResourceManager::remove_if(const Predicate& predicate) {
        for (const auto handle : assets<T>().all())
            if (predicate(assets<T>().id_of(handle)))
                remove(handle);
    }

    static Mesh with_levels(Mesh mesh) {
        mesh.coarse = make_coarse(mesh.vertices, mesh.indices);
        return mesh;
    }

    void ResourceManager::create_default_assets() {
        m_cube_mesh = add("__default_cube", Mesh::cube(1.0f));
        m_plane_mesh = add("__default_plane", Mesh::plane());
        m_sphere_mesh = add("__default_sphere", with_levels(Mesh::sphere(1.0f, 32, 32)));
        m_capsule_mesh = add("__default_capsule", with_levels(Mesh::capsule(0.5f, 0.5f, 32, 32)));

        m_white_texture = add("__white", Texture{.width = 1, .height = 1, .pixels = {255, 255, 255, 255}});
        m_black_texture = add("__black", Texture{.width = 1, .height = 1, .pixels = {0, 0, 0, 255}});

        m_default_shader = m_shaders.add({.name = "__simple_shader"},
                                         Shader{.programs = {
                                                    create_embedded_program(m_device, BuiltinShader::Color),
                                                    create_embedded_program(m_device, BuiltinShader::Geometry),
                                                    create_embedded_program(m_device, BuiltinShader::GeometryMasked),
                                                    create_embedded_program(m_device, BuiltinShader::Shadow),
                                                    create_embedded_program(m_device, BuiltinShader::ShadowMasked),
                                                }});
        const auto parameter = [](const char* name) { return ShaderParameter{.name = name}; };
        m_terrain_shader = m_shaders.add(
            {.name = "__terrain_shader"},
            Shader{.programs =
                       {
                           create_embedded_program(m_device, BuiltinShader::TerrainColor),
                           create_embedded_program(m_device, BuiltinShader::TerrainGeometry),
                           create_embedded_program(m_device, BuiltinShader::TerrainGeometry),
                           create_embedded_program(m_device, BuiltinShader::Shadow),
                           create_embedded_program(m_device, BuiltinShader::ShadowMasked),
                       },
                   .parameters = {parameter("u_groundLook0"), parameter("u_groundLook1"), parameter("u_groundLook2"),
                                  parameter("u_groundLook3"), parameter("u_groundRepeats"), parameter("u_groundStyle"),
                                  parameter("u_groundGrass"), parameter("u_groundShade"), parameter("u_groundTint")}});
        m_grass_shader = m_shaders.add(
            {.name = "__grass_shader"},
            Shader{.programs =
                       {
                           create_embedded_program(m_device, BuiltinShader::GrassColor),
                           create_embedded_program(m_device, BuiltinShader::GrassGeometry),
                           create_embedded_program(m_device, BuiltinShader::GrassGeometry),
                           create_embedded_program(m_device, BuiltinShader::GrassShadow),
                           create_embedded_program(m_device, BuiltinShader::GrassShadow),
                       },
                   .parameters = {parameter("u_grassPlace"), parameter("u_grassBlade"), parameter("u_grassWind"),
                                  parameter("u_grassRoot"), parameter("u_grassTip"), parameter("u_grassDry"),
                                  parameter("u_grassGround")}});
        m_water_shader = m_shaders.add(
            {.name = "__water_shader"},
            Shader{.programs = {create_embedded_program(m_device, BuiltinShader::Water)},
                   .parameters = {parameter("u_waterStyle"), parameter("u_waterMotion"), parameter("u_waterColor"),
                                  parameter("u_waterWave0"), parameter("u_waterWave1"), parameter("u_waterWave2"),
                                  parameter("u_waterWave3")}});
        m_default_material = add("__default_material", Material{.shader = m_default_shader});
    }
} // namespace star::resources
