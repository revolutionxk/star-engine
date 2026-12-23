#include "star/resources/import/gltf_importer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <utility>

#include <cgltf.h>

#include "gltf_rig.hpp"
#include "star/core/file.hpp"
#include "star/core/logger.hpp"
#include "star/core/parallel.hpp"
#include "star/graphics/vertex.hpp"
#include "star/resources/asset_meta.hpp"
#include "star/resources/material/material.hpp"
#include "star/resources/material_asset.hpp"
#include "star/resources/mesh/mesh.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/texture/image.hpp"
#include "star/resources/texture/texture.hpp"
#include "star/resources/texture/texture_store.hpp"

namespace star::resources {
    static Vector3 read_vec3(const cgltf_accessor* acc, const cgltf_size i) {
        float v[3] = {0.0f, 0.0f, 0.0f};
        if (acc)
            cgltf_accessor_read_float(acc, i, v, 3);
        return {v[0], v[1], v[2]};
    }

    static Vector2 read_vec2(const cgltf_accessor* acc, const cgltf_size i) {
        float v[2] = {0.0f, 0.0f};
        if (acc)
            cgltf_accessor_read_float(acc, i, v, 2);
        return {v[0], v[1]};
    }

    static void compute_normals(RawMesh& mesh) {
        for (auto& v : mesh.vertices)
            v.normal = Vector3{0.0f, 0.0f, 0.0f};
        for (cgltf_size t = 0; t + 2 < mesh.indices.size(); t += 3) {
            const u32 i0 = mesh.indices[t], i1 = mesh.indices[t + 1], i2 = mesh.indices[t + 2];
            const Vector3 e1 = mesh.vertices[i1].position - mesh.vertices[i0].position;
            const Vector3 e2 = mesh.vertices[i2].position - mesh.vertices[i0].position;
            const Vector3 n = e1.cross(e2);
            mesh.vertices[i0].normal += n;
            mesh.vertices[i1].normal += n;
            mesh.vertices[i2].normal += n;
        }
        for (auto& v : mesh.vertices) {
            if (v.normal.length_squared() > 1e-12f)
                v.normal = v.normal.normalized();
            else
                v.normal = Vector3{0.0f, 1.0f, 0.0f};
        }
    }

    static void compute_tangents(RawMesh& mesh) {
        std::vector<Vector3> tan(mesh.vertices.size(), Vector3{0.0f, 0.0f, 0.0f});
        std::vector<Vector3> bit(mesh.vertices.size(), Vector3{0.0f, 0.0f, 0.0f});
        for (cgltf_size t = 0; t + 2 < mesh.indices.size(); t += 3) {
            const u32 i0 = mesh.indices[t], i1 = mesh.indices[t + 1], i2 = mesh.indices[t + 2];
            const Vector3 p0 = mesh.vertices[i0].position;
            const Vector3 e1 = mesh.vertices[i1].position - p0;
            const Vector3 e2 = mesh.vertices[i2].position - p0;
            const Vector2 uv0 = mesh.vertices[i0].tex_coords;
            const Vector2 duv1{mesh.vertices[i1].tex_coords.x - uv0.x, mesh.vertices[i1].tex_coords.y - uv0.y};
            const Vector2 duv2{mesh.vertices[i2].tex_coords.x - uv0.x, mesh.vertices[i2].tex_coords.y - uv0.y};
            const float det = duv1.x * duv2.y - duv2.x * duv1.y;
            if (std::abs(det) < 1e-8f)
                continue;
            const float r = 1.0f / det;
            const Vector3 tdir = (e1 * duv2.y - e2 * duv1.y) * r;
            const Vector3 bdir = (e2 * duv1.x - e1 * duv2.x) * r;
            tan[i0] += tdir;
            tan[i1] += tdir;
            tan[i2] += tdir;
            bit[i0] += bdir;
            bit[i1] += bdir;
            bit[i2] += bdir;
        }
        for (cgltf_size i = 0; i < mesh.vertices.size(); ++i) {
            const Vector3 n = mesh.vertices[i].normal;
            Vector3 t = tan[i] - n * n.dot(tan[i]);
            if (t.length_squared() < 1e-12f) {
                const Vector3 axis = std::abs(n.x) < 0.9f ? Vector3{1.0f, 0.0f, 0.0f} : Vector3{0.0f, 1.0f, 0.0f};
                t = axis - n * n.dot(axis);
            }
            t = t.normalized();
            const float w = n.cross(t).dot(bit[i]) > 0.0f ? -1.0f : 1.0f;
            mesh.vertices[i].tangent = {t.x, t.y, t.z, w};
        }
    }

