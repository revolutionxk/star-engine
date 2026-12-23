#include "star/navigation/nav_mesh.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <random>

#include <DetourAlloc.h>
#include <DetourCommon.h>
#include <DetourCrowd.h>
#include <DetourNavMesh.h>
#include <DetourNavMeshBuilder.h>
#include <DetourNavMeshQuery.h>
#include <Recast.h>

namespace star::navigation {
    constexpr int CELLS_PER_TILE = 64;
    constexpr int CORNERS_PER_POLYGON = 6;
    constexpr int MOST_NODES = 4096;
    constexpr int MOST_POLYGONS = 512;
    constexpr int MOST_AGENTS = 256;
    constexpr u32 POLYGON_BITS = 22;
    constexpr u16 WALKABLE = 1;
    constexpr f32 CELLS_PER_RADIUS = 2.0f;
    constexpr f32 SMALLEST_CELL = 0.05f;
    constexpr f32 SEARCH_HEIGHT = 2.0f;

    template<typename T, void (*Free)(T*)>
    using Owned = std::unique_ptr<T, decltype([](T* value) { Free(value); })>;

    TileData::~TileData() {
        dtFree(m_bytes);
    }

    static Vector3 to_vector(const f32* v) {
        return {v[0], v[1], v[2]};
    }

    struct Place {
        dtPolyRef polygon{0};
        std::array<f32, 3> point{};
    };

    struct NavMesh::Impl {
        NavMeshSettings settings;
        f32 cell{0.15f};
        f32 cell_height{0.075f};
        int columns{1};
        int rows{1};
        Owned<dtNavMesh, dtFreeNavMesh> mesh{dtAllocNavMesh()};
        Owned<dtNavMeshQuery, dtFreeNavMeshQuery> query{dtAllocNavMeshQuery()};
        Owned<dtCrowd, dtFreeCrowd> crowd{dtAllocCrowd()};
        dtQueryFilter filter;

        [[nodiscard]] f32 tile_width() const noexcept {
            return cell * static_cast<f32>(CELLS_PER_TILE);
        }

        [[nodiscard]] std::optional<Place> place_near(const Vector3& point, const f32 reach) const {
            const std::array around{reach, std::max(reach, SEARCH_HEIGHT), reach};
            const std::array at{point.x, point.y, point.z};
            Place place;
            query->findNearestPoly(at.data(), around.data(), &filter, &place.polygon, place.point.data());
            return place.polygon != 0 ? std::optional{place} : std::nullopt;
        }

        [[nodiscard]] dtCrowdAgentParams params_of(const AgentSettings& agent) const {
            dtCrowdAgentParams params{};
            params.radius = agent.radius;
            params.height = agent.height;
            params.maxSpeed = agent.speed;
            params.maxAcceleration = agent.acceleration;
            params.collisionQueryRange = agent.radius * 12.0f;
            params.pathOptimizationRange = agent.radius * 30.0f;
            params.separationWeight = 2.0f;
            params.updateFlags = DT_CROWD_ANTICIPATE_TURNS | DT_CROWD_OPTIMIZE_VIS | DT_CROWD_OPTIMIZE_TOPO;
            if (agent.avoids_others)
                params.updateFlags |= DT_CROWD_OBSTACLE_AVOIDANCE | DT_CROWD_SEPARATION;
            params.obstacleAvoidanceType = 3;
            return params;
        }
    };

    NavMesh::NavMesh(const NavMeshSettings& settings) : m_impl(std::make_unique<Impl>()) {
        auto& self = *m_impl;
        self.settings = settings;
        self.cell = std::max(settings.radius / CELLS_PER_RADIUS, SMALLEST_CELL);
        self.cell_height = self.cell * 0.5f;
        const Vector3 size = settings.bounds.max - settings.bounds.min;
        self.columns = std::max(static_cast<int>(std::ceil(size.x / self.tile_width())), 1);
        self.rows = std::max(static_cast<int>(std::ceil(size.z / self.tile_width())), 1);

        dtNavMeshParams params{};
        params.orig[0] = settings.bounds.min.x;
        params.orig[1] = settings.bounds.min.y;
        params.orig[2] = settings.bounds.min.z;
        params.tileWidth = params.tileHeight = self.tile_width();
        params.maxTiles = self.columns * self.rows;
        const u32 tile_bits = std::min(static_cast<u32>(std::bit_width(static_cast<u32>(params.maxTiles - 1))), 14u);
        params.maxPolys = 1 << (POLYGON_BITS - tile_bits);
        self.mesh->init(&params);
        self.query->init(self.mesh.get(), MOST_NODES);
        self.crowd->init(MOST_AGENTS, std::max(settings.radius, 0.6f), self.mesh.get());
        self.filter.setIncludeFlags(WALKABLE);
    }

