#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/resources/asset_error.hpp"
#include "star/resources/raw_assets.hpp"

namespace star::resources {
    class ResourceManager;
    class TextureStore;
    struct Mesh;
    struct Material;
    struct Rig;

    struct ImportedModel {
        std::string name;
        std::vector<ModelNode> nodes;
        std::vector<u32> roots;
        std::vector<Handle<Mesh>> meshes;
        std::vector<Handle<Material>> materials;
        Handle<Rig> rig;
        std::vector<std::string> clips;
        bool has_morphs{false};
    };

    [[nodiscard]] std::vector<std::string> part_names(const RawModel& model);

    [[nodiscard]] Result<std::vector<std::filesystem::path>, AssetError>
    gltf_dependencies(const std::filesystem::path& path);

    [[nodiscard]] Result<RawModel, AssetError> parse_gltf(const std::filesystem::path& path,
                                                          const std::string& asset_name = {},
                                                          const TextureStore* textures = nullptr);

    [[nodiscard]] ImportedModel upload_gltf(ResourceManager& resources, const RawModel& raw);

    [[nodiscard]] Result<ImportedModel, AssetError>
    import_gltf(ResourceManager& resources, const std::filesystem::path& path, const std::string& asset_name = {});
} // namespace star::resources