    using Document = std::unique_ptr<cgltf_data, decltype(&cgltf_free)>;

    static std::string_view reason(const cgltf_result result) {
        switch (result) {
            case cgltf_result_data_too_short:
                return "the file ends too early";
            case cgltf_result_unknown_format:
                return "not a glTF file";
            case cgltf_result_invalid_json:
                return "invalid JSON";
            case cgltf_result_invalid_gltf:
                return "invalid glTF";
            case cgltf_result_file_not_found:
                return "a buffer file is missing";
            case cgltf_result_legacy_gltf:
                return "glTF 1.0";
            default:
                return "the file could not be read";
        }
    }

    static Result<Document, AssetError> open(const std::filesystem::path& path) {
        const cgltf_options options{};
        cgltf_data* data = nullptr;
        const auto result = cgltf_parse_file(&options, path.string().c_str(), &data);
        Document document{data, &cgltf_free};
        if (result == cgltf_result_success)
            return document;

        const auto code = result == cgltf_result_file_not_found ? AssetError::NotFound
                          : result == cgltf_result_legacy_gltf  ? AssetError::Unsupported
                                                                : AssetError::Malformed;
        return fail(code, path.string(), code == AssetError::NotFound ? "" : std::string{reason(result)});
    }

    static std::optional<std::filesystem::path> external_file(const char* uri) {
        if (!uri || std::strncmp(uri, "data:", 5) == 0)
            return std::nullopt;
        std::string file = uri;
        file.push_back('\0');
        cgltf_decode_uri(file.data());
        return file.c_str();
    }

    static Result<RawTexture, AssetError> load_image(const cgltf_image* image, const std::filesystem::path& dir,
                                                     const TextureUse use, const TextureStore* store) {
        const auto decode = [use, store](const std::span<const u8> bytes) {
            return store ? store->load(bytes, use) : decode_image(bytes, use);
        };
        if (image->buffer_view) {
            const cgltf_buffer_view* view = image->buffer_view;
            return decode({static_cast<const u8*>(view->buffer->data) + view->offset, view->size});
        }
        if (!image->uri)
            return fail(AssetError::Malformed, {}, "the image has no source");

        if (const auto file = external_file(image->uri)) {
            const auto bytes = read_file(dir / *file);
            if (!bytes)
                return fail(AssetError::NotFound, (dir / *file).string());
            return decode(*bytes);
        }

        const char* comma = std::strchr(image->uri, ',');
        if (!comma)
            return fail(AssetError::Malformed, {}, "the embedded image has no data");
        const char* b64 = comma + 1;
        const cgltf_size len = std::strlen(b64);
        cgltf_size size = len / 4 * 3;
        if (len >= 2 && b64[len - 1] == '=')
            --size;
        if (len >= 2 && b64[len - 2] == '=')
            --size;
        constexpr cgltf_options opt{};
        void* decoded = nullptr;
        if (cgltf_load_buffer_base64(&opt, size, b64, &decoded) != cgltf_result_success || !decoded)
            return fail(AssetError::Malformed, {}, "the embedded image is not base64");
        auto texture = decode({static_cast<const u8*>(decoded), size});
        std::free(decoded);
        return texture;
    }

