#pragma once

#include <algorithm>
#include <functional>
#include <vector>

#include "star/core/types.hpp"

namespace star {
    struct EventListenerHandle {
        u32 id = 0;

        [[nodiscard]] bool is_valid() const noexcept {
            return id != 0;
        }
    };

    template<typename Signature>
    class ListenerList {
      public:
        using Handler = std::function<Signature>;

        void remove(const EventListenerHandle handle) {
            std::erase_if(m_entries, [handle](const Entry& entry) { return entry.handle.id == handle.id; });
        }

        [[nodiscard]] bool empty() const noexcept {
            return m_entries.empty();
        }

      protected:
        struct Entry {
            EventListenerHandle handle;
            i32 priority{};
            Handler handler;
        };

        EventListenerHandle insert(typename std::vector<Entry>::const_iterator place, Handler handler,
                                   const i32 priority) {
            const EventListenerHandle handle{++m_next_id};
            m_entries.insert(place, {handle, priority, std::move(handler)});
            return handle;
        }

        std::vector<Entry> m_entries;

      private:
        u32 m_next_id{0};
    };

    template<typename Event>
    class EventDispatcher : public ListenerList<bool(const Event&)> {
        using List = ListenerList<bool(const Event&)>;

      public:
        EventListenerHandle add(typename List::Handler handler, const i32 priority = 0) {
            const auto place = std::ranges::find_if(
                this->m_entries, [priority](const auto& entry) { return entry.priority <= priority; });
            return this->insert(place, std::move(handler), priority);
        }

        bool dispatch(const Event& event) const {
            return std::ranges::any_of(this->m_entries, [&event](const auto& entry) { return entry.handler(event); });
        }
    };

    template<typename Event>
    class VoidEventDispatcher : public ListenerList<void(const Event&)> {
        using List = ListenerList<void(const Event&)>;

      public:
        EventListenerHandle add(typename List::Handler handler) {
            return this->insert(this->m_entries.end(), std::move(handler), 0);
        }

        void dispatch(const Event& event) const {
            for (const auto& entry : this->m_entries)
                entry.handler(event);
        }
    };
} // namespace star
