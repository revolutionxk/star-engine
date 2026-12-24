#pragma once

#include <array>
#include <atomic>
#include <filesystem>
#include <limits>
#include <memory>
#include <set>
#include <string>
#include <type_traits>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/core/uuid.hpp"
#include "star/resources/animation/animation_graph.hpp"
#include "star/resources/asset_error.hpp"
#include "star/resources/assets.hpp"
#include "star/resources/material/material.hpp"
#include "star/resources/mesh/mesh.hpp"
#include "star/resources/rig/rig.hpp"
#include "star/resources/shader/builtin_shaders.hpp"
#include "star/resources/shader/shader.hpp"
#include "star/resources/sound/sound.hpp"
#include "star/resources/source/asset_references.hpp"
#include "star/resources/source/asset_source.hpp"
#include "star/resources/terrain/terrain.hpp"
#include "star/resources/texture/texture.hpp"

namespace star {
    class JobSystem;
} // namespace star

namespace star::graphics {
    class Device;
    struct ShaderDescriptor;
} // namespace star::graphics

namespace star::resources {
    template<typename T>
    concept Asset = std::is_same_v<T, Mesh> || std::is_same_v<T, Texture> || std::is_same_v<T, Material> ||
                    std::is_same_v<T, Shader> || std::is_same_v<T, Rig> || std::is_same_v<T, AnimationGraph> ||
                    std::is_same_v<T, SoundClip> || std::is_same_v<T, Sound> || std::is_same_v<T, Terrain>;

    class TextureStore;

    class ResourceManager {
      public:
        explicit ResourceManager(graphics::Device& device);
        ~ResourceManager();

        ResourceManager(const ResourceManager&) = delete;
        ResourceManager& operator=(const ResourceManager&) = delete;

        void set_asset_root(std::filesystem::path root);
        void set_asset_source(std::unique_ptr<AssetSource> source);
        void release_asset_cache() const;
        void follow_moved_file(const std::string& from, const std::string& to);
        void set_largest_texture(u32 side);

        void work_with(JobSystem& jobs) noexcept {
            m_jobs = &jobs;
        }

        void compile_programs();

        [[nodiscard]] bool are_programs_ready() const noexcept {
            return *m_programs_on_the_way == 0;
        }

        [[nodiscard]] const graphics::Device& device() const noexcept {
            return m_device;
        }

        [[nodiscard]] JobSystem* jobs() const noexcept {
            return m_jobs;
        }

        [[nodiscard]] std::shared_ptr<AssetSource> asset_source() const noexcept {
            return m_asset_source;
        }

        [[nodiscard]] std::set<std::pair<AssetKind, std::string>> loaded_raw() const;
        void take_in(const AssetReference& reference, RawAsset asset);

        [[nodiscard]] TextureStore texture_store() const;

        [[nodiscard]] Result<Handle<Mesh>, AssetError> load_mesh(const AssetId& id);
        [[nodiscard]] Result<Handle<Rig>, AssetError> load_rig(const AssetId& id);
        [[nodiscard]] Result<Handle<AnimationGraph>, AssetError> load_animation_graph(const AssetId& id);
        [[nodiscard]] Result<Handle<SoundClip>, AssetError> load_sound_clip(const AssetId& id);
        [[nodiscard]] Result<Handle<Sound>, AssetError> load_sound(const AssetId& id);
        [[nodiscard]] Result<Handle<Terrain>, AssetError> load_terrain(const AssetId& id);
        [[nodiscard]] Result<Handle<Texture>, AssetError> load_texture(const AssetId& id, TextureUse use);
        [[nodiscard]] Result<Handle<Material>, AssetError> load_material(const AssetId& id);
        [[nodiscard]] Result<Handle<Shader>, AssetError> load_shader(const AssetId& id);

        [[nodiscard]] Result<std::vector<u8>, AssetError> read_file(const std::string& name) const;
        [[nodiscard]] std::optional<AssetId> resolve(const AssetId& id) const;
        [[nodiscard]] Result<nlohmann::json, AssetError> load_document(AssetKind kind, const std::string& name) const;

        [[nodiscard]] Result<void, AssetError> save_material(Handle<Material> handle, const std::string& name) const;
        [[nodiscard]] Result<void, AssetError> save_animation_graph(Handle<AnimationGraph> handle) const;
        [[nodiscard]] Result<void, AssetError> save_sound(Handle<Sound> handle) const;
        [[nodiscard]] Result<void, AssetError> save_terrain(Handle<Terrain> handle) const;
        [[nodiscard]] Result<void, AssetError> reload_shader(Handle<Shader> handle);