    class ImageList {
      public:
        ImageList(const cgltf_data& data, std::filesystem::path dir, std::string base)
            : m_data(data), m_dir(std::move(dir)), m_base(std::move(base)) {}

        i32 index_of(const cgltf_texture_view& view, const char* slot, const TextureUse use) {
            if (!view.texture || !view.texture->image)
                return -1;
            const auto* image = view.texture->image;
            const auto known = std::ranges::find_if(
                m_requests, [&](const Request& request) { return request.image == image && request.use == use; });
            if (known != m_requests.end())
                return static_cast<i32>(known - m_requests.begin());

            const std::string number = std::to_string(image - m_data.images);
            m_requests.push_back({image, use, m_base + "#img" + number + "_" + slot});
            return static_cast<i32>(m_requests.size() - 1);
        }

        void load_into(RawModel& model, const TextureStore* store) const {
            std::vector<std::optional<Result<RawTexture, AssetError>>> loaded(m_requests.size());
            parallel_for(m_requests.size(), [&](const std::size_t i) {
                loaded[i] = load_image(m_requests[i].image, m_dir, m_requests[i].use, store);
            });

            std::vector<i32> places(m_requests.size(), -1);
            for (std::size_t i = 0; i < m_requests.size(); ++i) {
                auto& texture = *loaded[i];
                if (!texture) {
                    STAR_LOG_WARN(LogCategory::Resources, "Skipped the image '{}'. {}", m_requests[i].name,
                                  describe(texture.error()));
                    continue;
                }
                places[i] = static_cast<i32>(model.textures.size());
                texture->name = m_requests[i].name;
                model.textures.push_back(std::move(*texture));
            }
            for (auto& material : model.materials)
                for (i32* index :
                     {&material.albedo_texture, &material.normal_texture, &material.metallic_roughness_texture,
                      &material.occlusion_texture, &material.emissive_texture})
                    if (*index >= 0)
                        *index = places[static_cast<std::size_t>(*index)];
        }

      private:
        struct Request {
            const cgltf_image* image;
            TextureUse use;
            std::string name;
        };

        const cgltf_data& m_data;
        std::filesystem::path m_dir;
        std::string m_base;
        std::vector<Request> m_requests;
    };

    static void make_room_for_morphs(RawMesh& mesh) {
        if (mesh.skin.is_empty())
            return;
        for (const auto& morph : mesh.morphs)
            for (const auto& moved : morph.moved) {
                const auto& [joints, weights] = mesh.skin.vertices[moved.vertex];
                const Vector3 place = mesh.vertices[moved.vertex].position + moved.position;
                for (std::size_t i = 0; i < joints.size(); ++i)
                    if (const auto joint = static_cast<std::size_t>(joints[i]); weights[i] > 0)
                        mesh.skin.bounds[joint].expand(mesh.skin.inverse_binds[joint].transform_point(place));
            }
    }

    static AlphaMode alpha_mode_of(const cgltf_alpha_mode mode) {
        switch (mode) {
            case cgltf_alpha_mode_mask:
                return AlphaMode::Mask;
            case cgltf_alpha_mode_blend:
                return AlphaMode::Blend;
            default:
                return AlphaMode::Opaque;
        }
    }

