#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "star/core/types.hpp"
#include "star/graphics/resource_handle.hpp"
#include "star/math/math.hpp"
#include "star/resources/raw_assets.hpp"

namespace star::resources {
    class ResourceManager;
    struct Mesh;
    struct Material;

    struct ImportedPrimitive {
        graphics::ResourceHandle<Mesh> mesh;
        graphics::ResourceHandle<Material> material;
    };

    struct ImportedNode {
        std::string name;
        Vector3 position{0.0f, 0.0f, 0.0f};
        Quaternion rotation{0.0f, 0.0f, 0.0f, 1.0f};
        Vector3 scale{1.0f, 1.0f, 1.0f};
        std::vector<ImportedPrimitive> primitives;
        std::vector<u32> children;
    };

    struct ImportedModel {
        std::string name;
        std::vector<ImportedNode> nodes;
        std::vector<u32> roots;

        [[nodiscard]] bool valid() const {
            return !nodes.empty();
        }
    };

    [[nodiscard]] std::vector<std::string> part_names(const RawModel& model);

    [[nodiscard]] std::optional<std::vector<std::filesystem::path>>
    gltf_dependencies(const std::filesystem::path& path);

    RawModel parse_gltf(const std::filesystem::path& path, const std::string& asset_name = {});

    ImportedModel upload_gltf(ResourceManager& resources, const RawModel& raw);

    ImportedModel import_gltf(ResourceManager& resources, const std::filesystem::path& path,
                              const std::string& asset_name = {});
} // namespace star::resources
