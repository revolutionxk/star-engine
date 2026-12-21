#include "star/resources/resource_manager.hpp"

#include <exception>
#include <fstream>

#include <stb_image.h>

#include "shader/builtin_shader_registry.hpp"
#include "star/core/common.hpp"
#include "star/graphics/buffer.hpp"
#include "star/graphics/mesh.hpp"
#include "star/graphics/texture.hpp"
#include "star/resources/asset_meta.hpp"
#include "star/resources/material_asset.hpp"
#include "star/resources/resource_resolver.hpp"
#include "star/resources/shader/shader.hpp"
#include "star/resources/texture/mipmaps.hpp"
#include "star/utils/file_utils.hpp"

namespace star::resources {
    namespace detail {
        template<typename T>
        std::string name_of(const ResourceStorage<T>& storage, const graphics::ResourceHandle<T>& handle) {
            if (!handle.is_valid())
                return {};
            const auto it = storage.resources.find(handle.id);
            return it != storage.resources.end() ? it->second.name : std::string{};
        }

        template<typename T>
        graphics::ResourceHandle<T> handle_of(const ResourceStorage<T>& storage, const std::string& name) {
            const auto it = storage.path_to_id.find(name);
            if (it == storage.path_to_id.end())
                return {};
            const auto entry = storage.resources.find(it->second);
            const u32 generation = entry != storage.resources.end() ? entry->second.generation : 1;
            return graphics::ResourceHandle<T>{it->second, generation};
        }

        std::string texture_key(const std::string& name, const TextureUse use) {
            return use == TextureUse::Color || name.starts_with("__") ? name : name + "?data";
        }
    } // namespace detail

    ResourceManager::ResourceManager(graphics::Device& device) : m_device(device) {
        STAR_LOG_INFO(LogCategory::Resources, "Initializing ResourceManager");

        ResourceResolver::bind(this);
        init_default_resources();
    }

    ResourceManager::~ResourceManager() {
        ResourceResolver::unbind(this);
        if (!m_meshes.resources.empty() || !m_textures.resources.empty() || !m_shaders.resources.empty() ||
            !m_materials.resources.empty()) {
            destroy_all_resources();
        }
    }

    std::string ResourceManager::mesh_name(const graphics::ResourceHandle<Mesh>& handle) const {
        return detail::name_of(m_meshes, handle);
    }

    graphics::ResourceHandle<Mesh> ResourceManager::mesh_by_name(const std::string& name) const {
        return detail::handle_of(m_meshes, name);
    }

    std::string ResourceManager::texture_name(const graphics::ResourceHandle<Texture>& handle) const {
        return detail::name_of(m_textures, handle);
    }

    graphics::ResourceHandle<Texture> ResourceManager::texture_by_name(const std::string& name,
                                                                       const TextureUse use) const {
        return detail::handle_of(m_textures, detail::texture_key(name, use));
    }

    std::string ResourceManager::material_name(const graphics::ResourceHandle<Material>& handle) const {
        return detail::name_of(m_materials, handle);
    }

    graphics::ResourceHandle<Material> ResourceManager::material_by_name(const std::string& name) const {
        return detail::handle_of(m_materials, name);
    }

    std::string ResourceManager::shader_name(const graphics::ResourceHandle<graphics::Shader>& handle) const {
        if (!handle.is_valid())
            return {};
        const auto it = m_shaders.resources.find(handle.id);
        return it != m_shaders.resources.end() ? it->second.name : std::string{};
    }

    UUID ResourceManager::mesh_uuid(const graphics::ResourceHandle<Mesh>& handle) const {
        return handle.is_valid() ? m_meshes.uuid_of(handle.id) : UUID{};
    }

    UUID ResourceManager::texture_uuid(const graphics::ResourceHandle<Texture>& handle) const {
        return handle.is_valid() ? m_textures.uuid_of(handle.id) : UUID{};
    }

    UUID ResourceManager::material_uuid(const graphics::ResourceHandle<Material>& handle) const {
        return handle.is_valid() ? m_materials.uuid_of(handle.id) : UUID{};
    }