    static RawMaterial parse_material(const cgltf_data* data, const cgltf_material* gm, const std::string& base,
                                      ImageList& images) {
        RawMaterial m;
        const auto idx = static_cast<cgltf_size>(gm - data->materials);
        m.name = base + "#mat" + std::to_string(idx) + (gm->name ? std::string{"_"} + gm->name : std::string{});

        if (gm->has_pbr_metallic_roughness) {
            const auto& p = gm->pbr_metallic_roughness;
            m.albedo_color = {p.base_color_factor[0], p.base_color_factor[1], p.base_color_factor[2],
                              p.base_color_factor[3]};
            m.metallic = p.metallic_factor;
            m.roughness = p.roughness_factor;
            m.albedo_texture = images.index_of(p.base_color_texture, "albedo", TextureUse::Color);
            m.metallic_roughness_texture = images.index_of(p.metallic_roughness_texture, "mr", TextureUse::Data);
        }
        m.normal_texture = images.index_of(gm->normal_texture, "normal", TextureUse::Normal);
        m.normal_scale = m.normal_texture >= 0 ? gm->normal_texture.scale : 1.0f;
        m.occlusion_texture = images.index_of(gm->occlusion_texture, "occlusion", TextureUse::Data);
        m.occlusion_strength = m.occlusion_texture >= 0 ? gm->occlusion_texture.scale : 1.0f;
        m.emissive_color = {gm->emissive_factor[0], gm->emissive_factor[1], gm->emissive_factor[2], 1.0f};
        if (gm->has_emissive_strength)
            m.emissive_strength = gm->emissive_strength.emissive_strength;
        if (gm->has_clearcoat) {
            m.clearcoat = gm->clearcoat.clearcoat_factor;
            m.clearcoat_roughness = gm->clearcoat.clearcoat_roughness_factor;
        }
        if (gm->has_sheen) {
            const auto* color = gm->sheen.sheen_color_factor;
            m.sheen_color = {color[0], color[1], color[2], 1.0f};
            m.sheen = 1.0f;
        }
        if (gm->has_transmission)
            m.transmission = gm->transmission.transmission_factor;
        if (gm->has_ior)
            m.refraction = std::clamp((gm->ior.ior - 1.0f) * 0.4f, 0.0f, 1.0f);
        m.alpha_mode = alpha_mode_of(gm->alpha_mode);
        m.alpha_cutoff = gm->alpha_cutoff;
        m.double_sided = gm->double_sided != 0;
        m.emissive_texture = images.index_of(gm->emissive_texture, "emissive", TextureUse::Color);
        return m;
    }

    std::vector<std::string> part_names(const RawModel& model) {
        std::vector<std::string> names;
        const auto add = [&names](const auto& parts) {
            for (const auto& part : parts)
                names.push_back(part.name.substr(part.name.find('#')));
        };
        add(model.meshes);
        add(model.materials);
        add(model.textures);
        add(model.rigs);
        return names;
    }

    Result<std::vector<std::filesystem::path>, AssetError> gltf_dependencies(const std::filesystem::path& path) {
        const auto data = open(path);
        if (!data)
            return std::unexpected(data.error());

        std::vector<std::filesystem::path> files;
        const auto add = [&files](const char* uri) {
            if (auto file = external_file(uri))
                files.push_back(std::move(*file));
        };
        const cgltf_data& document = **data;
        for (cgltf_size i = 0; i < document.buffers_count; ++i)
            add(document.buffers[i].uri);
        for (cgltf_size i = 0; i < document.images_count; ++i)
            add(document.images[i].uri);
        return files;
    }

