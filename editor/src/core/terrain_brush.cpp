#include "terrain_brush.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <utility>

#include "commands/command_stack.hpp"
#include "star/core/logger.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/rendering/debug_renderer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/components/terrain.hpp"

namespace star::editor {
    constexpr f32 FARTHEST = 5000.0f;
    constexpr f32 CLIMBS_A_SECOND = 0.6f;
    constexpr f32 SMOOTHS_IN_SECONDS = 0.12f;
    constexpr f32 PAINTS_IN_SECONDS = 0.15f;
    constexpr u32 RING = 64;
    constexpr Color4 RING_COLOR{1.0f, 0.70f, 0.25f, 1.0f};

    class TerrainCommand final : public Command {
      public:
        TerrainCommand(resources::ResourceManager& resources, const Handle<resources::Terrain> terrain,
                       const resources::TerrainArea& area, const resources::Terrain& before,
                       const resources::Terrain& after, std::string label)
            : Command(std::move(label)), m_resources(resources), m_terrain(terrain), m_area(area),
              m_before(cut(before)), m_after(cut(after)) {}

        void execute() override {
            put(m_after);
        }

        void undo() override {
            put(m_before);
        }

        [[nodiscard]] bool is_valid() const override {
            return m_resources.get(m_terrain) != nullptr;
        }

      private:
        struct Piece {
            std::vector<u16> heights;
            std::vector<resources::Terrain::Paint> paint;
        };

        [[nodiscard]] Piece cut(const resources::Terrain& terrain) const {
            Piece piece;
            for (u32 z = m_area.top; z < m_area.bottom; ++z)
                for (u32 x = m_area.left; x < m_area.right; ++x) {
                    piece.heights.push_back(terrain.heights[terrain.index(x, z)]);
                    piece.paint.push_back(terrain.paint[terrain.index(x, z)]);
                }
            return piece;
        }

        void put(const Piece& piece) const {
            auto& terrain = *m_resources.get(m_terrain);
            std::size_t at = 0;
            for (u32 z = m_area.top; z < m_area.bottom; ++z)
                for (u32 x = m_area.left; x < m_area.right; ++x, ++at) {
                    terrain.heights[terrain.index(x, z)] = piece.heights[at];
                    terrain.paint[terrain.index(x, z)] = piece.paint[at];
                }
            terrain.touch(m_area);
            if (const auto saved = m_resources.save_terrain(m_terrain); !saved)
                STAR_LOG_ERROR(LogCategory::Editor, "The terrain was not saved. {}", describe(saved.error()));
        }

        resources::ResourceManager& m_resources;
        Handle<resources::Terrain> m_terrain;
        resources::TerrainArea m_area;
        Piece m_before;
        Piece m_after;
    };

    static resources::TerrainArea joined(const resources::TerrainArea& a, const resources::TerrainArea& b) {
        if (a.is_empty())
            return b;
        return {std::min(a.left, b.left), std::min(a.top, b.top), std::max(a.right, b.right),
                std::max(a.bottom, b.bottom)};
    }

    static void paint_towards(resources::Terrain::Paint& paint, const std::size_t layer, const f32 amount) {
        std::array<f32, resources::Terrain::LAYERS> shares{};
        f32 whole = 0.0f;
        for (std::size_t i = 0; i < shares.size(); ++i) {
            shares[i] = std::lerp(static_cast<f32>(paint[i]), i == layer ? 255.0f : 0.0f, amount);
            whole += shares[i];
        }
        for (std::size_t i = 0; i < shares.size(); ++i)
            paint[i] = static_cast<u8>(std::lround(shares[i] * 255.0f / std::max(whole, 1.0f)));
    }

    bool TerrainBrush::is_ready_for(const ecs::Entity& entity) const {
        return m_style.tool != Tool::None && entity.is_valid() && entity.has<components::Terrain>();
    }

    void TerrainBrush::update(const ecs::Entity& entity, const Hand& hand, const f32 delta_time,
                              resources::ResourceManager& resources, CommandStack& commands) {
        m_place.reset();
        const auto* settings = is_ready_for(entity) ? entity.get<components::Terrain>() : nullptr;
        auto* terrain = settings ? resources.get(settings->terrain) : nullptr;
        if (m_stroke && (!hand.is_pressed || !terrain || m_stroke->terrain != settings->terrain))
            lift(resources, commands);
        if (!terrain || (!hand.is_over && !m_stroke))
            return;

        const resources::TerrainPlace ground{*terrain, ecs::world_position(entity), settings->size, settings->height};
        m_place = ground.hit_by(hand.ray, FARTHEST);
        if (!m_place || !hand.is_pressed)
            return;
        if (!m_stroke) {
            m_stroke = Stroke{.terrain = settings->terrain, .before = *terrain};
            std::ranges::transform(terrain->heights, std::back_inserter(m_stroke->heights),
                                   [](const u16 height) { return static_cast<f32>(height); });
            m_stroke->level = terrain->height_at(ground.sample_under(*m_place)) * resources::Terrain::HIGHEST;
        }
        press(*terrain, ground, *m_place, hand.is_reversed, delta_time);
    }