    graphics::ResourceHandle<Mesh> ResourceManager::mesh_by_uuid(const UUID& uuid) const {
        return m_meshes.by_uuid(uuid);
    }

    graphics::ResourceHandle<Texture> ResourceManager::texture_by_uuid(const UUID& uuid) const {
        return m_textures.by_uuid(uuid);
    }

    graphics::ResourceHandle<Material> ResourceManager::material_by_uuid(const UUID& uuid) const {
        return m_materials.by_uuid(uuid);
    }

    graphics::ResourceHandle<graphics::Shader> ResourceManager::shader_by_name(const std::string& name) const {
        const auto it = m_shaders.path_to_id.find(name);
        if (it == m_shaders.path_to_id.end())
            return {};
        const auto entry = m_shaders.resources.find(it->second);
        const u32 generation = entry != m_shaders.resources.end() ? entry->second.generation : 1;
        return graphics::ResourceHandle<graphics::Shader>{it->second, generation};
    }

    void ResourceManager::set_asset_root(std::filesystem::path root) {
        m_asset_root = std::move(root);
    }

    graphics::ResourceHandle<Material> ResourceManager::load_material(const std::string& relative_path) {
        if (const auto it = m_materials.path_to_id.find(relative_path); it != m_materials.path_to_id.end()) {
            const auto& entry = m_materials.resources[it->second];
            return graphics::ResourceHandle<Material>{it->second, entry.generation};
        }

        const std::filesystem::path full =
            m_asset_root.empty() ? std::filesystem::path{relative_path} : m_asset_root / relative_path;

        std::ifstream in(full);
        if (!in) {
            STAR_LOG_WARN(LogCategory::Resources, "Material asset not found: {}", full.string());
            return {};
        }

        nlohmann::json document;
        try {
            in >> document;
        } catch (const std::exception& e) {
            STAR_LOG_ERROR(LogCategory::Resources, "Malformed material '{}': {}", full.string(), e.what());
            return {};
        }

        auto material = std::make_unique<Material>();
        material_from_json(document, *material, *this);
        return create_material(relative_path, std::move(material), ensure_asset_uuid(full));
    }

    graphics::ResourceHandle<Material> ResourceManager::get_or_load_material(const std::string& name) {
        if (name.empty())
            return {};
        if (const auto handle = material_by_name(name); handle.is_valid())
            return handle;
        return load_material(name);
    }

    bool ResourceManager::save_material(const graphics::ResourceHandle<Material>& handle, const std::string& relative_path) {
        const auto* material = get_material(handle);
        if (!material)
            return false;

        const std::filesystem::path full =
            m_asset_root.empty() ? std::filesystem::path{relative_path} : m_asset_root / relative_path;

        std::error_code ec;
        if (!full.parent_path().empty())
            std::filesystem::create_directories(full.parent_path(), ec);

        std::ofstream out(full);
        if (!out) {
            STAR_LOG_ERROR(LogCategory::Resources, "Failed to write material asset: {}", full.string());
            return false;
        }
        out << material_to_json(*material, *this).dump(4);
        return true;
    }

    graphics::ResourceHandle<Mesh> ResourceManager::create_mesh(const std::string& name, std::unique_ptr<Mesh> mesh,
                                                          UUID uuid) {
        if (!mesh) {
            STAR_LOG_ERROR(LogCategory::Resources, "Cannot create mesh with null pointer");
            return {};
        }

        if (const auto it = m_meshes.path_to_id.find(name); it != m_meshes.path_to_id.end()) {
            STAR_LOG_WARN(LogCategory::Resources, "Mesh '{}' already exists", name);
            const auto& entry = m_meshes.resources[it->second];
            return graphics::ResourceHandle<Mesh>{it->second, entry.generation};
        }

        upload_mesh_to_gpu(*mesh);

        const u32 id = m_meshes.allocate_id();
        const u32 generation = m_meshes.generation_of(id);
        mesh->m_path = name;
        mesh->m_state = ResourceState::Loaded;
        mesh->m_generation = generation;

        if (!uuid.is_valid()) {
            uuid = UUID::generate();
        }

        m_meshes.resources[id] = {std::move(mesh), name, uuid, generation, 1};
        m_meshes.path_to_id[name] = id;
        m_meshes.uuid_to_id[uuid] = id;

        STAR_LOG_INFO(LogCategory::Resources, "Created mesh '{}' (id: {})", name, id);
        return graphics::ResourceHandle<Mesh>{id, generation};
    }