    Result<RawModel, AssetError> parse_gltf(const std::filesystem::path& path, const std::string& asset_name,
                                            const TextureStore* textures) {
        const auto document = open(path);
        if (!document)
            return std::unexpected(document.error());

        cgltf_data* data = document->get();
        const cgltf_options options{};
        if (const auto result = cgltf_load_buffers(&options, data, path.string().c_str());
            result != cgltf_result_success)
            return fail(AssetError::Malformed, path.string(), std::string{reason(result)});
        if (cgltf_validate(data) != cgltf_result_success)
            STAR_LOG_WARN(LogCategory::Resources, "'{}' breaks some rules of the glTF format", path.string());

        RawModel model;
        const std::string base = asset_name.empty() ? path.filename().string() : asset_name;
        model.name = path.filename().string();
        model.source_path = path;

        ImageList images{*data, path.parent_path(), base};
        model.materials.reserve(data->materials_count);
        for (cgltf_size m = 0; m < data->materials_count; ++m)
            model.materials.push_back(parse_material(data, &data->materials[m], base, images));
        images.load_into(model, textures);

        const RigReader rig_reader{*data};
        if (auto rig = rig_reader.read()) {
            rig->name = base + "#rig";
            model.rigs.push_back(std::move(*rig));
        }
        std::vector<const cgltf_skin*> mesh_skins(data->meshes_count);
        for (cgltf_size i = 0; i < data->nodes_count; ++i)
            if (const auto& node = data->nodes[i]; node.mesh && node.skin)
                mesh_skins[static_cast<cgltf_size>(node.mesh - data->meshes)] = node.skin;

        std::vector<std::vector<ModelPrimitive>> mesh_prims(data->meshes_count);
        for (cgltf_size mi = 0; mi < data->meshes_count; ++mi) {
            const cgltf_mesh& gmesh = data->meshes[mi];
            for (cgltf_size pi = 0; pi < gmesh.primitives_count; ++pi) {
                const cgltf_primitive& prim = gmesh.primitives[pi];
                if (prim.type != cgltf_primitive_type_triangles)
                    continue;

                const cgltf_accessor *pos = nullptr, *nrm = nullptr, *uv = nullptr, *tan = nullptr;
                for (cgltf_size a = 0; a < prim.attributes_count; ++a) {
                    const cgltf_attribute& attr = prim.attributes[a];
                    switch (attr.type) {
                        case cgltf_attribute_type_position:
                            pos = attr.data;
                            break;
                        case cgltf_attribute_type_normal:
                            nrm = attr.data;
                            break;
                        case cgltf_attribute_type_texcoord:
                            if (attr.index == 0)
                                uv = attr.data;
                            break;
                        case cgltf_attribute_type_tangent:
                            tan = attr.data;
                            break;
                        default:
                            break;
                    }
                }
                if (!pos || pos->count == 0)
                    continue;

                RawMesh mesh;
                mesh.name = base + "#m" + std::to_string(mi) + "_p" + std::to_string(pi);
                mesh.vertices.resize(pos->count);
                for (cgltf_size i = 0; i < pos->count; ++i) {
                    graphics::Vertex v{};
                    v.position = read_vec3(pos, i);
                    v.normal = read_vec3(nrm, i);
                    v.tex_coords = read_vec2(uv, i);
                    if (tan) {
                        float t[4] = {0.0f, 0.0f, 0.0f, 1.0f};
                        cgltf_accessor_read_float(tan, i, t, 4);
                        v.tangent = {t[0], t[1], t[2], t[3]};
                    }
                    mesh.vertices[i] = v;
                }

                if (prim.indices && prim.indices->count > 0) {
                    mesh.indices.resize(prim.indices->count);
                    for (cgltf_size k = 0; k < prim.indices->count; ++k)
                        mesh.indices[k] = static_cast<u32>(cgltf_accessor_read_index(prim.indices, k));
                } else {
                    mesh.indices.resize(pos->count);
                    for (cgltf_size k = 0; k < pos->count; ++k)
                        mesh.indices[k] = static_cast<u32>(k);
                }

                if (!nrm)
                    compute_normals(mesh);
                if (!tan)
                    compute_tangents(mesh);
                for (cgltf_size k = 0; k + 2 < mesh.indices.size(); k += 3)
                    std::swap(mesh.indices[k + 1], mesh.indices[k + 2]);

                if (mesh_skins[mi])
                    mesh.skin = rig_reader.read_skin(prim, *mesh_skins[mi]);
                mesh.morphs = read_morphs(gmesh, prim);
                make_room_for_morphs(mesh);
                mesh.coarse = make_coarse(mesh.vertices, mesh.indices);

                const auto mesh_index = static_cast<u32>(model.meshes.size());
                model.meshes.push_back(std::move(mesh));

                const i32 material_index = prim.material ? static_cast<i32>(prim.material - data->materials) : -1;
                mesh_prims[mi].push_back({mesh_index, material_index});
            }
        }

        model.nodes.resize(data->nodes_count);
        for (cgltf_size ni = 0; ni < data->nodes_count; ++ni) {
            const cgltf_node& gn = data->nodes[ni];
            ModelNode& node = model.nodes[ni];
            node.name = rig_reader.name_of(gn);
            node.is_joint = rig_reader.has(gn);
            node.has_skin = gn.mesh && gn.skin;
            const auto [position, rotation, scale] = pose_of(gn);
            node.position = position;
            node.rotation = rotation;
            node.scale = scale;

            if (gn.mesh) {
                const auto midx = static_cast<cgltf_size>(gn.mesh - data->meshes);
                node.primitives = mesh_prims[midx];
            }

            node.children.reserve(gn.children_count);
            for (cgltf_size c = 0; c < gn.children_count; ++c)
                node.children.push_back(static_cast<u32>(gn.children[c] - data->nodes));
        }

        const cgltf_scene* scene = data->scene ? data->scene : (data->scenes_count ? &data->scenes[0] : nullptr);
        if (scene) {
            for (cgltf_size k = 0; k < scene->nodes_count; ++k)
                model.roots.push_back(static_cast<u32>(scene->nodes[k] - data->nodes));
        } else {
            for (cgltf_size ni = 0; ni < data->nodes_count; ++ni)
                if (!data->nodes[ni].parent)
                    model.roots.push_back(static_cast<u32>(ni));
        }

        STAR_LOG_INFO(LogCategory::Resources,
                      "Parsed glTF '{}': {} nodes, {} meshes, {} materials, {} textures, {} animations", base,
                      model.nodes.size(), model.meshes.size(), model.materials.size(), model.textures.size(),
                      model.rigs.empty() ? 0 : model.rigs.front().clips.size());

        return model;
    }

