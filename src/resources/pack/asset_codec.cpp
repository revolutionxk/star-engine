#include "star/resources/pack/asset_codec.hpp"

#include <algorithm>
#include <array>

#include "byte_stream.hpp"
#include "star/core/assert.hpp"
#include "star/resources/texture/mipmaps.hpp"

namespace star::resources {
    namespace detail {
        using graphics::TextureFormat;

        struct PackedFormat {
            u32 code;
            TextureFormat format;
            std::size_t texel_size;
        };

        constexpr std::array PACKED_FORMATS{
            PackedFormat{3, TextureFormat::RGBA8, 4},
            PackedFormat{5, TextureFormat::RGBA32F, 16},
        };
    } // namespace detail

    std::vector<u8> encode_mesh(const RawMesh& mesh) {
        detail::ByteWriter out;
        out.write(static_cast<u32>(sizeof(graphics::Vertex)));
        out.write(static_cast<u32>(mesh.vertices.size()));
        out.write(static_cast<u32>(mesh.indices.size()));
        out.write_array(mesh.vertices);
        out.write_array(mesh.indices);
        return out.take();
    }

    std::optional<RawMesh> decode_mesh(const std::span<const u8> bytes) {
        detail::ByteReader in{bytes};
        u32 stride = 0;
        u32 vertex_count = 0;
        u32 index_count = 0;
        if (!in.read(stride) || stride != sizeof(graphics::Vertex) || !in.read(vertex_count) || !in.read(index_count))
            return std::nullopt;

        RawMesh mesh;
        if (!in.read_array(mesh.vertices, vertex_count) || !in.read_array(mesh.indices, index_count) || !in.at_end())
            return std::nullopt;
        if (std::ranges::any_of(mesh.indices, [vertex_count](const u32 index) { return index >= vertex_count; }))
            return std::nullopt;
        return mesh;
    }

    std::vector<u8> encode_texture(const RawTexture& texture) {
        const auto packed = std::ranges::find(detail::PACKED_FORMATS, texture.format, &detail::PackedFormat::format);
        STAR_ASSERT(packed != detail::PACKED_FORMATS.end(), "Texture '{}' has a format packs cannot hold",
                    texture.name);

        detail::ByteWriter out;
        out.write(texture.width);
        out.write(texture.height);
        out.write(packed != detail::PACKED_FORMATS.end() ? packed->code : 0u);
        out.write_array(texture.pixels);
        return out.take();
    }

    std::optional<RawTexture> decode_texture(const std::span<const u8> bytes) {
        detail::ByteReader in{bytes};
        RawTexture texture;
        u32 format = 0;
        if (!in.read(texture.width) || !in.read(texture.height) || !in.read(format))
            return std::nullopt;

        const auto packed = std::ranges::find(detail::PACKED_FORMATS, format, &detail::PackedFormat::code);
        if (packed == detail::PACKED_FORMATS.end() || texture.width == 0 || texture.height == 0)
            return std::nullopt;

        texture.format = packed->format;
        const std::size_t size = mip_chain_size(texture.width, texture.height, packed->texel_size);
        if (!in.read_array(texture.pixels, size) || !in.at_end())
            return std::nullopt;
        return texture;
    }

    std::vector<u8> encode_document(const nlohmann::json& document) {
        return nlohmann::json::to_cbor(document);
    }

    std::optional<nlohmann::json> decode_document(const std::span<const u8> bytes) {
        auto document = nlohmann::json::from_cbor(bytes.begin(), bytes.end(), true, false);
        if (document.is_discarded())
            return std::nullopt;
        return document;
    }
} // namespace star::resources
