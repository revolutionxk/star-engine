#include "star/network/transport.hpp"

#include <deque>
#include <mutex>
#include <unordered_map>
#include <utility>

#include <enet/enet.h>

namespace star::network {
    constexpr enet_uint8 CHANNELS = 2;
    constexpr enet_uint32 FEWEST_TRIES = 16;
    constexpr enet_uint32 SHORTEST_SILENCE = 8000;
    constexpr enet_uint32 LONGEST_SILENCE = 20000;
    constexpr int INCOMING_BUFFER = 1 << 20;

    std::string_view describe(const NetworkError error) {
        switch (error) {
            case NetworkError::PortTaken:
                return "another program is using this port";
            case NetworkError::AddressUnknown:
                return "the address was not found";
            case NetworkError::Unavailable:
            default:
                return "this machine has no network";
        }
    }

    static bool is_ready() {
        static const bool started = enet_initialize() == 0;
        return started;
    }

    struct Transport::Impl {
        ENetHost* host{nullptr};
        std::unordered_map<u32, ENetPeer*> peers;
        std::deque<NetworkEvent> events;
        u32 next_peer{1};

        [[nodiscard]] ENetPeer* find(const u32 peer) const {
            const auto known = peers.find(peer);
            return known != peers.end() ? known->second : nullptr;
        }

        static u32 number_of(const ENetPeer* peer) {
            return static_cast<u32>(reinterpret_cast<std::uintptr_t>(peer->data));
        }

        void receive(const ENetEvent& event) {
            switch (event.type) {
                case ENET_EVENT_TYPE_CONNECT: {
                    const u32 number = next_peer++;
                    event.peer->data = reinterpret_cast<void*>(static_cast<std::uintptr_t>(number));
                    enet_peer_timeout(event.peer, FEWEST_TRIES, SHORTEST_SILENCE, LONGEST_SILENCE);
                    peers.emplace(number, event.peer);
                    events.push_back({.kind = NetworkEvent::Kind::Joined, .peer = number, .data = {}});
                    break;
                }
                case ENET_EVENT_TYPE_DISCONNECT: {
                    const u32 number = number_of(event.peer);
                    event.peer->data = nullptr;
                    peers.erase(number);
                    events.push_back({.kind = NetworkEvent::Kind::Left, .peer = number, .data = {}});
                    break;
                }
                case ENET_EVENT_TYPE_RECEIVE:
                    events.push_back({.kind = NetworkEvent::Kind::Message,
                                      .peer = number_of(event.peer),
                                      .data = {event.packet->data, event.packet->data + event.packet->dataLength}});
                    enet_packet_destroy(event.packet);
                    break;
                case ENET_EVENT_TYPE_NONE:
                    break;
            }
        }
    };

    Transport::Transport() : m_impl(std::make_unique<Impl>()) {}

    Transport::~Transport() {
        leave();
    }

    Result<void, NetworkError> Transport::host(const u16 port, const u32 most_peers) {
        leave();
        if (!is_ready())
            return fail(NetworkError::Unavailable);
        const ENetAddress address{ENET_HOST_ANY, port};
        m_impl->host = enet_host_create(&address, most_peers, CHANNELS, 0, 0);
        if (!m_impl->host)
            return fail(NetworkError::PortTaken, std::to_string(port));
        enet_socket_set_option(m_impl->host->socket, ENET_SOCKOPT_RCVBUF, INCOMING_BUFFER);
        return {};
    }

    Result<void, NetworkError> Transport::join(const std::string& address, const u16 port) {
        leave();
        if (!is_ready())
            return fail(NetworkError::Unavailable);
        ENetAddress place{ENET_HOST_ANY, port};
        if (enet_address_set_host(&place, address.c_str()) != 0)
            return fail(NetworkError::AddressUnknown, address);
        m_impl->host = enet_host_create(nullptr, 1, CHANNELS, 0, 0);
        if (!m_impl->host || !enet_host_connect(m_impl->host, &place, CHANNELS, 0)) {
            leave();
            return fail(NetworkError::Unavailable);
        }
        return {};
    }

    void Transport::leave() {
        m_impl->events.clear();
        for (const auto& [number, peer] : std::exchange(m_impl->peers, {}))
            enet_peer_disconnect_now(peer, 0);
        if (auto* host = std::exchange(m_impl->host, nullptr))
            enet_host_destroy(host);
    }

    void Transport::update() {
        ENetEvent event;
        while (m_impl->host && enet_host_service(m_impl->host, &event, 0) > 0)
            m_impl->receive(event);
    }

    void Transport::flush() const {
        if (m_impl->host)
            enet_host_flush(m_impl->host);
    }

    void Transport::send(const u32 peer, const std::span<const u8> data, const Delivery delivery) const {
        auto* target = m_impl->find(peer);
        if (!target)
            return;
        const bool is_reliable = delivery == Delivery::Reliable;
        auto* packet = enet_packet_create(data.data(), data.size(), is_reliable ? ENET_PACKET_FLAG_RELIABLE : 0);
        if (packet && enet_peer_send(target, is_reliable ? 0 : 1, packet) != 0)
            enet_packet_destroy(packet);
    }

    std::optional<NetworkEvent> Transport::next_event() {
        if (m_impl->events.empty())
            return std::nullopt;
        auto event = std::move(m_impl->events.front());
        m_impl->events.pop_front();
        return event;
    }

    bool Transport::is_open() const noexcept {
        return m_impl->host != nullptr;
    }

    u32 Transport::round_trip_of(const u32 peer) const {
        const auto* target = m_impl->find(peer);
        return target ? target->roundTripTime : 0;
    }
} // namespace star::network