    NavMesh::~NavMesh() = default;

    std::size_t NavMesh::tile_count() const noexcept {
        return static_cast<std::size_t>(m_impl->columns) * static_cast<std::size_t>(m_impl->rows);
    }

    AABB NavMesh::tile_bounds(const std::size_t tile) const {
        const auto& [settings, cell, cell_height, columns, rows, mesh, query, crowd, filter] = *m_impl;
        const f32 width = m_impl->tile_width();
        const f32 border = (std::ceil(settings.radius / cell) + 3.0f) * cell;
        const auto column = static_cast<f32>(tile % static_cast<std::size_t>(columns));
        const auto row = static_cast<f32>(tile / static_cast<std::size_t>(columns));
        const Vector3 low{settings.bounds.min.x + column * width, settings.bounds.min.y,
                          settings.bounds.min.z + row * width};
        return {{low.x - border, low.y, low.z - border},
                {low.x + width + border, settings.bounds.max.y, low.z + width + border}};
    }

    std::vector<std::size_t> NavMesh::tiles_touching(const AABB& box) const {
        std::vector<std::size_t> touched;
        for (std::size_t tile = 0; tile < tile_count(); ++tile)
            if (tile_bounds(tile).intersects(box))
                touched.push_back(tile);
        return touched;
    }

    TileData NavMesh::cook_tile(const std::size_t tile, const std::span<const Vector3> corners) const {
        const auto& self = *m_impl;
        const auto bounds = tile_bounds(tile);
        const auto triangles = static_cast<int>(corners.size() / 3);
        if (triangles == 0)
            return {};

        rcConfig config{};
        config.cs = self.cell;
        config.ch = self.cell_height;
        config.walkableSlopeAngle = self.settings.max_slope;
        config.walkableHeight = static_cast<int>(std::ceil(self.settings.height / config.ch));
        config.walkableClimb = static_cast<int>(std::ceil(self.settings.step_height / config.ch));
        config.walkableRadius = static_cast<int>(std::ceil(self.settings.radius / config.cs));
        config.maxEdgeLen = static_cast<int>(12.0f / config.cs);
        config.maxSimplificationError = 1.3f;
        config.minRegionArea = 8 * 8;
        config.mergeRegionArea = 20 * 20;
        config.maxVertsPerPoly = CORNERS_PER_POLYGON;
        config.tileSize = CELLS_PER_TILE;
        config.borderSize = config.walkableRadius + 3;
        config.width = config.height = config.tileSize + config.borderSize * 2;
        config.detailSampleDist = config.cs * 6.0f;
        config.detailSampleMaxError = config.ch;
        rcVcopy(config.bmin, &bounds.min.x);
        rcVcopy(config.bmax, &bounds.max.x);

        const auto* vertices = &corners.front().x;
        std::vector<int> indices(corners.size());
        for (std::size_t i = 0; i < indices.size(); ++i)
            indices[i] = static_cast<int>(i);
        std::vector<u8> areas(static_cast<std::size_t>(triangles), RC_NULL_AREA);

        rcContext context{false};
        const Owned<rcHeightfield, rcFreeHeightField> field{rcAllocHeightfield()};
        if (!rcCreateHeightfield(&context, *field, config.width, config.height, config.bmin, config.bmax, config.cs,
                                 config.ch))
            return {};
        const auto count = static_cast<int>(corners.size());
        rcMarkWalkableTriangles(&context, config.walkableSlopeAngle, vertices, count, indices.data(), triangles,
                                areas.data());
        if (!rcRasterizeTriangles(&context, vertices, count, indices.data(), areas.data(), triangles, *field,
                                  config.walkableClimb))
            return {};
        rcFilterLowHangingWalkableObstacles(&context, config.walkableClimb, *field);
        rcFilterLedgeSpans(&context, config.walkableHeight, config.walkableClimb, *field);
        rcFilterWalkableLowHeightSpans(&context, config.walkableHeight, *field);

        const Owned<rcCompactHeightfield, rcFreeCompactHeightfield> compact{rcAllocCompactHeightfield()};
        if (!rcBuildCompactHeightfield(&context, config.walkableHeight, config.walkableClimb, *field, *compact) ||
            !rcErodeWalkableArea(&context, config.walkableRadius, *compact) ||
            !rcBuildDistanceField(&context, *compact) ||
            !rcBuildRegions(&context, *compact, config.borderSize, config.minRegionArea, config.mergeRegionArea))
            return {};
        const Owned<rcContourSet, rcFreeContourSet> contours{rcAllocContourSet()};
        const Owned<rcPolyMesh, rcFreePolyMesh> polygons{rcAllocPolyMesh()};
        const Owned<rcPolyMeshDetail, rcFreePolyMeshDetail> detail{rcAllocPolyMeshDetail()};
        if (!rcBuildContours(&context, *compact, config.maxSimplificationError, config.maxEdgeLen, *contours) ||
            contours->nconts == 0 || !rcBuildPolyMesh(&context, *contours, config.maxVertsPerPoly, *polygons) ||
            polygons->npolys == 0 ||
            !rcBuildPolyMeshDetail(&context, *polygons, *compact, config.detailSampleDist, config.detailSampleMaxError,
                                   *detail))
            return {};
        std::fill_n(polygons->flags, polygons->npolys, WALKABLE);
        std::fill_n(polygons->areas, polygons->npolys, u8{0});

        dtNavMeshCreateParams params{};
        params.verts = polygons->verts;
        params.vertCount = polygons->nverts;
        params.polys = polygons->polys;
        params.polyAreas = polygons->areas;
        params.polyFlags = polygons->flags;
        params.polyCount = polygons->npolys;
        params.nvp = polygons->nvp;
        params.detailMeshes = detail->meshes;
        params.detailVerts = detail->verts;
        params.detailVertsCount = detail->nverts;
        params.detailTris = detail->tris;
        params.detailTriCount = detail->ntris;
        params.walkableHeight = self.settings.height;
        params.walkableRadius = self.settings.radius;
        params.walkableClimb = self.settings.step_height;
        params.tileX = static_cast<int>(tile) % self.columns;
        params.tileY = static_cast<int>(tile) / self.columns;
        rcVcopy(params.bmin, polygons->bmin);
        rcVcopy(params.bmax, polygons->bmax);
        params.cs = config.cs;
        params.ch = config.ch;
        params.buildBvTree = true;

        u8* bytes = nullptr;
        int size = 0;
        return dtCreateNavMeshData(&params, &bytes, &size) ? TileData{bytes, size} : TileData{};
    }

