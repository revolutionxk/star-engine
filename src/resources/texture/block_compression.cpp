#include "star/resources/texture/block_compression.hpp"

#include <algorithm>
#include <array>
#include <cstring>

#include <bc7enc.h>
#include <rgbcx.h>

#include "star/core/parallel.hpp"
#include "star/resources/texture/mipmaps.hpp"

namespace star::resources {
    using graphics::TextureFormat;

    constexpr u32 BLOCK_SIDE = 4;
    constexpr u32 CHANNELS = 4;
    constexpr u32 BLOCK_BYTES = 16;
    constexpr u32 PARTITIONS_TRIED = 16;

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

    RawTexture compressed(RawTexture texture) {
        if (texture.format != TextureFormat::RGBA8 || texture.width % BLOCK_SIDE != 0 ||
            texture.height % BLOCK_SIDE != 0)
            return texture;

        static const auto params = make_encoder();
        const auto format = texture.use == TextureUse::Normal ? TextureFormat::BC5 : TextureFormat::BC7;
        std::vector<u8> blocks(mip_chain_size(texture.width, texture.height, format));

        const u8* texels = texture.pixels.data();
        u8* out = blocks.data();
        u32 width = texture.width;
        u32 height = texture.height;
        for (u32 level = mip_count(width, height); level > 0; --level) {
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
            texels += level_size(width, height, TextureFormat::RGBA8);
            out += level_size(width, height, format);
            width = std::max(width / 2, 1u);
            height = std::max(height / 2, 1u);
        }

        texture.format = format;
        texture.pixels = std::move(blocks);
        return texture;
    }
} // namespace star::resources