    ImportedModel upload_gltf(ResourceManager& resources, const RawModel& raw) {
        const UUID model_uuid =
            raw.source_path.empty() ? UUID::generate() : ensure_asset_uuid(raw.source_path, part_names(raw));

        for (const RawTexture& texture : raw.textures)
            if (!resources.find_texture(texture.name, texture.use).is_valid())
                resources.add(texture.name, to_texture(texture), asset_part_uuid(model_uuid, texture.name));

        ImportedModel model{.name = raw.name, .nodes = raw.nodes, .roots = raw.roots};
        for (const RawMaterial& material : raw.materials) {
            const auto existing = resources.find<Material>(material.name);
            model.materials.push_back(
                existing.is_valid()
                    ? existing
                    : resources.add(material.name, material_from_json(material_to_json(material, raw), resources),
                                    asset_part_uuid(model_uuid, material.name)));
        }
        for (const RawMesh& mesh : raw.meshes) {
            model.has_morphs |= !mesh.morphs.empty();
            const auto existing = resources.find<Mesh>(mesh.name);
            model.meshes.push_back(
                existing.is_valid() ? existing
                                    : resources.add(mesh.name, to_mesh(mesh), asset_part_uuid(model_uuid, mesh.name)));
        }

        for (const Rig& rig : raw.rigs) {
            model.rig = resources.add(rig.name, rig, asset_part_uuid(model_uuid, rig.name));
            for (const auto& clip : rig.clips)
                model.clips.push_back(clip.name);
        }

        const auto default_material = static_cast<i32>(model.materials.size());
        model.materials.push_back(resources.default_material());
        for (ModelNode& node : model.nodes)
            for (ModelPrimitive& primitive : node.primitives)
                if (primitive.material < 0)
                    primitive.material = default_material;
        return model;
    }

    Result<ImportedModel, AssetError> import_gltf(ResourceManager& resources, const std::filesystem::path& path,
                                                  const std::string& asset_name) {
        const auto textures = resources.texture_store();
        return parse_gltf(path, asset_name, &textures).transform([&resources](const RawModel& raw) {
            return upload_gltf(resources, raw);
        });
    }
} // namespace star::resources
