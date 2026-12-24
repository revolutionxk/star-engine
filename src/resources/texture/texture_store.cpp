#include "star/resources/texture/texture_store.hpp"

#include <spdlog/fmt/fmt.h>

#include "star/core/file.hpp"
#include "star/core/hash.hpp"
#include "star/core/logger.hpp"
#include "star/project/project.hpp"
#include "star/resources/pack/asset_codec.hpp"
#include "star/resources/texture/block_compression.hpp"
#include "star/resources/texture/image.hpp"

namespace star::resources {
    constexpr u32 ENCODER_VERSION = 1;

    static std::string_view as_text(const std::vector<u8>& bytes) {
        return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
    }

    static std::string file_name_for(const std::span<const u8> image, const TextureUse use,
                                     const graphics::BlockFamily family) {
        Hasher hasher;
        hasher.add(ENCODER_VERSION);
        hasher.add(use);
        if (family != graphics::BlockFamily::Desktop)
            hasher.add(family);
        hasher.add(image.data(), image.size());
        return fmt::format("{:016x}-{:x}.texture", hasher.value(), image.size());
    }

    TextureStore TextureStore::of_project(const std::filesystem::path& root, const graphics::BlockFamily family) {
        const auto folder = root.empty() ? std::filesystem::path{} : root / project::layout::CACHE / "Textures";
        return {folder, family};
    }

    Result<RawTexture, AssetError> TextureStore::load(const std::span<const u8> image, const TextureUse use) const {
        const auto file = m_folder.empty() ? std::filesystem::path{} : m_folder / file_name_for(image, use, m_family);
        if (!file.empty())
            if (const auto bytes = read_file(file))
                if (auto kept = decode_texture(*bytes)) {
                    kept->use = use;
                    return std::move(*kept);
                }

        return decode_image(image, use)
            .transform([this](RawTexture raw) { return compressed(std::move(raw), m_family); })
            .transform([&file](RawTexture texture) {
                if (!file.empty())
                    if (const auto error = write_file(file, as_text(encode_texture(texture))))
                        STAR_LOG_WARN(LogCategory::Resources, "A texture was not kept in the cache. {}",
                                      error.message());
                return texture;
            });
    }
} // namespace star::resources