    Mesh* ResourceManager::get_mesh(const graphics::ResourceHandle<Mesh>& handle) {
        if (!handle.is_valid()) {
            return nullptr;
        }

        const auto it = m_meshes.resources.find(handle.id);
        if (it == m_meshes.resources.end() || it->second.generation != handle.generation) {
            return nullptr;
        }

        return it->second.resource.get();
    }

    void ResourceManager::destroy_mesh(const graphics::ResourceHandle<Mesh>& handle) {
        if (!handle.is_valid()) {
            return;
        }

        const auto it = m_meshes.resources.find(handle.id);
        if (it == m_meshes.resources.end() || it->second.generation != handle.generation) {
            return;
        }

        const auto* mesh = it->second.resource.get();
        if (mesh->vertex_buffer.is_valid()) {
            m_device.destroy_buffer(mesh->vertex_buffer);
        }
        if (mesh->index_buffer.is_valid()) {
            m_device.destroy_buffer(mesh->index_buffer);
        }

        m_meshes.path_to_id.erase(mesh->path());
        m_meshes.resources.erase(it);
        m_meshes.release_id(handle.id);

        STAR_LOG_DEBUG(LogCategory::Resources, "Destroyed mesh (id: {})", handle.id);
    }

    graphics::ResourceHandle<Texture> ResourceManager::load_texture(const std::string& path, const TextureUse use) {
        if (const auto existing = texture_by_name(path, use); existing.is_valid())
            return existing;

        const std::filesystem::path full = m_asset_root.empty() ? std::filesystem::path{path} : m_asset_root / path;

        int width = 0;
        int height = 0;
        int channels = 0;
        stbi_uc* pixels = stbi_load(full.string().c_str(), &width, &height, &channels, STBI_rgb_alpha);
        if (!pixels) {
            STAR_LOG_ERROR(LogCategory::Resources, "Failed to load texture '{}': {}", full.string(),
                           stbi_failure_reason());
            return {};
        }

        auto texture = std::make_unique<Texture>();
        texture->desc.width = static_cast<u32>(width);
        texture->desc.height = static_cast<u32>(height);
        texture->desc.format = TextureFormat::RGBA8;
        texture->desc.use = use;
        texture->desc.mipmapped = true;
        texture->data = build_mip_chain({pixels, static_cast<size_t>(width) * height * 4}, texture->desc.width,
                                        texture->desc.height, use == TextureUse::Color);
        stbi_image_free(pixels);

        return create_texture(path, std::move(texture), ensure_asset_uuid(full));
    }

