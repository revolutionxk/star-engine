#include "gltf_rig.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <span>
#include <unordered_set>

namespace star::resources {
    constexpr f32 LEAST_FRAME_RATE = 30.0f;
    constexpr f32 MOST_FRAME_RATE = 120.0f;
    constexpr f32 SAME = 1e-5f;
    constexpr std::size_t INFLUENCES = 4;

    struct Influence {
        u32 joint{0};
        f32 weight{0.0f};
    };

    static std::string unique_name(const std::string& wanted, std::unordered_set<std::string>& used) {
        std::string name = wanted;
        for (int number = 2; !used.insert(name).second; ++number)
            name = wanted + " " + std::to_string(number);
        return name;
    }

    static bool is_same(const f32 a, const f32 b) {
        return std::abs(a - b) < SAME;
    }

    static bool is_same(const Vector3& a, const Vector3& b) {
        return (a - b).length_squared() < SAME * SAME;
    }

    static bool is_same(const Quaternion& a, const Quaternion& b) {
        return std::abs(a.dot(b)) > 1.0f - SAME * SAME;
    }

    template<typename T>
    static void drop_repeated(std::vector<T>& frames) {
        if (std::ranges::all_of(frames, [&](const T& frame) { return is_same(frame, frames.front()); }))
            frames.resize(std::min<std::size_t>(frames.size(), 1));
    }

    class Curve {
      public:
        explicit Curve(const cgltf_animation_sampler& sampler, const std::size_t offset = 0,
                       const std::size_t stride = 1)
            : m_values(*sampler.output), m_interpolation(sampler.interpolation), m_offset(offset), m_stride(stride),
              m_times(sampler.input->count) {
            for (cgltf_size i = 0; i < m_times.size(); ++i)
                cgltf_accessor_read_float(sampler.input, i, &m_times[i], 1);
        }

        [[nodiscard]] const std::vector<f32>& times() const noexcept {
            return m_times;
        }

        [[nodiscard]] Vector4 at(const f32 time) const {
            const auto after = static_cast<std::size_t>(std::ranges::upper_bound(m_times, time) - m_times.begin());
            if (after == 0)
                return key(0);
            if (after == m_times.size())
                return key(after - 1);

            const std::size_t before = after - 1;
            const f32 length = m_times[after] - m_times[before];
            const f32 amount = length > 0.0f ? (time - m_times[before]) / length : 0.0f;
            const Vector4 a = key(before);
            Vector4 b = key(after);
            switch (m_interpolation) {
                case cgltf_interpolation_type_step:
                    return a;
                case cgltf_interpolation_type_cubic_spline: {
                    const f32 t2 = amount * amount;
                    const f32 t3 = t2 * amount;
                    return a * (2.0f * t3 - 3.0f * t2 + 1.0f) +
                           tangent(before, 2) * (length * (t3 - 2.0f * t2 + amount)) + b * (3.0f * t2 - 2.0f * t3) +
                           tangent(after, 0) * (length * (t3 - t2));
                }
                default:
                    break;
            }
            if (m_values.type != cgltf_type_vec4)
                return a + (b - a) * amount;
            const Quaternion mixed = Quaternion{a.x, a.y, a.z, a.w}.slerp({b.x, b.y, b.z, b.w}, amount);
            return {mixed.x, mixed.y, mixed.z, mixed.w};
        }

      private:
        [[nodiscard]] Vector4 value(const std::size_t index) const {
            f32 v[4]{};
            cgltf_accessor_read_float(&m_values, index * m_stride + m_offset, v, cgltf_num_components(m_values.type));
            return {v[0], v[1], v[2], v[3]};
        }

        [[nodiscard]] Vector4 key(const std::size_t index) const {
            return m_interpolation == cgltf_interpolation_type_cubic_spline ? tangent(index, 1) : value(index);
        }

        [[nodiscard]] Vector4 tangent(const std::size_t index, const std::size_t part) const {
            return value(index * 3 + part);
        }

        const cgltf_accessor& m_values;
        cgltf_interpolation_type m_interpolation;
        std::size_t m_offset;
        std::size_t m_stride;
        std::vector<f32> m_times;
    };

