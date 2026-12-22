#include "star/resources/resource_manager.hpp"

#include "shader/builtin_shader_registry.hpp"
#include "star/core/common.hpp"
#include "star/core/file.hpp"
#include "star/graphics/buffer.hpp"
#include "star/graphics/device.hpp"
#include "star/graphics/shader.hpp"
#include "star/resources/asset_meta.hpp"
#include "star/resources/material_asset.hpp"
#include "star/resources/source/project_asset_source.hpp"

namespace star::resources {
    namespace detail {
        std::string_view variant_of(const TextureUse use) {
            switch (use) {
                case TextureUse::Data:
                    return "data";
                case TextureUse::Environment:
                    return "environment";
                case TextureUse::Color:
                    break;
            }
            return {};
        }

        constexpr std::string_view compiled_shader_extension() {
#if defined(STAR_PLATFORM_WINDOWS)
            return ".dx11.bin";
#elif defined(STAR_PLATFORM_APPLE)
            return ".metal.bin";
#else
            return ".glsl.bin";
#endif
        }

        std::filesystem::path compiled_shader(std::filesystem::path source) {
            source += compiled_shader_extension();
            return source;
        }

        Result<graphics::ShaderDescriptor, AssetError> read_shader(const std::string& name,
                                                                   const std::filesystem::path& vertex_file,
                                                                   const std::filesystem::path& fragment_file) {
            auto vertex = read_file(vertex_file);
            if (!vertex)
                return fail(AssetError::NotFound, vertex_file.string());
            auto fragment = read_file(fragment_file);
            if (!fragment)
                return fail(AssetError::NotFound, fragment_file.string());

            using Stage = graphics::ShaderDescriptor::Stage;
            return graphics::ShaderDescriptor{
                .stages = {{Stage::Vertex, std::move(*vertex)}, {Stage::Fragment, std::move(*fragment)}},
                .name = name,
            };
        }

        UUID uuid_for(const std::string& name, const UUID& uuid) {
            return uuid.is_valid() || is_builtin(name) ? uuid : UUID::generate();
        }

        template<typename T>
        Result<Handle<T>, AssetError> added(const Handle<T> handle, const std::string& name) {
            if (!handle.is_valid())
                return fail(AssetError::UploadFailed, name);
            return handle;
        }
    } // namespace detail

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

    void ResourceManager::set_asset_root(std::filesystem::path root) {
        m_asset_root = std::move(root);
        set_asset_source(std::make_unique<ProjectAssetSource>(m_asset_root));
    }

    void ResourceManager::set_asset_source(std::unique_ptr<AssetSource> source) {
        const auto from_project = [](const AssetId& id) { return !is_builtin(id.name); };
        remove_if<Material>(from_project);
        remove_if<Mesh>(from_project);
        remove_if<Texture>(from_project);
        m_asset_source = std::move(source);
    }

    Result<std::vector<u8>, AssetError> ResourceManager::read_file(const std::string& name) const {
        return m_asset_source->read_file(name);
    }