    graphics::ResourceHandle<Texture> ResourceManager::load_environment(const std::string& path) {
        const std::string key = "__env:" + path;
        if (const auto existing = texture_by_name(key, TextureUse::Color); existing.is_valid())
            return existing;

        const std::filesystem::path full = m_asset_root.empty() ? std::filesystem::path{path} : m_asset_root / path;

        int width = 0, height = 0, channels = 0;
        float* hdr = stbi_loadf(full.string().c_str(), &width, &height, &channels, 4);
        if (!hdr) {
            STAR_LOG_ERROR(LogCategory::Resources, "Failed to load HDR environment '{}': {}", full.string(),
                           stbi_failure_reason());
            return {};
        }

        std::vector base(hdr, hdr + static_cast<size_t>(width) * height * 4);
        stbi_image_free(hdr);

        const auto box_down = [](const std::vector<float>& src, const int w, const int h, const int nw, const int nh) {
            std::vector<float> dst(static_cast<size_t>(nw) * nh * 4);
            for (int y = 0; y < nh; ++y)
                for (int x = 0; x < nw; ++x) {
                    const int x0 = std::min(x * 2, w - 1), x1 = std::min(x * 2 + 1, w - 1);
                    const int y0 = std::min(y * 2, h - 1), y1 = std::min(y * 2 + 1, h - 1);
                    for (int c = 0; c < 4; ++c) {
                        const float s = src[(static_cast<size_t>(y0) * w + x0) * 4 + c] +
                                        src[(static_cast<size_t>(y0) * w + x1) * 4 + c] +
                                        src[(static_cast<size_t>(y1) * w + x0) * 4 + c] +
                                        src[(static_cast<size_t>(y1) * w + x1) * 4 + c];
                        dst[(static_cast<size_t>(y) * nw + x) * 4 + c] = s * 0.25f;
                    }
                }
            return dst;
        };

        while (width > 2048) {
            const int nw = width / 2, nh = std::max(1, height / 2);
            base = box_down(base, width, height, nw, nh);
            width = nw;
            height = nh;
        }

        std::vector<std::vector<float>> levels;
        levels.push_back(std::move(base));
        int lw = width, lh = height;
        while (lw > 1 || lh > 1) {
            const int nw = std::max(1, lw / 2), nh = std::max(1, lh / 2);
            levels.push_back(box_down(levels.back(), lw, lh, nw, nh));
            lw = nw;
            lh = nh;
        }

        std::vector<u8> packed;
        for (const auto& level : levels) {
            const auto* bytes = reinterpret_cast<const u8*>(level.data());
            packed.insert(packed.end(), bytes, bytes + level.size() * sizeof(float));
        }

        graphics::TextureDescriptor gdesc{};
        gdesc.width = static_cast<u32>(width);
        gdesc.height = static_cast<u32>(height);
        gdesc.mip_levels = static_cast<u32>(levels.size());
        gdesc.format = graphics::TextureFormat::RGBA32F;
        gdesc.initial_data = packed.data();
        gdesc.size_in_bytes = packed.size();
        gdesc.usage = graphics::TextureUsage::Sampled;

        const auto gpu = m_device.create_texture(gdesc);
        if (!gpu.is_valid()) {
            STAR_LOG_ERROR(LogCategory::Resources, "Failed to upload HDR environment '{}' to GPU", full.string());
            return {};
        }

        auto tex = std::make_unique<Texture>();
        tex->desc.width = static_cast<u32>(width);
        tex->desc.height = static_cast<u32>(height);
        tex->desc.format = TextureFormat::RGBA32F;
        tex->desc.mipmapped = true;
        tex->handle = gpu;

        STAR_LOG_INFO(LogCategory::Resources, "Loaded HDR environment '{}' ({}x{}, {} mips)", full.string(), width,
                      height, levels.size());
        return create_texture(key, std::move(tex));
    }

    graphics::ResourceHandle<Texture> ResourceManager::get_or_load_texture(const std::string& name,
                                                                           const TextureUse use) {
        if (name.empty())
            return {};
        if (const auto handle = texture_by_name(name, use); handle.is_valid())
            return handle;
        return load_texture(name, use);
    }

    graphics::ResourceHandle<Texture> ResourceManager::create_texture(const std::string& name, std::unique_ptr<Texture> texture,
                                                          UUID uuid) {
        if (!texture) {
            STAR_LOG_ERROR(LogCategory::Resources, "Cannot create texture with null pointer");
            return {};
        }

        const std::string key = detail::texture_key(name, texture->desc.use);
        if (const auto existing = detail::handle_of(m_textures, key); existing.is_valid()) {
            STAR_LOG_WARN(LogCategory::Resources, "Texture '{}' already exists", name);
            return existing;
        }

        if (!texture->handle.is_valid())
            upload_texture_to_gpu(*texture);

        const u32 id = m_textures.allocate_id();
        const u32 generation = m_textures.generation_of(id);
        texture->m_path = name;
        texture->m_state = ResourceState::Loaded;
        texture->m_generation = generation;

        if (!uuid.is_valid()) {
            uuid = UUID::generate();
        }

        m_textures.resources[id] = {std::move(texture), name, uuid, generation, 1};
        m_textures.path_to_id[key] = id;
        m_textures.uuid_to_id[uuid] = id;

        STAR_LOG_INFO(LogCategory::Resources, "Created texture '{}' (id: {})", name, id);
        return graphics::ResourceHandle<Texture>{id, generation};
    }

