#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <tuple>
#include <utility>

#include "star/core/event_dispatcher.hpp"

namespace star::editor {
    struct SceneLoaded {};

    struct PlayStarted {};

    struct PlayStopped {};

    struct GraphOpened {
        std::string asset;
    };

    struct ModelOffered {
        std::filesystem::path file;
    };

    struct AssetAdded {
        std::string asset;
    };

    struct AssetMoved {};

    struct AssetShown {
        std::string asset;
    };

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
        std::tuple<VoidEventDispatcher<SceneLoaded>, VoidEventDispatcher<PlayStarted>, VoidEventDispatcher<PlayStopped>,
                   VoidEventDispatcher<GraphOpened>, VoidEventDispatcher<ModelOffered>, VoidEventDispatcher<AssetAdded>,
                   VoidEventDispatcher<AssetMoved>, VoidEventDispatcher<AssetShown>>
            m_dispatchers;
    };
} // namespace star::editor