    void NavMesh::set_tile(const std::size_t tile, TileData data) {
        auto& mesh = *m_impl->mesh;
        const int column = static_cast<int>(tile) % m_impl->columns;
        const int row = static_cast<int>(tile) / m_impl->columns;
        if (const auto old = mesh.getTileRefAt(column, row, 0); old != 0)
            mesh.removeTile(old, nullptr, nullptr);
        if (data.is_empty())
            return;
        const int size = data.size();
        u8* bytes = data.release();
        if (dtStatusFailed(mesh.addTile(bytes, size, DT_TILE_FREE_DATA, 0, nullptr)))
            dtFree(bytes);
    }

    bool NavMesh::contains(const Vector3& place) const noexcept {
        return m_impl->settings.bounds.contains(place);
    }

    std::optional<Vector3> NavMesh::closest(const Vector3& place, const f32 reach) const {
        return m_impl->place_near(place, reach).transform([](const Place& near) {
            return to_vector(near.point.data());
        });
    }

    std::optional<Vector3> NavMesh::random_around(const Vector3& center, const f32 radius) const {
        static std::minstd_rand random{std::random_device{}()};
        const auto chance = [] { return std::uniform_real_distribution<f32>{0.0f, 1.0f}(random); };
        const auto start = m_impl->place_near(center, std::max(radius, m_impl->settings.radius * 2.0f));
        if (!start)
            return std::nullopt;
        Place found;
        const auto status = m_impl->query->findRandomPointAroundCircle(
            start->polygon, start->point.data(), radius, &m_impl->filter, chance, &found.polygon, found.point.data());
        return dtStatusSucceed(status) ? std::optional{to_vector(found.point.data())} : std::nullopt;
    }