    static f32 frame_rate_of(const std::span<const Curve> curves) {
        f32 step = std::numeric_limits<f32>::infinity();
        for (const auto& curve : curves)
            for (std::size_t i = 1; i < curve.times().size(); ++i)
                if (const f32 gap = curve.times()[i] - curve.times()[i - 1]; gap > 1e-4f)
                    step = std::min(step, gap);
        const f32 keys = 1.0f / step;
        if (keys <= 0.0f)
            return LEAST_FRAME_RATE;
        return std::min(keys * std::ceil(LEAST_FRAME_RATE / keys - 0.01f), MOST_FRAME_RATE);
    }

    JointPose pose_of(const cgltf_node& node) {
        if (node.has_matrix) {
            Matrix4 matrix;
            std::ranges::copy(node.matrix, matrix.m);
            return matrix.decompose();
        }
        JointPose pose{{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}, {1.0f, 1.0f, 1.0f}};
        if (node.has_translation)
            pose.position = {node.translation[0], node.translation[1], node.translation[2]};
        if (node.has_rotation)
            pose.rotation = {node.rotation[0], node.rotation[1], node.rotation[2], node.rotation[3]};
        if (node.has_scale)
            pose.scale = {node.scale[0], node.scale[1], node.scale[2]};
        return pose;
    }

    RigReader::RigReader(const cgltf_data& data)
        : m_data(data), m_is_included(data.nodes_count, false), m_joint_of_node(data.nodes_count, -1) {
        std::unordered_set<std::string> used;
        for (cgltf_size i = 0; i < data.nodes_count; ++i) {
            const char* name = data.nodes[i].name;
            m_names.push_back(unique_name(name && *name ? name : "node_" + std::to_string(i), used));
        }
        for (const auto& skin : std::span{data.skins, data.skins_count})
            for (const auto* joint : std::span{skin.joints, skin.joints_count})
                include(joint);
        for (const auto& animation : std::span{data.animations, data.animations_count})
            for (const auto& channel : std::span{animation.channels, animation.channels_count})
                include(channel.target_node);
        for (const auto& node : std::span{data.nodes, data.nodes_count})
            if (!node.parent && has(node))
                add_joint(node, -1);
        for (const auto& mesh : std::span{data.meshes, data.meshes_count})
            add_morphs(mesh);
    }

    static std::size_t morph_count(const cgltf_mesh& mesh) {
        return mesh.primitives_count > 0 ? mesh.primitives[0].targets_count : 0;
    }

    static std::string morph_name(const cgltf_mesh& mesh, const std::size_t index) {
        if (index < mesh.target_names_count && mesh.target_names[index] && *mesh.target_names[index])
            return mesh.target_names[index];
        return std::string{mesh.name && *mesh.name ? mesh.name : "Morph"} + " " + std::to_string(index + 1);
    }

    static f32 rest_weight(const cgltf_mesh& mesh, const std::size_t index) {
        return index < mesh.weights_count ? mesh.weights[index] : 0.0f;
    }

    void RigReader::add_morphs(const cgltf_mesh& mesh) {
        for (std::size_t i = 0; i < morph_count(mesh); ++i)
            if (auto name = morph_name(mesh, i); !std::ranges::contains(m_morphs, name, &RigMorph::name))
                m_morphs.push_back({std::move(name), rest_weight(mesh, i)});
    }

    std::vector<Morph> read_morphs(const cgltf_mesh& mesh, const cgltf_primitive& primitive) {
        constexpr f32 SMALLEST_MOVE = 1e-6f;
        std::vector<Morph> morphs;
        for (std::size_t i = 0; i < primitive.targets_count; ++i) {
            const cgltf_accessor* positions = nullptr;
            const cgltf_accessor* normals = nullptr;
            const auto& target = primitive.targets[i];
            for (const auto& attribute : std::span{target.attributes, target.attributes_count}) {
                if (attribute.type == cgltf_attribute_type_position)
                    positions = attribute.data;
                else if (attribute.type == cgltf_attribute_type_normal)
                    normals = attribute.data;
            }
            auto& morph = morphs.emplace_back(Morph{.name = morph_name(mesh, i), .weight = rest_weight(mesh, i)});
            for (cgltf_size vertex = 0; positions && vertex < positions->count; ++vertex) {
                f32 position[3]{};
                f32 normal[3]{};
                cgltf_accessor_read_float(positions, vertex, position, 3);
                if (normals)
                    cgltf_accessor_read_float(normals, vertex, normal, 3);
                const MovedVertex moved{static_cast<u32>(vertex),
                                        {position[0], position[1], position[2]},
                                        {normal[0], normal[1], normal[2]}};
                if (moved.position.length_squared() + moved.normal.length_squared() > SMALLEST_MOVE * SMALLEST_MOVE)
                    morph.moved.push_back(moved);
            }
        }
        return morphs;
    }