        struct CompiledShader {
            Handle<Shader> shader;
            std::string name;
            Result<void, AssetError> result;
            bool is_new{false};
        };

        void compile_shaders_aside() noexcept {
            m_compiles_aside = true;
        }

        void reload_shader_aside(Handle<Shader> handle);
        [[nodiscard]] std::vector<CompiledShader> collect_shaders();
        [[nodiscard]] std::vector<std::string> shaders_on_the_way() const;

        Handle<Mesh> add(const std::string& name, Mesh mesh, const UUID& uuid = {});
        Handle<Texture> add(const std::string& name, Texture texture, const UUID& uuid = {});
        Handle<Material> add(const std::string& name, Material material, const UUID& uuid = {});
        Handle<Rig> add(const std::string& name, Rig rig, const UUID& uuid = {});

        template<Asset T>
        [[nodiscard]] T* get(const Handle<T> handle) noexcept {
            return assets<T>().get(handle);
        }

        template<Asset T>
        [[nodiscard]] const T* get(const Handle<T> handle) const noexcept {
            return assets<T>().get(handle);
        }

        template<Asset T>
        [[nodiscard]] AssetId id_of(const Handle<T> handle) const {
            return assets<T>().id_of(handle);
        }

        template<Asset T>
        [[nodiscard]] Handle<T> find(const std::string& name) const {
            return assets<T>().find(name);
        }

        template<Asset T>
        [[nodiscard]] std::vector<Handle<T>> all() const {
            return assets<T>().all();
        }

        [[nodiscard]] Handle<Texture> find_texture(const std::string& name, TextureUse use) const;

        template<Asset T>
        [[nodiscard]] Handle<T> missing(const AssetId& id, T stand_in = {}) {
            return id.name.empty() ? Handle<T>{} : assets<T>().add(id, std::move(stand_in), "missing");
        }

        template<Asset T>
        void remove(const Handle<T> handle) {
            if (const auto asset = assets<T>().remove(handle))
                release(*asset);
        }

        [[nodiscard]] Handle<graphics::Shader> program(BuiltinShader shader);

        [[nodiscard]] Handle<graphics::Buffer> edges_of(Handle<Mesh> handle);
        [[nodiscard]] Handle<graphics::Buffer> outline_of(Handle<Mesh> handle);

        [[nodiscard]] Handle<Mesh> cube_mesh() const noexcept {
            return m_cube_mesh;
        }

        [[nodiscard]] Handle<Mesh> sphere_mesh() const noexcept {
            return m_sphere_mesh;
        }

        [[nodiscard]] Handle<Mesh> capsule_mesh() const noexcept {
            return m_capsule_mesh;
        }

        [[nodiscard]] Handle<Mesh> plane_mesh() const noexcept {
            return m_plane_mesh;
        }

        [[nodiscard]] Handle<Texture> white_texture() const noexcept {
            return m_white_texture;
        }

        [[nodiscard]] Handle<Texture> black_texture() const noexcept {
            return m_black_texture;
        }

        [[nodiscard]] Handle<Material> default_material() const noexcept {
            return m_default_material;
        }

        [[nodiscard]] Handle<Shader> default_shader() const noexcept {
            return m_default_shader;
        }

        [[nodiscard]] Handle<Shader> terrain_shader() const noexcept {
            return m_terrain_shader;
        }

        [[nodiscard]] Handle<Shader> grass_shader() const noexcept {
            return m_grass_shader;
        }

        [[nodiscard]] Handle<Shader> water_shader() const noexcept {
            return m_water_shader;
        }

      private:
        template<Asset T, typename Self>
        [[nodiscard]] auto& assets(this Self& self) noexcept {
            if constexpr (std::is_same_v<T, Mesh>)
                return self.m_meshes;
            else if constexpr (std::is_same_v<T, Texture>)
                return self.m_textures;
            else if constexpr (std::is_same_v<T, Material>)
                return self.m_materials;
            else if constexpr (std::is_same_v<T, Rig>)
                return self.m_rigs;
            else if constexpr (std::is_same_v<T, AnimationGraph>)
                return self.m_animation_graphs;
            else if constexpr (std::is_same_v<T, SoundClip>)
                return self.m_sound_clips;
            else if constexpr (std::is_same_v<T, Sound>)
                return self.m_sounds;
            else if constexpr (std::is_same_v<T, Terrain>)
                return self.m_terrains;
            else
                return self.m_shaders;
        }

