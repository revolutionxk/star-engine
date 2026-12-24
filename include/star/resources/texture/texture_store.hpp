#pragma once

#include <filesystem>
#include <span>

#include "star/resources/asset_error.hpp"
#include "star/resources/raw_assets.hpp"

namespace star::resources {
    class TextureStore {
      public:
        TextureStore() = default;

        TextureStore(std::filesystem::path folder, const graphics::BlockFamily family)
            : m_folder(std::move(folder)), m_family(family) {}

        [[nodiscard]] static TextureStore of_project(const std::filesystem::path& root, graphics::BlockFamily family);

        [[nodiscard]] Result<RawTexture, AssetError> load(std::span<const u8> image, TextureUse use) const;

      private:
        std::filesystem::path m_folder;
        graphics::BlockFamily m_family{graphics::BlockFamily::Desktop};
    };
} // namespace star::resources
