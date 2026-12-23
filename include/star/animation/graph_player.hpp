#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "star/core/types.hpp"
#include "star/math/math.hpp"
#include "star/resources/animation/animation_graph.hpp"
#include "star/resources/rig/rig.hpp"

namespace star::animation {
    class PoseNode;

    struct ParameterValue {
        resources::GraphParameter::Kind kind{resources::GraphParameter::Kind::Number};
        f32 number{0.0f};
        f32 shown_number{0.0f};
        f32 smoothing{0.0f};
        f32 trigger_left{0.0f};
        bool is_on{false};
        Vector3 point;
        Vector3 shown_point;

        void fire();
    };

    struct PoseSample {
        std::vector<resources::JointPose> joints;
        std::vector<f32> morphs;
        Vector3 travel;
        f32 presence{1.0f};
    };

    struct LivePart {
        f32 weight{0.0f};
        f32 phase{0.0f};
    };

    struct ClipShelf {
        std::vector<const resources::Clip*> clips;
        std::vector<std::unique_ptr<resources::Clip>> borrowed;

        void borrow(const resources::Rig& from, const resources::Rig& rig);
        [[nodiscard]] const resources::Clip* find(std::string_view name) const;
    };

    class GraphPlayer {
      public:
        GraphPlayer(const resources::AnimationGraph& graph, const resources::Rig& rig,
                    std::shared_ptr<const ClipShelf> clips);
        ~GraphPlayer();

        GraphPlayer(const GraphPlayer&) = delete;
        GraphPlayer& operator=(const GraphPlayer&) = delete;

        void carry_on_from(const GraphPlayer& before);
        void update(const resources::Rig& rig, const Matrix4& place, f32 delta_time);

        [[nodiscard]] ParameterValue* parameter(std::string_view name);
        [[nodiscard]] ParameterValue* parameter(std::string_view name, resources::GraphParameter::Kind kind);

        [[nodiscard]] const std::vector<std::string>& parameter_names() const noexcept {
            return m_names;
        }

        [[nodiscard]] const PoseSample& sample() const noexcept {
            return m_sample;
        }

        [[nodiscard]] std::string state() const;
        [[nodiscard]] std::vector<std::string> take_events();
        [[nodiscard]] LivePart live(u64 path) const;

        [[nodiscard]] static u64 path_of(u64 parent, u32 id);

      private:
        std::vector<std::string> m_names;
        std::vector<ParameterValue> m_values;
        std::shared_ptr<const ClipShelf> m_clips;
        std::unordered_map<u64, PoseNode*> m_nodes;
        std::unique_ptr<PoseNode> m_root;
        std::unordered_map<u64, LivePart> m_live;
        std::vector<std::string> m_events;
        PoseSample m_sample;
        bool m_has_started{false};
    };
} // namespace star::animation