    std::size_t RigReader::index_of(const cgltf_node& node) const {
        return static_cast<std::size_t>(&node - m_data.nodes);
    }

    const std::string& RigReader::name_of(const cgltf_node& node) const {
        return m_names[index_of(node)];
    }

    bool RigReader::has(const cgltf_node& node) const {
        return m_is_included[index_of(node)];
    }

    void RigReader::include(const cgltf_node* node) {
        for (; node && !m_is_included[index_of(*node)]; node = node->parent)
            m_is_included[index_of(*node)] = true;
    }

    void RigReader::add_joint(const cgltf_node& node, const i32 parent) {
        const auto place = static_cast<i32>(m_joints.size());
        m_joint_of_node[index_of(node)] = place;
        m_joints.push_back({name_of(node), parent, pose_of(node)});
        for (const auto* child : std::span{node.children, node.children_count})
            if (has(*child))
                add_joint(*child, place);
    }

    std::optional<Rig> RigReader::read() const {
        if (m_joints.empty())
            return std::nullopt;
        Rig rig{.joints = m_joints, .morphs = m_morphs};
        std::unordered_set<std::string> used;
        for (cgltf_size i = 0; i < m_data.animations_count; ++i) {
            const auto& animation = m_data.animations[i];
            const std::string name =
                animation.name && *animation.name ? animation.name : "Clip " + std::to_string(i + 1);
            rig.clips.push_back(read_clip(animation, unique_name(name, used)));
        }
        return rig;
    }

    Clip RigReader::read_clip(const cgltf_animation& animation, const std::string& name) const {
        struct Channel {
            const cgltf_animation_channel* source{nullptr};
            std::size_t morph{0};
        };

        std::vector<Curve> curves;
        std::vector<Channel> channels;
        Clip clip{.name = name};
        for (const auto& channel : std::span{animation.channels, animation.channels_count}) {
            if (!channel.target_node || !channel.sampler->input || !channel.sampler->output ||
                channel.sampler->input->count == 0)
                continue;
            if (channel.target_path != cgltf_animation_path_type_weights) {
                channels.push_back({&channel});
                curves.emplace_back(*channel.sampler);
            } else if (const auto* mesh = channel.target_node->mesh) {
                for (std::size_t morph = 0; morph < morph_count(*mesh); ++morph) {
                    channels.push_back({&channel, morph});
                    curves.emplace_back(*channel.sampler, morph, morph_count(*mesh));
                }
            }
            if (!curves.empty())
                clip.seconds = std::max(clip.seconds, curves.back().times().back());
        }

        const f32 rate = frame_rate_of(curves);
        clip.frame_count = std::max(static_cast<u32>(std::lround(clip.seconds * rate)), 1u) + 1;
        std::vector<i32> track_of(m_joints.size(), -1);
        const auto time_of = [&clip](const u32 frame) {
            return clip.seconds * static_cast<f32>(frame) / static_cast<f32>(clip.frame_count - 1);
        };
        for (std::size_t i = 0; i < channels.size(); ++i) {
            const auto& [channel, morph] = channels[i];
            if (channel->target_path == cgltf_animation_path_type_weights) {
                const auto wanted = morph_name(*channel->target_node->mesh, morph);
                const auto place = std::ranges::find(m_morphs, wanted, &RigMorph::name) - m_morphs.begin();
                auto& track = clip.morph_tracks.emplace_back(MorphTrack{.morph = static_cast<u32>(place)});
                for (u32 frame = 0; frame < clip.frame_count; ++frame)
                    track.weights.push_back(curves[i].at(time_of(frame)).x);
                drop_repeated(track.weights);
                continue;
            }
            const auto joint = static_cast<u32>(m_joint_of_node[index_of(*channel->target_node)]);
            if (track_of[joint] < 0) {
                track_of[joint] = static_cast<i32>(clip.tracks.size());
                clip.tracks.push_back({.joint = joint});
            }
            auto& track = clip.tracks[static_cast<std::size_t>(track_of[joint])];
            for (u32 frame = 0; frame < clip.frame_count; ++frame) {
                const Vector4 value = curves[i].at(time_of(frame));
                switch (channel->target_path) {
                    case cgltf_animation_path_type_translation:
                        track.positions.emplace_back(value.x, value.y, value.z);
                        break;
                    case cgltf_animation_path_type_scale:
                        track.scales.emplace_back(value.x, value.y, value.z);
                        break;
                    default:
                        track.rotations.push_back(Quaternion{value.x, value.y, value.z, value.w}.normalized());
                        break;
                }
            }
        }
        for (auto& track : clip.tracks) {
            drop_repeated(track.positions);
            drop_repeated(track.rotations);
            drop_repeated(track.scales);
        }
        return clip;
    }

