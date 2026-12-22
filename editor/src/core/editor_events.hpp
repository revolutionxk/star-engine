#pragma once

#include <functional>
#include <tuple>
#include <utility>

#include "star/core/event_dispatcher.hpp"

namespace star::editor {
    struct SceneLoaded {};

    struct PlayStarted {};

    struct PlayStopped {};

    class EditorEvents {
      public:
        template<typename Event>
        void subscribe(std::function<void(const Event&)> handler) {
            std::get<VoidEventDispatcher<Event>>(m_dispatchers).add(std::move(handler));
        }

        template<typename Event>
        void publish(const Event& event) const {
            std::get<VoidEventDispatcher<Event>>(m_dispatchers).dispatch(event);
        }

      private:
        std::tuple<VoidEventDispatcher<SceneLoaded>, VoidEventDispatcher<PlayStarted>, VoidEventDispatcher<PlayStopped>>
            m_dispatchers;
    };
} // namespace star::editor