    void TerrainBrush::press(resources::Terrain& terrain, const resources::TerrainPlace& ground, const Vector3& place,
                             const bool is_reversed, const f32 delta_time) {
        const auto center = ground.sample_under(place);
        const f32 samples = static_cast<f32>(terrain.side - 1) / ground.size;
        const f32 radius = std::max(m_style.radius * samples, 0.75f);
        const auto area = terrain.around(center, radius);
        auto& heights = m_stroke->heights;
        const auto from = m_style.tool == Tool::Smooth ? heights : std::vector<f32>{};
        const bool lowers = (m_style.tool == Tool::Lower) != is_reversed;
        const f32 climb = m_style.radius * CLIMBS_A_SECOND * m_style.strength * delta_time / ground.height *
                          resources::Terrain::HIGHEST;
        const auto share_in = [&](const f32 seconds) {
            return 1.0f - std::exp(-delta_time * m_style.strength * 2.0f / seconds);
        };

        for (u32 z = area.top; z < area.bottom; ++z)
            for (u32 x = area.left; x < area.right; ++x) {
                const f32 away = Vector2{static_cast<f32>(x), static_cast<f32>(z)}.distance_to(center) / radius;
                if (away >= 1.0f)
                    continue;
                const f32 press = 1.0f - math::smoothstep(0.0f, 1.0f, away);
                const auto index = terrain.index(x, z);
                auto& height = heights[index];
                switch (m_style.tool) {
                    case Tool::Raise:
                    case Tool::Lower:
                        height += (lowers ? -climb : climb) * press;
                        break;
                    case Tool::Flatten:
                        height = std::lerp(height, m_stroke->level, press * share_in(PAINTS_IN_SECONDS));
                        break;
                    case Tool::Smooth: {
                        const u32 left = x > 0 ? x - 1 : x;
                        const u32 right = std::min(x + 1, terrain.side - 1);
                        const u32 top = z > 0 ? z - 1 : z;
                        const u32 bottom = std::min(z + 1, terrain.side - 1);
                        const f32 around = (from[terrain.index(left, z)] + from[terrain.index(right, z)] +
                                            from[terrain.index(x, top)] + from[terrain.index(x, bottom)]) *
                                           0.25f;
                        height = std::lerp(height, around, press * share_in(SMOOTHS_IN_SECONDS));
                        break;
                    }
                    case Tool::Paint:
                        paint_towards(terrain.paint[index], static_cast<std::size_t>(is_reversed ? 0 : m_style.layer),
                                      press * share_in(PAINTS_IN_SECONDS));
                        break;
                    case Tool::None:
                        break;
                }
                height = std::clamp(height, 0.0f, resources::Terrain::HIGHEST);
                terrain.heights[index] = static_cast<u16>(std::lround(height));
            }
        terrain.touch(area);
        m_stroke->area = joined(m_stroke->area, area);
    }

    void TerrainBrush::lift(resources::ResourceManager& resources, CommandStack& commands) {
        const auto stroke = std::exchange(m_stroke, std::nullopt);
        const auto* terrain = resources.get(stroke->terrain);
        if (terrain && !stroke->area.is_empty())
            commands.push(std::make_unique<TerrainCommand>(
                resources, stroke->terrain, stroke->area, stroke->before, *terrain,
                m_style.tool == Tool::Paint ? "Paint the ground" : "Shape the ground"));
    }

    void TerrainBrush::draw(const ecs::Entity& entity, const resources::ResourceManager& resources,
                            rendering::DebugRenderer& debug) const {
        const auto* settings = is_ready_for(entity) ? entity.get<components::Terrain>() : nullptr;
        const auto* terrain = settings ? resources.get(settings->terrain) : nullptr;
        if (!terrain || !m_place)
            return;
        const resources::TerrainPlace ground{*terrain, ecs::world_position(entity), settings->size, settings->height};
        const auto ring = [&](const f32 radius) {
            std::optional<Vector3> before;
            for (u32 i = 0; i <= RING; ++i) {
                const f32 turn = 2.0f * std::numbers::pi_v<f32> * static_cast<f32>(i) / static_cast<f32>(RING);
                auto at = ground.surface_under(*m_place + Vector3{std::cos(turn), 0.0f, std::sin(turn)} * radius);
                if (at)
                    at->y += 0.05f;
                if (at && before)
                    debug.draw_line(*before, *at, RING_COLOR);
                before = at;
            }
        };
        ring(m_style.radius);
        ring(m_style.radius * 0.5f);
    }
} // namespace star::editor
