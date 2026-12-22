#include "star/resources/pack/asset_codec.hpp"

#include <algorithm>
#include <array>

#include "byte_stream.hpp"
#include "star/core/assert.hpp"
#include "star/resources/texture/mipmaps.hpp"

namespace star::resources {
    using graphics::TextureFormat;

    struct PackedFormat {
        u32 code;
        TextureFormat format;
    };

    constexpr std::array PACKED_FORMATS{
        PackedFormat{3, TextureFormat::RGBA8},   PackedFormat{5, TextureFormat::RGBA32F},
        PackedFormat{6, TextureFormat::RGBA16F}, PackedFormat{7, TextureFormat::BC5},
        PackedFormat{8, TextureFormat::BC7},
    };

    std::vector<u8> encode_mesh(const RawMesh& mesh) {
        ByteWriter out;
        out.write(static_cast<u32>(sizeof(graphics::Vertex)));
        out.write(static_cast<u32>(mesh.vertices.size()));
        out.write(static_cast<u32>(mesh.indices.size()));
        out.write_array(mesh.vertices);
        out.write_array(mesh.indices);
        return out.take();
    }

    std::optional<RawMesh> decode_mesh(const std::span<const u8> bytes) {
        ByteReader in{bytes};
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
        const auto packed = std::ranges::find(PACKED_FORMATS, texture.format, &PackedFormat::format);
        STAR_ASSERT(packed != PACKED_FORMATS.end(), "Texture '{}' has a format packs cannot hold", texture.name);

        ByteWriter out;
        out.write(texture.width);
        out.write(texture.height);
        out.write(packed != PACKED_FORMATS.end() ? packed->code : 0u);
        out.write(texture.average);
        out.write_array(texture.pixels);
        return out.take();
    }

    std::optional<RawTexture> decode_texture(const std::span<const u8> bytes) {
        ByteReader in{bytes};
        RawTexture texture;
        u32 format = 0;
        if (!in.read(texture.width) || !in.read(texture.height) || !in.read(format) || !in.read(texture.average))
            return std::nullopt;

        const auto packed = std::ranges::find(PACKED_FORMATS, format, &PackedFormat::code);
        if (packed == PACKED_FORMATS.end() || texture.width == 0 || texture.height == 0)
            return std::nullopt;

        texture.format = packed->format;
        const std::size_t size = mip_chain_size(texture.width, texture.height, packed->format);
        if (!in.read_array(texture.pixels, size) || !in.at_end())
            return std::nullopt;
        return texture;
    }

    std::vector<u8> encode_shader(const RawShader& shader) {
        ByteWriter out;
        out.write(shader.kind);
        out.write(static_cast<u32>(shader.parameters.size()));
        for (const auto& parameter : shader.parameters) {
            out.write_string(parameter.name);
            out.write(parameter.kind);
            out.write(parameter.initial);
            out.write(parameter.numbers);
            out.write(parameter.stage);
        }
        out.write(static_cast<u32>(shader.variants.size()));
        for (const auto& variant : shader.variants) {
            out.write(variant.language);
            for (const auto& [vertex, fragment] : variant.programs) {
                out.write(static_cast<u32>(vertex.size()));
                out.write(static_cast<u32>(fragment.size()));
                out.write_array(vertex);
                out.write_array(fragment);
            }
        }
        return out.take();
    }

    std::optional<RawShader> decode_shader(const std::span<const u8> bytes) {
        ByteReader in{bytes};
        RawShader shader;
        u32 count = 0;
        if (!in.read(shader.kind) || !in.read(count))
            return std::nullopt;
        for (u32 i = 0; i < count; ++i) {
            auto& parameter = shader.parameters.emplace_back();
            if (!in.read_string(parameter.name) || !in.read(parameter.kind) || !in.read(parameter.initial) ||
                !in.read(parameter.numbers) || !in.read(parameter.stage))
                return std::nullopt;
        }
        if (!in.read(count))
            return std::nullopt;
        for (u32 i = 0; i < count; ++i) {
            auto& variant = shader.variants.emplace_back();
            if (!in.read(variant.language))
                return std::nullopt;
            for (auto& [vertex, fragment] : variant.programs) {
                u32 vertex_size = 0;
                u32 fragment_size = 0;
                if (!in.read(vertex_size) || !in.read(fragment_size) || !in.read_array(vertex, vertex_size) ||
                    !in.read_array(fragment, fragment_size))
                    return std::nullopt;
            }
        }
        return in.at_end() ? std::optional{std::move(shader)} : std::nullopt;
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
