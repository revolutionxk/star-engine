#pragma once

#include <functional>
#include <utility>

#include "star/ecs/entity.hpp"

namespace star::editor {
    class EntityRequest {
      public:
        using Take = std::function<void(const ecs::Entity&)>;

        void ask(const void* asker, Take take) {
            m_asker = asker;
            m_take = std::move(take);
        }

        void answer(const ecs::Entity& entity) {
            m_asker = nullptr;
            if (const auto take = std::exchange(m_take, {}))
                take(entity);
        }

        void cancel() {
            m_asker = nullptr;
            m_take = {};
        }

        [[nodiscard]] bool is_open() const {
            return static_cast<bool>(m_take);
        }

        [[nodiscard]] bool is_from(const void* asker) const {
            return is_open() && m_asker == asker;
        }

      private:
        const void* m_asker{nullptr};
        Take m_take;
    };
} // namespace star::editor
