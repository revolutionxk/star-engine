#pragma once

#include <filesystem>
#include <span>

#include "star/resources/asset_error.hpp"
#include "star/resources/raw_assets.hpp"

namespace star::resources {
    class TextureStore {
      public:
        TextureStore() = default;

        explicit TextureStore(std::filesystem::path folder) : m_folder(std::move(folder)) {}

        [[nodiscard]] static TextureStore of_project(const std::filesystem::path& root);

        [[nodiscard]] Result<RawTexture, AssetError> load(std::span<const u8> image, TextureUse use) const;

      private:
        std::filesystem::path m_folder;
    };
} // namespace star::resources