    void ResourceManager::release_asset_cache() const {
        m_asset_source->release_cache();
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

    Result<Handle<Mesh>, AssetError> ResourceManager::load_mesh(const AssetId& id) {
        return load<Mesh>(id, {}, [this](const AssetId& asset) {
            return m_asset_source->load_mesh(asset.name).and_then([&](RawMesh raw) {
                return detail::added(add(asset.name, to_mesh(std::move(raw)), asset.uuid), asset.name);
            });
        });
    }

    Result<Handle<Texture>, AssetError> ResourceManager::load_texture(const AssetId& id, const TextureUse use) {
        return load<Texture>(id, detail::variant_of(use), [this, use](const AssetId& asset) {
            return m_asset_source->load_texture(asset.name, use).and_then([&](RawTexture raw) {
                return detail::added(add(asset.name, to_texture(std::move(raw)), asset.uuid), asset.name);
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

    Result<Handle<Shader>, AssetError> ResourceManager::load_shader(const std::filesystem::path& vertex_file,
                                                                    const std::filesystem::path& fragment_file) {
        const std::string name = vertex_file.string() + "+" + fragment_file.string();
        if (const auto loaded = m_shaders.find(name); loaded.is_valid())
            return loaded;

        Shader shader{.vertex_file = detail::compiled_shader(vertex_file),
                      .fragment_file = detail::compiled_shader(fragment_file)};
        const auto descriptor = detail::read_shader(name, shader.vertex_file, shader.fragment_file);
        if (!descriptor)
            return std::unexpected(descriptor.error());

        shader.handle = m_device.create_shader(*descriptor);
        if (!shader.handle.is_valid())
            return fail(AssetError::UploadFailed, name);
        return m_shaders.add({.name = name}, std::move(shader));
    }

    Result<void, AssetError> ResourceManager::reload_shader(const Handle<Shader> handle) {
        auto* shader = m_shaders.get(handle);
        if (!shader)
            return fail(AssetError::NotFound);

        const auto name = m_shaders.id_of(handle).name;
        if (shader->vertex_file.empty())
            return fail(AssetError::Unsupported, name, "built-in shaders have no files to reload");

        const auto descriptor = detail::read_shader(name, shader->vertex_file, shader->fragment_file);
        if (!descriptor)
            return std::unexpected(descriptor.error());

        const auto reloaded = m_device.create_shader(*descriptor);
        if (!reloaded.is_valid())
            return fail(AssetError::UploadFailed, name);
        m_device.destroy_shader(std::exchange(shader->handle, reloaded));
        return {};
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
        if (!upload(mesh)) {
            STAR_LOG_ERROR(LogCategory::Resources, "Mesh '{}' was refused by the graphics device", name);
            return {};
        }
        return m_meshes.add({detail::uuid_for(name, uuid), name}, std::move(mesh));
    }

    Handle<Texture> ResourceManager::add(const std::string& name, Texture texture, const UUID& uuid) {
        if (const auto existing = find_texture(name, texture.use); existing.is_valid()) {
            STAR_LOG_WARN(LogCategory::Resources, "Kept the texture '{}' that was already loaded", name);
            return existing;
        }

        if (!upload(texture)) {
            STAR_LOG_ERROR(LogCategory::Resources, "Texture '{}' was refused by the graphics device", name);
            return {};
        }
        texture.pixels = {};
        const auto variant = detail::variant_of(texture.use);
        return m_textures.add({detail::uuid_for(name, uuid), name}, std::move(texture), variant);
    }

    Handle<Material> ResourceManager::add(const std::string& name, Material material, const UUID& uuid) {
        if (const auto existing = m_materials.find(name); existing.is_valid()) {
            STAR_LOG_WARN(LogCategory::Resources, "Kept the material '{}' that was already loaded", name);
            return existing;
        }
        return m_materials.add({detail::uuid_for(name, uuid), name}, std::move(material));
    }

    Handle<Texture> ResourceManager::find_texture(const std::string& name, const TextureUse use) const {
        return m_textures.find(name, is_builtin(name) ? std::string_view{} : detail::variant_of(use));
    }

    Handle<graphics::Shader> ResourceManager::program(const BuiltinShader shader) {
        auto& program = m_programs[static_cast<std::size_t>(shader)];
        if (!program.is_valid())
            program = detail::create_embedded_program(m_device, shader);
        return program;
    }

    bool ResourceManager::upload(Mesh& mesh) const {
        using graphics::BufferDescriptor;

        mesh.vertex_buffer = m_device.create_buffer({
            .size_in_bytes = mesh.vertices.size() * sizeof(graphics::Vertex),
            .type = BufferDescriptor::Type::Vertex,
            .initial_data = mesh.vertices.data(),
        });
        mesh.index_buffer = m_device.create_buffer({
            .size_in_bytes = mesh.indices.size() * sizeof(u32),
            .type = BufferDescriptor::Type::Index32,
            .initial_data = mesh.indices.data(),
        });
        if (mesh.vertex_buffer.is_valid() && mesh.index_buffer.is_valid())
            return true;
        release(mesh);
        return false;
    }

    bool ResourceManager::upload(Texture& texture) const {
        if (texture.pixels.empty())
            return false;
        texture.handle = m_device.create_texture({
            .width = texture.width,
            .height = texture.height,
            .mip_levels = texture.mip_levels,
            .format = texture.format,
            .initial_data = texture.pixels.data(),
            .size_in_bytes = texture.pixels.size(),
            .wrap = texture.use == TextureUse::Environment ? graphics::TextureWrap::Panorama
                                                           : graphics::TextureWrap::Repeat,
        });
        return texture.handle.is_valid();
    }

    void ResourceManager::release(const Mesh& mesh) const {
        m_device.destroy_buffer(mesh.vertex_buffer);
        m_device.destroy_buffer(mesh.index_buffer);
    }

    void ResourceManager::release(const Texture& texture) const {
        m_device.destroy_texture(texture.handle);
    }

    void ResourceManager::release(const Shader& shader) const {
        m_device.destroy_shader(shader.handle);
    }

    template<Asset T, typename Predicate>
    void ResourceManager::remove_if(const Predicate& predicate) {
        for (const auto handle : assets<T>().all())
            if (predicate(assets<T>().id_of(handle)))
                remove(handle);
    }

    void ResourceManager::create_default_assets() {
        m_cube_mesh = add("__default_cube", Mesh::cube(1.0f));
        m_plane_mesh = add("__default_plane", Mesh::plane());
        m_sphere_mesh = add("__default_sphere", Mesh::sphere(1.0f, 32, 32));

        m_white_texture = add("__white", Texture{.width = 1, .height = 1, .pixels = {255, 255, 255, 255}});
        m_black_texture = add("__black", Texture{.width = 1, .height = 1, .pixels = {0, 0, 0, 255}});

        const auto material_program = detail::create_embedded_program(m_device, BuiltinShader::Material);
        m_default_shader = m_shaders.add({.name = "__simple_shader"}, Shader{.handle = material_program});
        m_default_material = add("__default_material", Material{.shader = m_default_shader});
    }
} // namespace star::resources