        template<Asset T, typename Load>
        [[nodiscard]] Result<Handle<T>, AssetError> load(const AssetId& id, std::string_view variant,
                                                         const Load& read_and_add);

        struct ShaderWork {
            Handle<Shader> shader;
            std::string name;
            bool is_new{false};
            bool is_started{false};
            std::atomic<bool> is_done{false};
            Result<RawShader, AssetError> raw{};
        };

        [[nodiscard]] Result<Handle<Mesh>, AssetError> made(const AssetId& asset, RawMesh raw);
        [[nodiscard]] Result<Handle<Rig>, AssetError> made(const AssetId& asset, Rig rig);
        [[nodiscard]] Result<Handle<Texture>, AssetError> made(const AssetId& asset, RawTexture raw);
        [[nodiscard]] Result<Handle<Shader>, AssetError> made(const AssetId& asset, const RawShader& raw);
        [[nodiscard]] Result<Handle<SoundClip>, AssetError> made_clip(const AssetId& asset, std::vector<u8> bytes);
        [[nodiscard]] Result<Handle<Terrain>, AssetError> made_terrain(const AssetId& asset,
                                                                       const std::vector<u8>& bytes);

        [[nodiscard]] Result<Shader, AssetError> read_shader(const std::string& name);
        [[nodiscard]] Result<Shader, AssetError> program_shader(const std::string& name, const RawShader& raw) const;
        [[nodiscard]] Shader shader_on_the_way(const std::string& name) const;
        void compile_aside(Handle<Shader> handle, const std::string& name, bool is_new);
        void start_shaders();
        [[nodiscard]] Result<Shader, AssetError> without_programs(const std::string& name,
                                                                  const Error<AssetError>& error) const;

        [[nodiscard]] bool upload(Mesh& mesh, const std::string& name) const;
        [[nodiscard]] Handle<graphics::Buffer> upload_lines(const std::vector<u32>& ends,
                                                            const std::string& name) const;
        [[nodiscard]] bool upload(Texture& texture, const std::string& name) const;

        void release(const Mesh& mesh) const;
        void release(const Texture& texture) const;
        void release(const Shader& shader) const;

        void release(const Material&) const noexcept {}

        void release(const Rig&) const noexcept {}

        void release(const AnimationGraph&) const noexcept {}

        void release(const SoundClip&) const noexcept {}

        void release(const Sound&) const noexcept {}

        void release(const Terrain&) const noexcept {}

        template<Asset T, typename Predicate>
        void remove_if(const Predicate& predicate);

        void create_default_assets();

        graphics::Device& m_device;

        Assets<Mesh> m_meshes;
        Assets<Texture> m_textures;
        Assets<Material> m_materials;
        Assets<Shader> m_shaders;
        Assets<Rig> m_rigs;
        Assets<AnimationGraph> m_animation_graphs;
        Assets<SoundClip> m_sound_clips;
        Assets<Sound> m_sounds;
        Assets<Terrain> m_terrains;
        std::array<Handle<graphics::Shader>, static_cast<std::size_t>(BuiltinShader::Count)> m_programs{};

        Handle<Mesh> m_cube_mesh;
        Handle<Mesh> m_sphere_mesh;
        Handle<Mesh> m_capsule_mesh;
        Handle<Mesh> m_plane_mesh;
        Handle<Texture> m_white_texture;
        Handle<Texture> m_black_texture;
        Handle<Material> m_default_material;
        Handle<Shader> m_default_shader;
        Handle<Shader> m_terrain_shader;
        Handle<Shader> m_grass_shader;
        Handle<Shader> m_water_shader;

        u32 m_largest_texture{std::numeric_limits<u32>::max()};
        std::filesystem::path m_asset_root;
        std::shared_ptr<AssetSource> m_asset_source;
        JobSystem* m_jobs{nullptr};
        std::shared_ptr<std::atomic<u32>> m_programs_on_the_way{std::make_shared<std::atomic<u32>>(0)};
        bool m_compiles_aside{false};
        std::vector<std::shared_ptr<ShaderWork>> m_shader_work;
    };
} // namespace star::resources