    static std::array<Influence, INFLUENCES> strongest(std::vector<Influence>& all) {
        std::ranges::sort(all, std::ranges::greater{}, &Influence::weight);
        std::array<Influence, INFLUENCES> kept{};
        std::copy_n(all.begin(), std::min(all.size(), INFLUENCES), kept.begin());
        f32 total = 0.0f;
        for (const auto& influence : kept)
            total += influence.weight;
        if (total <= 0.0f)
            return {{{all.empty() ? 0u : all.front().joint, 1.0f}}};
        for (auto& influence : kept)
            influence.weight /= total;
        return kept;
    }

    static graphics::SkinVertex packed(const std::array<Influence, INFLUENCES>& influences) {
        graphics::SkinVertex vertex;
        i32 left = 255;
        for (std::size_t i = 0; i < INFLUENCES; ++i) {
            const i32 weight = std::min(static_cast<i32>(std::lround(influences[i].weight * 255.0f)), left);
            left -= weight;
            vertex.joints[i] = static_cast<i16>(influences[i].joint);
            vertex.weights[i] = static_cast<u8>(weight);
        }
        vertex.weights[0] = static_cast<u8>(vertex.weights[0] + left);
        return vertex;
    }

    Skin RigReader::read_skin(const cgltf_primitive& primitive, const cgltf_skin& skin) const {
        struct Set {
            const cgltf_accessor* joints{nullptr};
            const cgltf_accessor* weights{nullptr};
        };

        std::array<Set, 2> sets;
        const cgltf_accessor* positions = nullptr;
        for (const auto& attribute : std::span{primitive.attributes, primitive.attributes_count}) {
            const auto index = static_cast<std::size_t>(attribute.index);
            if (attribute.type == cgltf_attribute_type_position)
                positions = attribute.data;
            else if (attribute.type == cgltf_attribute_type_joints && index < sets.size())
                sets[index].joints = attribute.data;
            else if (attribute.type == cgltf_attribute_type_weights && index < sets.size())
                sets[index].weights = attribute.data;
        }
        if (!positions || !sets[0].joints || !sets[0].weights || skin.joints_count > 32767)
            return {};

        Skin result;
        for (cgltf_size i = 0; i < skin.joints_count; ++i) {
            result.joints.push_back(name_of(*skin.joints[i]));
            auto& bind = result.inverse_binds.emplace_back();
            if (skin.inverse_bind_matrices)
                cgltf_accessor_read_float(skin.inverse_bind_matrices, i, bind.m, 16);
        }

        result.bounds.resize(skin.joints_count);
        std::vector<Influence> influences;
        for (cgltf_size i = 0; i < positions->count; ++i) {
            influences.clear();
            for (const auto& [joints, weights] : sets) {
                if (!joints || !weights)
                    continue;
                std::array<cgltf_uint, 4> joint{};
                std::array<f32, 4> weight{};
                cgltf_accessor_read_uint(joints, i, joint.data(), 4);
                cgltf_accessor_read_float(weights, i, weight.data(), 4);
                for (std::size_t k = 0; k < 4; ++k)
                    if (weight[k] > 0.0f && joint[k] < skin.joints_count)
                        influences.push_back({joint[k], weight[k]});
            }

            f32 place[3]{};
            cgltf_accessor_read_float(positions, i, place, 3);
            const auto kept = strongest(influences);
            for (const auto& [joint, weight] : kept)
                if (weight > 0.0f)
                    result.bounds[joint].expand(
                        result.inverse_binds[joint].transform_point({place[0], place[1], place[2]}));
            result.vertices.push_back(packed(kept));
        }
        return result;
    }
} // namespace star::resources