    Texture* ResourceManager::get_texture(const graphics::ResourceHandle<Texture>& handle) {
        if (!handle.is_valid()) {
            return nullptr;
        }

        const auto it = m_textures.resources.find(handle.id);
        if (it == m_textures.resources.end() || it->second.generation != handle.generation) {
            return nullptr;
        }

        return it->second.resource.get();
    }

    void ResourceManager::destroy_texture(const graphics::ResourceHandle<Texture>& handle) {
        if (!handle.is_valid()) {
            return;
        }

        const auto it = m_textures.resources.find(handle.id);
        if (it == m_textures.resources.end() || it->second.generation != handle.generation) {
            return;
        }

        const auto* texture = it->second.resource.get();
        if (texture->handle.is_valid()) {
            m_device.destroy_texture(texture->handle);
        }

        m_textures.path_to_id.erase(detail::texture_key(it->second.name, texture->desc.use));
        m_textures.resources.erase(it);
        m_textures.release_id(handle.id);

        STAR_LOG_DEBUG(LogCategory::Resources, "Destroyed texture (id: {})", handle.id);
    }

    graphics::ResourceHandle<graphics::Shader> ResourceManager::load_shader(const std::string& vertex_path,
                                                                  const std::string& fragment_path) {
        const std::string shader_name = vertex_path + "+" + fragment_path;

        if (const auto it = m_shaders.path_to_id.find(shader_name); it != m_shaders.path_to_id.end()) {
            const auto& entry = m_shaders.resources[it->second];
            return graphics::ResourceHandle<graphics::Shader>{it->second, entry.generation};
        }

        std::string shader_dir = "glsl";
#if defined(_WIN32)
        shader_dir = "dx11";
#elif defined(__APPLE__)
        shader_dir = "metal";
#endif
        const std::string vs_compiled = vertex_path + "." + shader_dir + ".bin";
        const std::string fs_compiled = fragment_path + "." + shader_dir + ".bin";

        auto vs_bytecode = utils::read_binary_file(vs_compiled);
        if (vs_bytecode.empty()) {
            STAR_LOG_ERROR(LogCategory::Resources, "Failed to load vertex shader: {}", vs_compiled);
            return {};
        }

        auto fs_bytecode = utils::read_binary_file(fs_compiled);
        if (fs_bytecode.empty()) {
            STAR_LOG_ERROR(LogCategory::Resources, "Failed to load fragment shader: {}", fs_compiled);
            return {};
        }

        graphics::ShaderDescriptor desc;
        desc.name = shader_name;
        desc.stages = {{graphics::ShaderDescriptor::Stage::Vertex, std::move(vs_bytecode), "main"},
                       {graphics::ShaderDescriptor::Stage::Fragment, std::move(fs_bytecode), "main"}};

        const auto gpu_handle = m_device.create_shader(desc);
        if (!gpu_handle.is_valid()) {
            STAR_LOG_ERROR(LogCategory::Resources, "Failed to create GPU shader: {}", shader_name);
            return {};
        }

        auto shader = std::make_unique<Shader>();
        shader->handle = gpu_handle;
        shader->m_path = shader_name;
        shader->disk_vertex_path = vs_compiled;
        shader->disk_fragment_path = fs_compiled;
        shader->m_state = ResourceState::Loaded;

        const u32 id = m_shaders.allocate_id();
        const u32 generation = m_shaders.generation_of(id);
        shader->m_generation = generation;
        m_shaders.resources[id] = {std::move(shader), shader_name, UUID::generate(), generation, 1};
        m_shaders.path_to_id[shader_name] = id;

        STAR_LOG_INFO(LogCategory::Resources, "Loaded shader '{}' (id: {})", shader_name, id);
        return graphics::ResourceHandle<graphics::Shader>{id, generation};
    }

