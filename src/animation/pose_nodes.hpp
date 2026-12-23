#pragma once

#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "star/animation/graph_player.hpp"

namespace star::animation {
    struct PoseFrame {
        const resources::Rig& rig;
        std::vector<ParameterValue>& values;
        Matrix4 to_model;
        std::vector<std::string>& events;
        std::unordered_map<u64, LivePart>& live;

        [[nodiscard]] f32 number(i32 parameter, f32 otherwise = 1.0f) const;
    };

    struct PoseStep {
        f32 dt{0.0f};
        f32 weight{1.0f};
        std::optional<f32> phase;
    };

    class PoseNode {
      public:
        explicit PoseNode(const u64 path) : m_path(path) {}

        virtual ~PoseNode() = default;

        PoseNode(const PoseNode&) = delete;
        PoseNode& operator=(const PoseNode&) = delete;

        virtual void start(const PoseFrame& frame, f32 phase) = 0;
        virtual void advance(PoseFrame& frame, const PoseStep& step) = 0;
        virtual void write(const PoseFrame& frame, PoseSample& out) const = 0;
        virtual void take_over(const PoseNode& before) = 0;

        [[nodiscard]] virtual f32 seconds(const PoseFrame& frame) const = 0;
        [[nodiscard]] virtual f32 seconds_left(const PoseFrame& frame) const = 0;
        [[nodiscard]] virtual f32 phase(const PoseFrame& frame) const = 0;

        [[nodiscard]] virtual std::string state() const {
            return {};
        }

      protected:
        void show(PoseFrame& frame, const f32 weight, const f32 phase) const {
            auto& live = frame.live[m_path];
            live.weight += weight;
            live.phase = phase;
        }

        u64 m_path;
    };

    class PoseNodeMaker {
      public:
        PoseNodeMaker(const resources::AnimationGraph& graph, const resources::Rig& rig, const ClipShelf& clips,
                      std::unordered_map<u64, PoseNode*>& made)
            : m_graph(graph), m_rig(rig), m_clips(clips), m_made(made) {}

        [[nodiscard]] std::unique_ptr<PoseNode> make(const resources::PoseGraph& graph, u32 id, u64 path);

        [[nodiscard]] i32 parameter(const std::string& name) const;
        [[nodiscard]] i32 joint(const std::string& name) const;

        [[nodiscard]] const resources::Clip* clip(const std::string& name) const {
            return m_clips.find(name);
        }

        [[nodiscard]] std::vector<std::pair<f32, std::string>> events_of(const std::string& clip) const;

        [[nodiscard]] const resources::Rig& rig() const noexcept {
            return m_rig;
        }

      private:
        const resources::AnimationGraph& m_graph;
        const resources::Rig& m_rig;
        const ClipShelf& m_clips;
        std::unordered_map<u64, PoseNode*>& m_made;
        std::vector<u32> m_visiting;
    };

    [[nodiscard]] std::unique_ptr<PoseNode> make_clip(u64 path, const resources::ClipNode& node,
                                                      const PoseNodeMaker& maker);
    [[nodiscard]] std::unique_ptr<PoseNode> make_blend(u64 path, const resources::BlendNode& node,
                                                       std::vector<std::unique_ptr<PoseNode>> inputs,
                                                       const PoseNodeMaker& maker);
    [[nodiscard]] std::unique_ptr<PoseNode> make_plane_blend(u64 path, const resources::PlaneBlendNode& node,
                                                             std::vector<std::unique_ptr<PoseNode>> inputs,
                                                             const PoseNodeMaker& maker);
    [[nodiscard]] std::unique_ptr<PoseNode> make_layer(u64 path, const resources::LayerNode& node,
                                                       std::vector<std::unique_ptr<PoseNode>> inputs,
                                                       const PoseNodeMaker& maker);
    [[nodiscard]] std::unique_ptr<PoseNode> make_machine(u64 path, const resources::MachineNode& node,
                                                         std::vector<std::unique_ptr<PoseNode>> states,
                                                         const PoseNodeMaker& maker);
    [[nodiscard]] std::unique_ptr<PoseNode> make_look(u64 path, const resources::LookNode& node,
                                                      std::vector<std::unique_ptr<PoseNode>> inputs,
                                                      const PoseNodeMaker& maker);
    [[nodiscard]] std::unique_ptr<PoseNode> make_reach(u64 path, const resources::ReachNode& node,
                                                       std::vector<std::unique_ptr<PoseNode>> inputs,
                                                       const PoseNodeMaker& maker);

    void rest(const resources::Rig& rig, PoseSample& out);
    void blend_into(PoseSample& out, const PoseSample& other, f32 amount);
} // namespace star::animation
