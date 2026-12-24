#include "star/resources/texture/block_compression.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <optional>
#include <thread>
#include <utility>

#include <astcenc.h>
#include <bc7enc.h>
#include <rgbcx.h>

#include "star/core/parallel.hpp"
#include "star/resources/texture/mipmaps.hpp"

namespace star::resources {
    using graphics::BlockFamily;
    using graphics::TextureFormat;

    constexpr u32 BLOCK_SIDE = 4;
    constexpr u32 CHANNELS = 4;
    constexpr u32 BLOCK_BYTES = 16;
    constexpr u32 PARTITIONS_TRIED = 16;
    constexpr f32 MOBILE_EFFORT = 10.0f;

    using Block = std::array<u8, BLOCK_SIDE * BLOCK_SIDE * CHANNELS>;

    static bc7enc_compress_block_params make_encoder() {
        bc7enc_compress_block_init();
        rgbcx::init();
        bc7enc_compress_block_params params;
        bc7enc_compress_block_params_init(&params);
        bc7enc_compress_block_params_init_linear_weights(&params);
        params.m_max_partitions = PARTITIONS_TRIED;
        return params;
    }

    static Block block_at(const u8* texels, const u32 width, const u32 height, const u32 column, const u32 row) {
        Block block;
        for (u32 y = 0; y < BLOCK_SIDE; ++y)
            for (u32 x = 0; x < BLOCK_SIDE; ++x) {
                const std::size_t from_x = std::min(column * BLOCK_SIDE + x, width - 1);
                const std::size_t from_y = std::min(row * BLOCK_SIDE + y, height - 1);
                std::memcpy(&block[(y * BLOCK_SIDE + x) * CHANNELS], texels + (from_y * width + from_x) * CHANNELS,
                            CHANNELS);
            }
        return block;
    }

    static void encode_for_desktop(const u8* texels, const u32 width, const u32 height, const TextureFormat format,
                                   u8* out) {
        static const auto params = make_encoder();
        const u32 columns = (width + BLOCK_SIDE - 1) / BLOCK_SIDE;
        const u32 rows = (height + BLOCK_SIDE - 1) / BLOCK_SIDE;
        parallel_for(rows, [&](const std::size_t row) {
            for (u32 column = 0; column < columns; ++column) {
                const auto block = block_at(texels, width, height, column, static_cast<u32>(row));
                u8* target = out + (row * columns + column) * BLOCK_BYTES;
                if (format == TextureFormat::BC5)
                    rgbcx::encode_bc5(target, block.data());
                else
                    bc7enc_compress_block(target, block.data(), &params);
            }
        });
    }

    class MobileEncoder {
      public:
        MobileEncoder(const TextureFormat format, const TextureUse use) : m_use(use) {
            astcenc_config config{};
            const u32 side = graphics::block_side(format);
            if (astcenc_config_init(use == TextureUse::Color ? ASTCENC_PRF_LDR_SRGB : ASTCENC_PRF_LDR, side, side, 1,
                                    MOBILE_EFFORT, 0, &config) == ASTCENC_SUCCESS)
                astcenc_context_alloc(&config, m_threads, &m_context);
        }

        ~MobileEncoder() {
            astcenc_context_free(m_context);
        }

        MobileEncoder(const MobileEncoder&) = delete;
        MobileEncoder& operator=(const MobileEncoder&) = delete;

        void encode(const u8* texels, const u32 width, const u32 height, u8* out, const std::size_t size) const {
            void* slice = const_cast<u8*>(texels);
            astcenc_image image{width, height, 1, ASTCENC_TYPE_U8, &slice};
            const auto last = m_use == TextureUse::Normal ? std::pair{ASTCENC_SWZ_0, ASTCENC_SWZ_1}
                                                          : std::pair{ASTCENC_SWZ_B, ASTCENC_SWZ_A};
            const astcenc_swizzle order{ASTCENC_SWZ_R, ASTCENC_SWZ_G, last.first, last.second};
            parallel_for(m_threads, [&](const std::size_t thread) {
                astcenc_compress_image(m_context, &image, &order, out, size, static_cast<u32>(thread));
            });
            astcenc_compress_reset(m_context);
        }

      private:
        TextureUse m_use;
        u32 m_threads{std::max(std::thread::hardware_concurrency(), 1u)};
        astcenc_context* m_context{nullptr};
    };

    static TextureFormat format_for(const TextureUse use, const BlockFamily family) {
        if (family == BlockFamily::Mobile)
            return use == TextureUse::Normal ? TextureFormat::ASTC4x4 : TextureFormat::ASTC6x6;
        return use == TextureUse::Normal ? TextureFormat::BC5 : TextureFormat::BC7;
    }

    RawTexture compressed(RawTexture texture, const BlockFamily family) {
        if (texture.format != TextureFormat::RGBA8 || texture.width % BLOCK_SIDE != 0 ||
            texture.height % BLOCK_SIDE != 0)
            return texture;

        const auto format = format_for(texture.use, family);
        std::vector<u8> blocks(mip_chain_size(texture.width, texture.height, format));
        std::optional<MobileEncoder> mobile;
        if (family == BlockFamily::Mobile)
            mobile.emplace(format, texture.use);

        const u8* texels = texture.pixels.data();
        u8* out = blocks.data();
        u32 width = texture.width;
        u32 height = texture.height;
        for (u32 level = mip_count(width, height); level > 0; --level) {
            const auto size = level_size(width, height, format);
            if (mobile)
                mobile->encode(texels, width, height, out, size);
            else
                encode_for_desktop(texels, width, height, format, out);
            texels += level_size(width, height, TextureFormat::RGBA8);
            out += size;
            width = std::max(width / 2, 1u);
            height = std::max(height / 2, 1u);
        }

        texture.format = format;
        texture.pixels = std::move(blocks);
        return texture;
    }
} // namespace star::resources