    graphics::ResourceHandle<graphics::Shader> ResourceManager::register_builtin_shader(const std::string& name,
                                                                              const BuiltinShader builtin) {
        if (const auto it = m_shaders.path_to_id.find(name); it != m_shaders.path_to_id.end()) {
            const auto& entry = m_shaders.resources[it->second];
            return graphics::ResourceHandle<graphics::Shader>{it->second, entry.generation};
        }

        const auto gpu_handle = detail::create_embedded_program(m_device, builtin, name);
        if (!gpu_handle.is_valid()) {
            STAR_LOG_ERROR(LogCategory::Resources, "Failed to create embedded shader '{}'", name);
            return {};
        }

        auto shader = std::make_unique<Shader>();
        shader->handle = gpu_handle;
        shader->m_path = name;
        shader->m_state = ResourceState::Loaded;

        const u32 id = m_shaders.allocate_id();
        const u32 generation = m_shaders.generation_of(id);
        shader->m_generation = generation;
        m_shaders.resources[id] = {std::move(shader), name, UUID::generate(), generation, 1};
        m_shaders.path_to_id[name] = id;

        STAR_LOG_INFO(LogCategory::Resources, "Registered builtin shader '{}' (id: {})", name, id);
        return graphics::ResourceHandle<graphics::Shader>{id, generation};
    }

    Shader* ResourceManager::get_shader(const graphics::ResourceHandle<graphics::Shader>& handle) {
        if (!handle.is_valid()) {
            return nullptr;
        }

        const auto it = m_shaders.resources.find(handle.id);
        if (it == m_shaders.resources.end() || it->second.generation != handle.generation) {
            return nullptr;
        }

        return it->second.resource.get();
    }

    bool ResourceManager::reload_shader_from_disk(const graphics::ResourceHandle<graphics::Shader>& handle) {
        Shader* shader = get_shader(handle);
        if (!shader) {
            STAR_LOG_WARN(LogCategory::Resources, "reload_shader_from_disk: invalid handle");
            return false;
        }

        if (shader->disk_vertex_path.empty() || shader->disk_fragment_path.empty()) {
            STAR_LOG_WARN(LogCategory::Resources,
                          "reload_shader_from_disk: shader '{}' has no disk paths (embedded shaders cannot reload)",
                          shader->m_path);
            return false;
        }

        auto vs_bytecode = utils::read_binary_file(shader->disk_vertex_path);
        auto fs_bytecode = utils::read_binary_file(shader->disk_fragment_path);
        if (vs_bytecode.empty() || fs_bytecode.empty()) {
            STAR_LOG_ERROR(LogCategory::Resources, "reload_shader_from_disk: failed to read bytecode for '{}'",
                           shader->m_path);
            return false;
        }

        graphics::ShaderDescriptor desc;
        desc.name = shader->m_path;
        desc.stages = {{graphics::ShaderDescriptor::Stage::Vertex, std::move(vs_bytecode), "main"},
                       {graphics::ShaderDescriptor::Stage::Fragment, std::move(fs_bytecode), "main"}};

        const auto new_gpu = m_device.reload_shader(shader->handle, desc);
        if (!new_gpu.is_valid()) {
            STAR_LOG_ERROR(LogCategory::Resources, "reload_shader_from_disk: GPU reload failed for '{}'",
                           shader->m_path);
            return false;
        }

        shader->handle = new_gpu;
        STAR_LOG_INFO(LogCategory::Resources, "Hot-reloaded shader '{}'", shader->m_path);
        return true;
    }

    graphics::ResourceHandle<Material> ResourceManager::create_material(const std::string& name,
                                                              std::unique_ptr<Material> material, UUID uuid) {
        if (!material) {
            STAR_LOG_ERROR(LogCategory::Resources, "Cannot create material with null pointer");
            return {};
        }

        if (const auto it = m_materials.path_to_id.find(name); it != m_materials.path_to_id.end()) {
            STAR_LOG_WARN(LogCategory::Resources, "Material '{}' already exists", name);
            const auto& entry = m_materials.resources[it->second];
            return graphics::ResourceHandle<Material>{it->second, entry.generation};
        }

        const u32 id = m_materials.allocate_id();
        const u32 generation = m_materials.generation_of(id);
        material->m_path = name;
        material->m_state = ResourceState::Loaded;
        material->m_generation = generation;

        if (!uuid.is_valid()) {
            uuid = UUID::generate();
        }

        m_materials.resources[id] = {std::move(material), name, uuid, generation, 1};
        m_materials.path_to_id[name] = id;
        m_materials.uuid_to_id[uuid] = id;

        STAR_LOG_INFO(LogCategory::Resources, "Created material '{}' (id: {})", name, id);
        return graphics::ResourceHandle<Material>{id, generation};
    }

