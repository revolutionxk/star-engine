#pragma once

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "star/core/result.hpp"
#include "star/core/types.hpp"

namespace star::network {
    enum class NetworkError : u8 {
        Unavailable,
        PortTaken,
        AddressUnknown
    };

    [[nodiscard]] std::string_view describe(NetworkError error);

    enum class Delivery : u8 {
        Reliable,
        Quick
    };

    struct NetworkEvent {
        enum class Kind : u8 {
            Joined = 1,
            Left,
            Message
        };

        Kind kind{Kind::Message};
        u32 peer{0};
        std::vector<u8> data;
    };

    class Transport {
      public:
        Transport();
        ~Transport();

        Transport(const Transport&) = delete;
        Transport& operator=(const Transport&) = delete;

        [[nodiscard]] Result<void, NetworkError> host(u16 port, u32 most_peers);
        [[nodiscard]] Result<void, NetworkError> join(const std::string& address, u16 port);
        void leave();

        void update();
        void flush() const;
        void send(u32 peer, std::span<const u8> data, Delivery delivery) const;
        [[nodiscard]] std::optional<NetworkEvent> next_event();

        [[nodiscard]] bool is_open() const noexcept;
        [[nodiscard]] u32 round_trip_of(u32 peer) const;

      private:
        struct Impl;
        std::unique_ptr<Impl> m_impl;
    };
} // namespace star::network
