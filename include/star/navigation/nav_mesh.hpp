#pragma once

#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "star/core/types.hpp"
#include "star/math/math.hpp"

namespace star::navigation {
    struct NavMeshSettings {
        AABB bounds;
        f32 radius{0.3f};
        f32 height{1.8f};
        f32 step_height{0.3f};
        f32 max_slope{45.0f};
    };

    struct AgentSettings {
        f32 radius{0.3f};
        f32 height{1.8f};
        f32 speed{3.5f};
        f32 acceleration{12.0f};
        bool avoids_others{true};

        [[nodiscard]] bool operator==(const AgentSettings&) const = default;
    };

    struct AgentState {
        Vector3 position;
        Vector3 velocity;
        bool is_lost{false};
    };

    struct NavSurface {
        std::vector<Vector3> triangles;
        std::vector<std::pair<Vector3, Vector3>> borders;
    };

    using AgentHandle = i32;
    inline constexpr AgentHandle NO_AGENT = -1;

    class TileData {
      public:
        TileData() = default;

        TileData(u8* bytes, int size) noexcept : m_bytes(bytes), m_size(size) {}

        ~TileData();

        TileData(TileData&& other) noexcept
            : m_bytes(std::exchange(other.m_bytes, nullptr)), m_size(std::exchange(other.m_size, 0)) {}

        TileData& operator=(TileData&& other) noexcept {
            std::swap(m_bytes, other.m_bytes);
            std::swap(m_size, other.m_size);
            return *this;
        }

        [[nodiscard]] int size() const noexcept {
            return m_size;
        }

        [[nodiscard]] u8* release() noexcept {
            return std::exchange(m_bytes, nullptr);
        }

        [[nodiscard]] bool is_empty() const noexcept {
            return m_bytes == nullptr;
        }

      private:
        u8* m_bytes{nullptr};
        int m_size{0};
    };

    class NavMesh {
      public:
        explicit NavMesh(const NavMeshSettings& settings);
        ~NavMesh();

        NavMesh(const NavMesh&) = delete;
        NavMesh& operator=(const NavMesh&) = delete;

        [[nodiscard]] std::size_t tile_count() const noexcept;
        [[nodiscard]] AABB tile_bounds(std::size_t tile) const;
        [[nodiscard]] std::vector<std::size_t> tiles_touching(const AABB& box) const;
        [[nodiscard]] TileData cook_tile(std::size_t tile, std::span<const Vector3> corners) const;
        void set_tile(std::size_t tile, TileData data);

        [[nodiscard]] bool contains(const Vector3& place) const noexcept;
        [[nodiscard]] std::optional<Vector3> closest(const Vector3& place, f32 reach) const;
        [[nodiscard]] std::optional<Vector3> random_around(const Vector3& center, f32 radius) const;
        [[nodiscard]] std::vector<Vector3> find_path(const Vector3& from, const Vector3& to) const;
        void add_to(NavSurface& surface) const;

        [[nodiscard]] AgentHandle add_agent(const Vector3& position, const AgentSettings& settings);
        void remove_agent(AgentHandle agent);
        void change_agent(AgentHandle agent, const AgentSettings& settings);
        void place_agent(AgentHandle agent, const Vector3& position);
        [[nodiscard]] bool send_agent(AgentHandle agent, const Vector3& target);
        void stop_agent(AgentHandle agent);
        [[nodiscard]] AgentState agent(AgentHandle agent) const;
        void update_agents(f32 dt);

      private:
        struct Impl;
        std::unique_ptr<Impl> m_impl;
    };
} // namespace star::navigation