    std::vector<Vector3> NavMesh::find_path(const Vector3& from, const Vector3& to) const {
        const f32 reach = m_impl->settings.radius * 4.0f;
        const auto start = m_impl->place_near(from, reach);
        const auto end = m_impl->place_near(to, reach);
        if (!start || !end)
            return {};
        std::array<dtPolyRef, MOST_POLYGONS> polygons;
        int count = 0;
        const auto status =
            m_impl->query->findPath(start->polygon, end->polygon, start->point.data(), end->point.data(),
                                    &m_impl->filter, polygons.data(), &count, MOST_POLYGONS);
        if (dtStatusFailed(status) || count == 0 || polygons[static_cast<std::size_t>(count) - 1] != end->polygon)
            return {};
        std::vector<Vector3> corners(MOST_POLYGONS);
        int corner_count = 0;
        m_impl->query->findStraightPath(start->point.data(), end->point.data(), polygons.data(), count, &corners[0].x,
                                        nullptr, nullptr, &corner_count, MOST_POLYGONS);
        corners.resize(static_cast<std::size_t>(corner_count));
        return corners;
    }

    static bool is_border(const dtMeshTile& tile, const dtPoly& polygon, const int side) {
        if (polygon.neis[side] == 0)
            return true;
        if ((polygon.neis[side] & DT_EXT_LINK) == 0)
            return false;
        for (auto link = polygon.firstLink; link != DT_NULL_LINK; link = tile.links[link].next)
            if (tile.links[link].edge == side)
                return false;
        return true;
    }

    void NavMesh::add_to(NavSurface& surface) const {
        const dtNavMesh& mesh = *m_impl->mesh;
        for (int t = 0; t < mesh.getMaxTiles(); ++t) {
            const auto* tile = mesh.getTile(t);
            if (!tile || !tile->header)
                continue;
            for (int p = 0; p < tile->header->polyCount; ++p) {
                const auto& polygon = tile->polys[p];
                const auto& detail = tile->detailMeshes[p];
                for (u32 i = 0; i < detail.triCount * 4u; ++i) {
                    if (i % 4 == 3)
                        continue;
                    const u32 corner = tile->detailTris[detail.triBase * 4 + i];
                    surface.triangles.push_back(
                        to_vector(corner < polygon.vertCount
                                      ? &tile->verts[polygon.verts[corner] * 3]
                                      : &tile->detailVerts[(detail.vertBase + corner - polygon.vertCount) * 3]));
                }
                for (int i = 0; i < polygon.vertCount; ++i)
                    if (is_border(*tile, polygon, i))
                        surface.borders.emplace_back(
                            to_vector(&tile->verts[polygon.verts[i] * 3]),
                            to_vector(&tile->verts[polygon.verts[(i + 1) % polygon.vertCount] * 3]));
            }
        }
    }

    AgentHandle NavMesh::add_agent(const Vector3& position, const AgentSettings& settings) {
        const auto params = m_impl->params_of(settings);
        return m_impl->crowd->addAgent(&position.x, &params);
    }

    void NavMesh::remove_agent(const AgentHandle agent) {
        m_impl->crowd->removeAgent(agent);
    }

    void NavMesh::change_agent(const AgentHandle agent, const AgentSettings& settings) {
        const auto params = m_impl->params_of(settings);
        m_impl->crowd->updateAgentParameters(agent, &params);
    }

    void NavMesh::place_agent(const AgentHandle agent, const Vector3& position) {
        if (auto* moved = m_impl->crowd->getEditableAgent(agent))
            dtVcopy(moved->npos, &position.x);
    }

    bool NavMesh::send_agent(const AgentHandle agent, const Vector3& target) {
        const auto place = m_impl->place_near(target, m_impl->settings.radius * 6.0f);
        return place && m_impl->crowd->requestMoveTarget(agent, place->polygon, place->point.data());
    }

    void NavMesh::stop_agent(const AgentHandle agent) {
        m_impl->crowd->resetMoveTarget(agent);
    }

    AgentState NavMesh::agent(const AgentHandle agent) const {
        const auto* known = m_impl->crowd->getAgent(agent);
        if (!known || !known->active)
            return {.is_lost = true};
        return {.position = to_vector(known->npos),
                .velocity = to_vector(known->vel),
                .is_lost = known->state == DT_CROWDAGENT_STATE_INVALID ||
                           known->targetState == DT_CROWDAGENT_TARGET_FAILED || known->partial};
    }

    void NavMesh::update_agents(const f32 dt) {
        m_impl->crowd->update(dt, nullptr);
    }
} // namespace star::navigation