    Material* ResourceManager::get_material(const graphics::ResourceHandle<Material>& handle) {
        if (!handle.is_valid()) {
            return nullptr;
        }

        const auto it = m_materials.resources.find(handle.id);
        if (it == m_materials.resources.end() || it->second.generation != handle.generation) {
            return nullptr;
        }

        return it->second.resource.get();
    }

    void ResourceManager::destroy_material(const graphics::ResourceHandle<Material>& handle) {
        if (!handle.is_valid()) {
            return;
        }

        const auto it = m_materials.resources.find(handle.id);
        if (it == m_materials.resources.end() || it->second.generation != handle.generation) {
            return;
        }

        m_materials.path_to_id.erase(it->second.resource->path());
        m_materials.resources.erase(it);
        m_materials.release_id(handle.id);

        STAR_LOG_DEBUG(LogCategory::Resources, "Destroyed material (id: {})", handle.id);
    }

    void ResourceManager::destroy_all_resources() {
        STAR_LOG_INFO(LogCategory::Resources, "Destroying all resources");

        for (const auto& entry : m_meshes.resources | std::views::values) {
            if (entry.resource->vertex_buffer.is_valid()) {
                m_device.destroy_buffer(entry.resource->vertex_buffer);
            }
            if (entry.resource->index_buffer.is_valid()) {
                m_device.destroy_buffer(entry.resource->index_buffer);
            }
        }
        m_meshes.resources.clear();
        m_meshes.path_to_id.clear();
        m_meshes.free_slots.clear();
        m_meshes.uuid_to_id.clear();

        for (const auto& entry : m_textures.resources | std::views::values) {
            if (entry.resource->handle.is_valid()) {
                m_device.destroy_texture(entry.resource->handle);
            }
        }
        m_textures.resources.clear();
        m_textures.path_to_id.clear();
        m_textures.free_slots.clear();
        m_textures.uuid_to_id.clear();

        for (const auto& entry : m_shaders.resources | std::views::values) {
            if (entry.resource->handle.is_valid()) {
                m_device.destroy_shader(entry.resource->handle);
            }
        }
        m_shaders.resources.clear();
        m_shaders.path_to_id.clear();
        m_shaders.free_slots.clear();
        m_shaders.uuid_to_id.clear();

        m_materials.resources.clear();
        m_materials.path_to_id.clear();
        m_materials.free_slots.clear();
        m_materials.uuid_to_id.clear();
    }

    void ResourceManager::garbage_collect() {
        // TODO: Implement reference counting and automatic cleanup
    }

