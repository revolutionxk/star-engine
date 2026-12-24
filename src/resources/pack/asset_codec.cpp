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
        PackedFormat{3, TextureFormat::RGBA8},    PackedFormat{5, TextureFormat::RGBA32F},
        PackedFormat{6, TextureFormat::RGBA16F},  PackedFormat{7, TextureFormat::BC5},
        PackedFormat{8, TextureFormat::BC7},      PackedFormat{9, TextureFormat::ASTC4x4},
        PackedFormat{10, TextureFormat::ASTC6x6},
    };

    std::vector<u8> encode_mesh(const RawMesh& mesh) {
        ByteWriter out;
        out.write(static_cast<u32>(sizeof(graphics::Vertex)));
        out.write(static_cast<u32>(mesh.vertices.size()));
        out.write(static_cast<u32>(mesh.indices.size()));
        out.write_array(mesh.vertices);
        out.write_array(mesh.indices);
        out.write(static_cast<u32>(mesh.coarse.levels.size()));
        out.write_array(mesh.coarse.levels);
        out.write(static_cast<u32>(mesh.coarse.indices.size()));
        out.write_array(mesh.coarse.indices);
        out.write(static_cast<u32>(mesh.skin.joints.size()));
        for (const auto& joint : mesh.skin.joints)
            out.write_string(joint);
        out.write_array(mesh.skin.inverse_binds);
        out.write_array(mesh.skin.bounds);
        out.write_array(mesh.skin.vertices);
        out.write(static_cast<u32>(mesh.morphs.size()));
        for (const auto& morph : mesh.morphs) {
            out.write_string(morph.name);
            out.write(morph.weight);
            out.write(static_cast<u32>(morph.moved.size()));
            out.write_array(morph.moved);
        }
        return out.take();
    }

    static bool read_coarse(ByteReader& in, const u32 vertex_count, const u32 index_count, CoarseMesh& coarse) {
        u32 level_count = 0;
        u32 coarse_count = 0;
        if (!in.read(level_count) || !in.read_array(coarse.levels, level_count) || !in.read(coarse_count) ||
            !in.read_array(coarse.indices, coarse_count))
            return false;
        const u64 end = u64{index_count} + coarse_count;
        return std::ranges::all_of(coarse.levels,
                                   [&](const MeshLevel& level) {
                                       return level.first >= index_count && u64{level.first} + level.count <= end;
                                   }) &&
               std::ranges::all_of(coarse.indices, [vertex_count](const u32 index) { return index < vertex_count; });
    }

    static bool read_skin(ByteReader& in, const u32 vertex_count, Skin& skin) {
        u32 joint_count = 0;
        if (!in.read(joint_count))
            return false;
        for (u32 i = 0; i < joint_count; ++i)
            if (!in.read_string(skin.joints.emplace_back()))
                return false;
        return joint_count == 0 ||
               (in.read_array(skin.inverse_binds, joint_count) && in.read_array(skin.bounds, joint_count) &&
                in.read_array(skin.vertices, vertex_count) &&
                std::ranges::all_of(skin.vertices, [joint_count](const graphics::SkinVertex& vertex) {
                    return std::ranges::all_of(vertex.joints, [joint_count](const i16 joint) {
                        return joint >= 0 && static_cast<u32>(joint) < joint_count;
                    });
                }));
    }

    static bool read_morphs(ByteReader& in, const u32 vertex_count, std::vector<Morph>& morphs) {
        u32 morph_count = 0;
        if (!in.read(morph_count))
            return false;
        for (u32 i = 0; i < morph_count; ++i) {
            auto& morph = morphs.emplace_back();
            u32 moved_count = 0;
            if (!in.read_string(morph.name) || !in.read(morph.weight) || !in.read(moved_count) ||
                !in.read_array(morph.moved, moved_count) ||
                std::ranges::any_of(morph.moved,
                                    [vertex_count](const MovedVertex& moved) { return moved.vertex >= vertex_count; }))
                return false;
        }
        return true;
    }

    std::optional<RawMesh> decode_mesh(const std::span<const u8> bytes) {
        ByteReader in{bytes};
        u32 stride = 0;
        u32 vertex_count = 0;
        u32 index_count = 0;
        if (!in.read(stride) || stride != sizeof(graphics::Vertex) || !in.read(vertex_count) || !in.read(index_count))
            return std::nullopt;

        RawMesh mesh;
        if (!in.read_array(mesh.vertices, vertex_count) || !in.read_array(mesh.indices, index_count) ||
            !read_coarse(in, vertex_count, index_count, mesh.coarse) || !read_skin(in, vertex_count, mesh.skin) ||
            !read_morphs(in, vertex_count, mesh.morphs) || !in.at_end())
            return std::nullopt;
        if (std::ranges::any_of(mesh.indices, [vertex_count](const u32 index) { return index >= vertex_count; }))
            return std::nullopt;
        return mesh;
    }

    template<typename T>
    static void write_frames(ByteWriter& out, const std::vector<T>& frames) {
        out.write(static_cast<u32>(frames.size()));
        out.write_array(frames);
    }

    template<typename T>
    static bool read_frames(ByteReader& in, const u32 frame_count, std::vector<T>& frames) {
        u32 count = 0;
        return in.read(count) && (count <= 1 || count == frame_count) && in.read_array(frames, count);
    }

    std::vector<u8> encode_rig(const Rig& rig) {
        ByteWriter out;
        out.write(static_cast<u32>(rig.joints.size()));
        for (const auto& joint : rig.joints) {
            out.write_string(joint.name);
            out.write(joint.parent);
            out.write(joint.rest);
        }
        out.write(static_cast<u32>(rig.morphs.size()));
        for (const auto& morph : rig.morphs) {
            out.write_string(morph.name);
            out.write(morph.rest);
        }
        out.write(static_cast<u32>(rig.clips.size()));
        for (const auto& clip : rig.clips) {
            out.write_string(clip.name);
            out.write(clip.seconds);
            out.write(clip.frame_count);
            out.write(static_cast<u32>(clip.tracks.size()));
            for (const auto& track : clip.tracks) {
                out.write(track.joint);
                write_frames(out, track.positions);
                write_frames(out, track.rotations);
                write_frames(out, track.scales);
            }
            out.write(static_cast<u32>(clip.morph_tracks.size()));
            for (const auto& track : clip.morph_tracks) {
                out.write(track.morph);
                write_frames(out, track.weights);
            }
        }
        return out.take();
    }

    std::optional<Rig> decode_rig(const std::span<const u8> bytes) {
        ByteReader in{bytes};
        Rig rig;
        u32 joint_count = 0;
        u32 clip_count = 0;
        if (!in.read(joint_count))
            return std::nullopt;
        for (u32 i = 0; i < joint_count; ++i) {
            auto& joint = rig.joints.emplace_back();
            if (!in.read_string(joint.name) || !in.read(joint.parent) || !in.read(joint.rest) ||
                joint.parent >= static_cast<i32>(i))
                return std::nullopt;
        }
        u32 morph_count = 0;
        if (!in.read(morph_count))
            return std::nullopt;
        for (u32 i = 0; i < morph_count; ++i) {
            auto& morph = rig.morphs.emplace_back();
            if (!in.read_string(morph.name) || !in.read(morph.rest))
                return std::nullopt;
        }
        if (!in.read(clip_count))
            return std::nullopt;
        for (u32 i = 0; i < clip_count; ++i) {
            auto& clip = rig.clips.emplace_back();
            u32 track_count = 0;
            if (!in.read_string(clip.name) || !in.read(clip.seconds) || !in.read(clip.frame_count) ||
                clip.frame_count == 0 || !in.read(track_count))
                return std::nullopt;
            for (u32 k = 0; k < track_count; ++k) {
                auto& track = clip.tracks.emplace_back();
                if (!in.read(track.joint) || track.joint >= joint_count ||
                    !read_frames(in, clip.frame_count, track.positions) ||
                    !read_frames(in, clip.frame_count, track.rotations) ||
                    !read_frames(in, clip.frame_count, track.scales))
                    return std::nullopt;
            }
            if (!in.read(track_count))
                return std::nullopt;
            for (u32 k = 0; k < track_count; ++k) {
                auto& track = clip.morph_tracks.emplace_back();
                if (!in.read(track.morph) || track.morph >= morph_count ||
                    !read_frames(in, clip.frame_count, track.weights))
                    return std::nullopt;
            }
        }
        return in.at_end() ? std::optional{std::move(rig)} : std::nullopt;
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
