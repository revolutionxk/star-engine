#pragma once

#include <unordered_map>

#include "star/core/types.hpp"
#include "star/math/matrix.hpp"

namespace star::rendering {
    class MotionHistory {
      public:
        void advance() {
            m_previous.swap(m_current);
            m_current.clear();
        }

        const Matrix4& track(const u64 entity_id, const Matrix4& model) {
            m_current[entity_id] = model;
            const auto it = m_previous.find(entity_id);
            return it != m_previous.end() ? it->second : model;
        }

      private:
        std::unordered_map<u64, Matrix4> m_previous;
        std::unordered_map<u64, Matrix4> m_current;
    };
} // namespace star::rendering