    void ResourceManager::upload_mesh_to_gpu(Mesh& mesh) const {
        graphics::BufferDescriptor vertex_buffer_desc;
        vertex_buffer_desc.size_in_bytes = mesh.vertices.size() * sizeof(graphics::Vertex);
        vertex_buffer_desc.bind_flags = static_cast<u32>(graphics::BufferDescriptor::BindFlags::VertexBuffer);
        vertex_buffer_desc.usage = graphics::BufferDescriptor::Usage::Static;
        vertex_buffer_desc.type = graphics::BufferDescriptor::Type::Vertex;
        vertex_buffer_desc.initial_data = mesh.vertices.data();
        vertex_buffer_desc.stride = sizeof(graphics::Vertex);

        mesh.vertex_buffer = m_device.create_buffer(vertex_buffer_desc);

        if (!mesh.vertex_buffer.is_valid()) {
            STAR_LOG_ERROR(LogCategory::Resources, "Failed to create vertex buffer for mesh");
            return;
        }

        graphics::BufferDescriptor index_buffer_desc;
        index_buffer_desc.size_in_bytes = mesh.indices.size() * sizeof(u32);
        index_buffer_desc.bind_flags = static_cast<u32>(graphics::BufferDescriptor::BindFlags::IndexBuffer);
        index_buffer_desc.usage = graphics::BufferDescriptor::Usage::Static;
        index_buffer_desc.type = graphics::BufferDescriptor::Type::Index32;
        index_buffer_desc.initial_data = mesh.indices.data();

        mesh.index_buffer = m_device.create_buffer(index_buffer_desc);

        if (!mesh.index_buffer.is_valid()) {
            STAR_LOG_ERROR(LogCategory::Resources, "Failed to create index buffer for mesh");
            m_device.destroy_buffer(mesh.vertex_buffer);
            mesh.vertex_buffer = graphics::ResourceHandle<graphics::Buffer>{0, 0};
            return;
        }

        STAR_LOG_DEBUG(LogCategory::Resources, "Uploaded mesh to GPU (vertices: {}, indices: {})", mesh.vertices.size(),
                       mesh.indices.size());

        mesh.bounds = mesh.bounding_box();
    }

    void ResourceManager::upload_texture_to_gpu(Texture& texture) {
        if (texture.data.empty() || texture.desc.width == 0 || texture.desc.height == 0) {
            STAR_LOG_WARN(LogCategory::Resources, "Skipping GPU upload of empty texture");
            return;
        }

        graphics::TextureDescriptor desc{};
        desc.width = texture.desc.width;
        desc.height = texture.desc.height;
        desc.mip_levels = texture.mipmap_count();
        desc.format = graphics::TextureFormat::RGBA8;
        desc.initial_data = texture.data.data();
        desc.size_in_bytes = texture.data.size();
        desc.usage = graphics::TextureUsage::Sampled;

        texture.handle = m_device.create_texture(desc);
        if (!texture.handle.is_valid())
            STAR_LOG_ERROR(LogCategory::Resources, "Failed to upload texture to GPU ({}x{})", texture.desc.width,
                           texture.desc.height);
    }

    void ResourceManager::init_default_resources() {
        STAR_LOG_INFO(LogCategory::Resources, "Creating default resources");

        auto cube = std::make_unique<Mesh>();
        *cube = Mesh::create_cube(1.0f);
        m_cube_mesh = create_mesh("__default_cube", std::move(cube));

        auto plane = std::make_unique<Mesh>();
        *plane = Mesh::create_plane();
        m_plane_mesh = create_mesh("__default_plane", std::move(plane));

        auto sphere = std::make_unique<Mesh>();
        *sphere = Mesh::create_sphere(1.0f, 32, 32);
        m_sphere_mesh = create_mesh("__default_sphere", std::move(sphere));

        const auto solid_texture = [this](const std::string& name, const u8 r, const u8 g, const u8 b, const u8 a) {
            auto tex = std::make_unique<Texture>();
            tex->desc.width = 1;
            tex->desc.height = 1;
            tex->desc.format = TextureFormat::RGBA8;
            tex->data = {r, g, b, a};
            return create_texture(name, std::move(tex));
        };
        m_white_texture = solid_texture("__white", 255, 255, 255, 255);
        m_black_texture = solid_texture("__black", 0, 0, 0, 255);

        m_default_shader = register_builtin_shader("__simple_shader", BuiltinShader::Material);

        if (!m_default_shader.is_valid()) {
            STAR_LOG_ERROR(LogCategory::Resources, "Failed to create default embedded shader!");
        } else {
            auto default_mat = std::make_unique<Material>();
            default_mat->shader = m_default_shader;
            default_mat->albedo_color = Vector4{1.0f, 1.0f, 1.0f, 1.0f};
            m_default_material = create_material("__default_material", std::move(default_mat));

            STAR_LOG_INFO(LogCategory::Resources, "Default material created with embedded shader");
        }

        STAR_LOG_INFO(LogCategory::Resources, "Default resources created");
    }
} // namespace star::resources
