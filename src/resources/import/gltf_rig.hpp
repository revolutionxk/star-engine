#pragma once

#include <optional>
#include <string>
#include <vector>

#include <cgltf.h>

#include "star/resources/mesh/morph.hpp"
#include "star/resources/mesh/skin.hpp"
#include "star/resources/rig/rig.hpp"

namespace star::resources {
    class RigReader {
      public:
        explicit RigReader(const cgltf_data& data);

        [[nodiscard]] bool has(const cgltf_node& node) const;
        [[nodiscard]] const std::string& name_of(const cgltf_node& node) const;
        [[nodiscard]] std::optional<Rig> read() const;
        [[nodiscard]] Skin read_skin(const cgltf_primitive& primitive, const cgltf_skin& skin) const;

      private:
        void include(const cgltf_node* node);
        void add_joint(const cgltf_node& node, i32 parent);
        void add_morphs(const cgltf_mesh& mesh);
        [[nodiscard]] Clip read_clip(const cgltf_animation& animation, const std::string& name) const;
        [[nodiscard]] std::size_t index_of(const cgltf_node& node) const;

        const cgltf_data& m_data;
        std::vector<std::string> m_names;
        std::vector<bool> m_is_included;
        std::vector<i32> m_joint_of_node;
        std::vector<Joint> m_joints;
        std::vector<RigMorph> m_morphs;
    };

    [[nodiscard]] JointPose pose_of(const cgltf_node& node);
    [[nodiscard]] std::vector<Morph> read_morphs(const cgltf_mesh& mesh, const cgltf_primitive& primitive);
} // namespace star::resources
