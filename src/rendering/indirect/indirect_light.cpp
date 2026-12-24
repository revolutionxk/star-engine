#include "star/rendering/indirect/indirect_light.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <span>
#include <thread>

#include "star/core/hash.hpp"
#include "star/core/job_system.hpp"
#include "star/graphics/device.hpp"
#include "star/graphics/device_context.hpp"
#include "star/graphics/texture.hpp"
#include "star/math/half.hpp"
#include "star/rendering/indirect/sky_map.hpp"
#include "star/rendering/indirect/trace_scene.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/resources/material/material.hpp"
#include "star/resources/mesh/mesh.hpp"
#include "star/resources/mesh/mesh_bvh.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::rendering {
    constexpr u32 MOST_PROBES = 8192;
    constexpr u32 MOST_PER_AXIS = 64;
    constexpr u32 PROBES_PER_TURN = 8;
    constexpr u32 MOST_BLOCKS_PER_BATCH = 24;
    constexpr std::chrono::milliseconds LONGEST_BATCH{12};
    constexpr u32 HURRIED_SWEEPS = LightProbes::SETTLED + 32;
    constexpr f32 EVERYWHERE = std::numeric_limits<f32>::max();
    constexpr f32 REACH_PER_RADIUS = 4.0f;
    constexpr f32 SHORTEST_REACH = 2.5f;
    constexpr f32 REACH_OF_GLOW = 10.0f;
    constexpr f32 SMALLEST_SHADE = 0.7f;
    constexpr f32 NEAR_EYE = 6.0f;
    constexpr std::array CORES_WHEN_CALM{0.0f, 0.25f, 0.5f, 1.0f, 2.0f};
    constexpr std::size_t MOST_INDICES_COPIED = 60000;
    constexpr f32 BRIGHTEST_ALBEDO = 0.92f;
    constexpr std::array SPACINGS{0.0f, 1.6f, 1.25f, 1.0f, 0.8f};

    struct Shade {
        Vector3 albedo;
        Vector3 emissive;
        bool is_solid{true};
        bool is_two_sided{false};
    };

    static Vector4 average_of(const resources::Texture* texture) {
        return texture ? texture->average : Vector4{1.0f, 1.0f, 1.0f, 1.0f};
    }

    static Shade shade_of(const RenderableSnapshot& renderable, const resources::ResourceManager& resources) {
        const auto* material = resources.get(renderable.material);
        if (!material)
            material = resources.get(resources.default_material());

        Vector4 base = material->albedo_color;
        Vector3 glow{material->emissive_color.x, material->emissive_color.y, material->emissive_color.z};
        for (const auto& property : renderable.parameters)
            if (const auto* value = std::get_if<Vector4>(&property.value)) {
                if (property.name == uniforms::BASE_COLOR)
                    base = *value;
                else if (property.name == uniforms::EMISSIVE_COLOR)
                    glow = {value->x, value->y, value->z};
            }

        const auto paint = average_of(resources.get(material->albedo_texture));
        const auto light = average_of(resources.get(material->emissive_texture));
        const auto reflected = [](const f32 a, const f32 b) { return std::clamp(a * b, 0.0f, BRIGHTEST_ALBEDO); };
        return {
            .albedo = {reflected(base.x, paint.x), reflected(base.y, paint.y), reflected(base.z, paint.z)},
            .emissive = Vector3{glow.x * light.x, glow.y * light.y, glow.z * light.z} * material->emissive_strength,
            .is_solid = !renderable.can_deform &&
                        (material->alpha_mode == resources::AlphaMode::Opaque ||
                         (material->alpha_mode == resources::AlphaMode::Mask && base.w * paint.w > 0.5f)),
            .is_two_sided = material->double_sided,
        };
    }

    static std::vector<ProbeVolume> volumes_in(const RenderScene& scene, const Detail detail) {
        std::vector<ProbeVolume> volumes;
        u32 first = 0;
        for (const auto& snapshot : scene.light_volumes) {
            if (volumes.size() == IndirectLight::MOST_VOLUMES)
                break;
            ProbeVolume volume{
                .spacing = std::max(snapshot.spacing, 0.1f) * SPACINGS[static_cast<std::size_t>(detail)],
                .first_probe = first,
                .brightness = snapshot.brightness,
            };
            const auto fit = [&] {
                for (int axis = 0; axis < 3; ++axis)
                    volume.counts[static_cast<std::size_t>(axis)] = std::max(
                        static_cast<u32>(std::ceil(std::max(snapshot.size[axis], 0.0f) / volume.spacing)) + 1, 2u);
                return volume.probe_count() <= MOST_PROBES - first && std::ranges::max(volume.counts) <= MOST_PER_AXIS;
            };
            while (!fit())
                volume.spacing *= 1.1f;
            volume.origin = snapshot.center - Vector3{static_cast<f32>(volume.counts[0] - 1),
                                                      static_cast<f32>(volume.counts[1] - 1),
                                                      static_cast<f32>(volume.counts[2] - 1)} *
                                                  (volume.spacing * 0.5f);
            first += volume.probe_count();
            if (first >= MOST_PROBES)
                break;
            volumes.push_back(volume);
        }
        return volumes;
    }

    IndirectLight::IndirectLight(graphics::Device& device, const resources::ResourceManager& resources, JobSystem* jobs)
        : m_device(device), m_resources(resources), m_jobs(jobs) {}

    IndirectLight::~IndirectLight() {
        stop();
    }

    void IndirectLight::wait_for_batch() const {
        while (m_batch.remaining.load(std::memory_order_acquire) > 0)
            std::this_thread::yield();
    }

    void IndirectLight::stop() {
        wait_for_batch();
        m_batch.updates.clear();
        m_batch.scene.reset();
        m_scene.reset();
        m_upcoming.reset();
        m_meshes.clear();
        m_probes.reset({});
        m_pieces.clear();
        if (m_atlas.is_valid())
            m_device.destroy_texture(m_atlas);
        m_atlas = {};
    }

    void IndirectLight::start(std::vector<ProbeVolume> volumes) {
        stop();
        if (volumes.empty())
            return;
        m_probes.reset(std::move(volumes));
        m_next_block = 0;
        m_sweep = 0;
        m_rests_until = {};

        m_capacity = (m_probes.count() + BLOCK - 1) / BLOCK * BLOCK;
        m_turn = 0;
        m_traced_in.assign(m_capacity / BLOCK, 0);
        m_distance_row = m_capacity / BLOCK * (LightProbes::IRRADIANCE_SIDE + 2);
        m_state_row = m_distance_row + m_capacity / BLOCK * 2 * (LightProbes::DISTANCE_SIDE + 2);
        m_texels.assign(static_cast<std::size_t>(ATLAS_WIDTH) * atlas_height() * 4, 0);
        m_atlas = m_device.create_texture({
            .width = ATLAS_WIDTH,
            .height = atlas_height(),
            .format = graphics::TextureFormat::RGBA16F,
            .wrap = graphics::TextureWrap::Clamp,
            .name = "Light probes",
        });
        upload(0, atlas_height());
    }

    std::vector<IndirectLight::Piece> IndirectLight::pieces_of(const RenderScene& scene, const SkyMap* sky) const {
        std::vector<Piece> pieces;
        pieces.reserve(scene.renderables.size() + scene.lights.size() + 1);
        for (const auto& renderable : scene.renderables) {
            const auto shade = shade_of(renderable, m_resources);
            const auto* mesh = m_resources.get(renderable.mesh);
            if (!shade.is_solid || !mesh)
                continue;
            Hasher name;
            name.add(renderable.entity_id);
            name.add(renderable.mesh);
            Hasher shape;
            shape.add(renderable.model_matrix);
            Hasher light;
            light.add(shade.albedo);
            light.add(shade.emissive);
            const auto bounds = mesh->bounds.transformed(renderable.model_matrix);
            const f32 radius = bounds.half_extents().length();
            const bool glows = shade.emissive.length_squared() > 0.0f;
            pieces.push_back({.name = name.value(),
                              .shape = shape.value(),
                              .light = light.value(),
                              .center = bounds.center(),
                              .radius = radius,
                              .reach = std::max(radius * REACH_PER_RADIUS, glows ? REACH_OF_GLOW : SHORTEST_REACH)});
        }
        for (std::size_t i = 0; i < scene.lights.size(); ++i) {
            const auto& lamp = scene.lights[i];
            Hasher light;
            light.add(lamp.type);
            light.add(lamp.position);
            light.add(lamp.direction);
            light.add(lamp.color);
            light.add(lamp.intensity);
            light.add(lamp.range);
            light.add(lamp.inner_cone_angle_deg);
            light.add(lamp.outer_cone_angle_deg);
            pieces.push_back({.name = i,
                              .light = light.value(),
                              .center = lamp.position,
                              .reach = lamp.type == LightSnapshot::Type::Directional ? EVERYWHERE : lamp.range,
                              .is_lamp = true});
        }
        Hasher light;
        light.add(sky);
        pieces.push_back({.name = scene.lights.size(), .light = light.value(), .reach = EVERYWHERE, .is_lamp = true});
        return pieces;
    }

    Disturbance IndirectLight::difference(std::vector<Piece> before, std::vector<Piece> now) {
        const auto by_name = [](const Piece& piece) { return std::pair{piece.is_lamp, piece.name}; };
        std::ranges::stable_sort(before, {}, by_name);
        std::ranges::stable_sort(now, {}, by_name);
        Disturbance disturbance;
        const auto lamps = std::ranges::find(now, true, &Piece::is_lamp);
        const auto disturb = [&](const Piece& piece, const bool has_new_shape) {
            disturbance.is_everywhere = disturbance.is_everywhere || piece.reach == EVERYWHERE;
            disturbance.has_new_shapes = disturbance.has_new_shapes || has_new_shape;
            disturbance.places.push_back({piece.center, piece.reach});
            if (!has_new_shape || piece.radius < SMALLEST_SHADE)
                return;
            for (const auto& lamp : std::ranges::subrange{lamps, now.end()}) {
                const f32 near = lamp.reach + piece.radius;
                if (lamp.reach != EVERYWHERE && lamp.center.distance_squared_to(piece.center) < near * near)
                    disturbance.places.push_back({lamp.center, lamp.reach});
            }
        };

        auto old = before.begin();
        auto fresh = now.begin();
        while (old != before.end() || fresh != now.end()) {
            if (fresh == now.end() || (old != before.end() && by_name(*old) < by_name(*fresh))) {
                disturb(*old, !old->is_lamp);
                ++old;
            } else if (old == before.end() || by_name(*fresh) < by_name(*old)) {
                disturb(*fresh, !fresh->is_lamp);
                ++fresh;
            } else {
                if (old->shape != fresh->shape || old->light != fresh->light) {
                    disturb(*old, old->shape != fresh->shape);
                    disturb(*fresh, old->shape != fresh->shape);
                }
                ++old;
                ++fresh;
            }
        }
        return disturbance;
    }

    bool IndirectLight::prepare_meshes(const RenderScene& scene) {
        bool is_ready = true;
        std::size_t copied = 0;
        for (const auto& renderable : scene.renderables) {
            if (renderable.can_deform)
                continue;
            auto& slot = m_meshes[renderable.mesh];
            if (!slot) {
                if (copied > MOST_INDICES_COPIED)
                    return false;
                slot = std::make_shared<MeshSlot>();
                const auto* mesh = m_resources.get(renderable.mesh);
                copied += mesh ? mesh->indices.size() : 0;
                m_jobs->dispatch([slot, triangles = mesh ? resources::MeshBvh::triangles_of(*mesh)
                                                         : std::vector<resources::MeshBvh::Triangle>{}] mutable {
                    slot->tree = std::make_shared<const resources::MeshBvh>(std::move(triangles));
                    slot->is_ready.store(true, std::memory_order_release);
                });
            }
            is_ready = is_ready && slot->is_ready.load(std::memory_order_acquire);
        }
        return is_ready;
    }

    void IndirectLight::prepare_scene(const RenderScene& scene, std::vector<Piece> pieces) {
        std::vector<TraceObject> objects;
        objects.reserve(scene.renderables.size());
        for (const auto& renderable : scene.renderables) {
            const auto shade = shade_of(renderable, m_resources);
            const auto* mesh = m_resources.get(renderable.mesh);
            if (!shade.is_solid || !mesh)
                continue;
            objects.push_back({
                .mesh = m_meshes.at(renderable.mesh)->tree,
                .to_world = renderable.model_matrix,
                .to_local = renderable.model_matrix.inversed(),
                .radius = mesh->bounds.transformed(renderable.model_matrix).half_extents().length(),
                .albedo = shade.albedo,
                .emissive = shade.emissive,
                .is_two_sided = shade.is_two_sided,
            });
        }

        std::vector<TraceLight> lights;
        for (const auto& lamp : scene.lights) {
            TraceLight light{
                .position = lamp.position,
                .direction = lamp.direction.normalized(),
                .color = Vector3{lamp.color.x, lamp.color.y, lamp.color.z} * std::max(lamp.intensity, 0.0f),
                .range = lamp.range,
                .is_directional = lamp.type == LightSnapshot::Type::Directional,
            };
            if (lamp.type == LightSnapshot::Type::Spot) {
                const f32 edge = std::cos(radians(std::clamp(lamp.outer_cone_angle_deg, 0.1f, 89.9f)));
                const f32 full = std::cos(radians(std::clamp(lamp.inner_cone_angle_deg, 0.0f, 89.0f)));
                light.cone_scale = 1.0f / std::max(full - edge, 1e-4f);
                light.cone_offset = -edge * light.cone_scale;
            } else if (lamp.type == LightSnapshot::Type::Area) {
                light.cone_scale = 1.0f;
                light.cone_offset = 0.0f;
            }
            if (light.color.length_squared() > 0.0f)
                lights.push_back(light);
        }

        m_upcoming = std::make_shared<Upcoming>();
        if (m_scene)
            m_upcoming->disturbance = difference(m_pieces, pieces);
        else
            m_upcoming->disturbance = {.is_everywhere = true, .has_new_shapes = true};
        m_upcoming->pieces = std::move(pieces);
        m_jobs->dispatch([upcoming = m_upcoming, objects = std::move(objects), lights = std::move(lights)]() mutable {
            upcoming->scene = std::make_shared<const TraceScene>(std::move(objects), std::move(lights));
            upcoming->is_ready.store(true, std::memory_order_release);
        });
    }

    bool IndirectLight::is_hurried() const noexcept {
        return m_sweep < HURRIED_SWEEPS;
    }

    void IndirectLight::launch(const std::shared_ptr<const SkyMap>& sky) {
        const u32 blocks = m_capacity / BLOCK;
        if (is_hurried())
            while (is_settled(m_next_block))
                go_to_block(m_next_block + 1);
        else
            m_next_block = most_wanted_block();
        const u32 most = std::min(m_blocks_per_batch, blocks - m_next_block);
        u32 taken = 1;
        while (taken < most && !is_settled(m_next_block + taken))
            ++taken;
        const u32 first = m_next_block * BLOCK;
        const u32 count = std::min(taken * BLOCK, m_probes.count() - first);
        ++m_turn;
        std::fill_n(m_traced_in.begin() + m_next_block, taken, m_turn);

        m_batch.first = first;
        m_batch.updates.resize(count);
        m_batch.scene = m_scene;
        m_batch.sky = sky;
        m_batch.started = Clock::now();
        m_batch.next.store(0, std::memory_order_relaxed);
        m_batch.work.store(0, std::memory_order_relaxed);
        const u32 turns = (count + PROBES_PER_TURN - 1) / PROBES_PER_TURN;
        const u32 helpers = is_hurried() ? m_jobs->worker_count() : static_cast<u32>(std::ceil(m_cores));
        const u32 jobs = std::clamp(helpers, 1u, turns);
        m_batch.remaining.store(jobs, std::memory_order_release);
        for (u32 job = 0; job < jobs; ++job)
            m_jobs->dispatch([this, count, seed = is_hurried() ? m_sweep : m_turn] {
                const auto started = Clock::now();
                for (u32 i = m_batch.next.fetch_add(PROBES_PER_TURN); i < count;
                     i = m_batch.next.fetch_add(PROBES_PER_TURN))
                    for (u32 probe = i; probe < std::min(i + PROBES_PER_TURN, count); ++probe) {
                        if (m_probes.is_settled(m_batch.first + probe, 1))
                            continue;
                        m_batch.updates[probe].is_traced = true;
                        m_probes.trace(m_batch.first + probe, *m_batch.scene, *m_batch.sky, seed,
                                       m_batch.updates[probe]);
                        write_tiles(m_batch.first + probe, m_batch.updates[probe]);
                    }
                const auto finished = Clock::now();
                m_batch.work.fetch_add((finished - started).count(), std::memory_order_relaxed);
                m_batch.finished.store(finished.time_since_epoch().count(), std::memory_order_relaxed);
                m_batch.remaining.fetch_sub(1, std::memory_order_acq_rel);
            });

        go_to_block(m_next_block + taken);
    }

    bool IndirectLight::is_settled(const u32 block) const {
        const u32 start = block * BLOCK;
        return m_probes.is_settled(start, std::min(BLOCK, m_probes.count() - start));
    }

    u32 IndirectLight::most_wanted_block() const {
        u32 wanted = 0;
        f32 most = 0.0f;
        for (u32 block = 0; block < m_capacity / BLOCK; ++block) {
            if (is_settled(block))
                continue;
            const u32 start = block * BLOCK;
            const f32 away = m_probes.distance_to(m_eye, start, std::min(BLOCK, m_probes.count() - start)) / NEAR_EYE;
            const f32 wait = static_cast<f32>(m_turn - m_traced_in[block] + 1) / (1.0f + away * away);
            if (wait > most) {
                most = wait;
                wanted = block;
            }
        }
        return wanted;
    }

    void IndirectLight::go_to_block(const u32 block) {
        m_next_block = block;
        if (block < m_capacity / BLOCK)
            return;
        m_next_block = 0;
        ++m_sweep;
    }

    void IndirectLight::finish_batch() {
        if (m_batch.updates.empty())
            return;
        const Clock::duration spent = Clock::duration{m_batch.finished.load()} - m_batch.started.time_since_epoch();
        if (spent * 3 < LONGEST_BATCH * 2)
            m_blocks_per_batch = std::min(m_blocks_per_batch + 1, MOST_BLOCKS_PER_BATCH);
        else if (spent > LONGEST_BATCH)
            m_blocks_per_batch = std::max(m_blocks_per_batch - 1, 1u);
        const std::chrono::duration<f32, Clock::period> work{static_cast<f32>(m_batch.work.load())};
        m_rests_until = is_hurried() ? Clock::time_point{}
                                     : m_batch.started + std::chrono::duration_cast<Clock::duration>(work / m_cores);
        const auto count = static_cast<u32>(m_batch.updates.size());
        for (u32 i = 0; i < count; ++i)
            if (m_batch.updates[i].is_traced)
                m_probes.store(m_batch.first + i, m_batch.updates[i]);
        const u32 first_block = m_batch.first / BLOCK;
        const u32 blocks = (count + BLOCK - 1) / BLOCK;
        upload(first_block * (LightProbes::IRRADIANCE_SIDE + 2), blocks * (LightProbes::IRRADIANCE_SIDE + 2));
        upload(m_distance_row + first_block * 2 * (LightProbes::DISTANCE_SIDE + 2),
               blocks * 2 * (LightProbes::DISTANCE_SIDE + 2));
        const u32 first_state = m_batch.first / ATLAS_WIDTH;
        upload(m_state_row + first_state, (m_batch.first + count - 1) / ATLAS_WIDTH - first_state + 1);
        m_batch.updates.clear();
    }

    void IndirectLight::write_tiles(const u32 probe, const LightProbes::Update& update) {
        const auto put = [this](const u32 x, const u32 y, const f32 r, const f32 g, const f32 b, const f32 a) {
            u16* texel = &m_texels[(static_cast<std::size_t>(y) * ATLAS_WIDTH + x) * 4];
            texel[0] = math::to_half(r);
            texel[1] = math::to_half(g);
            texel[2] = math::to_half(b);
            texel[3] = math::to_half(a);
        };
        const auto each_texel = [](const i32 side, const auto& write) {
            for (i32 y = -1; y <= side; ++y)
                for (i32 x = -1; x <= side; ++x) {
                    i32 column = x;
                    i32 row = y;
                    if (column < 0 || column == side) {
                        column = std::clamp(column, 0, side - 1);
                        row = side - 1 - row;
                    }
                    if (row < 0 || row >= side) {
                        row = std::clamp(row, 0, side - 1);
                        column = side - 1 - column;
                    }
                    write(static_cast<u32>(x + 1), static_cast<u32>(y + 1),
                          static_cast<std::size_t>(row * side + column));
                }
        };

        constexpr u32 LIGHT_TILE = LightProbes::IRRADIANCE_SIDE + 2;
        const u32 light_x = probe % (ATLAS_WIDTH / LIGHT_TILE) * LIGHT_TILE;
        const u32 light_y = probe / (ATLAS_WIDTH / LIGHT_TILE) * LIGHT_TILE;
        const auto& light = update.irradiance;
        each_texel(LightProbes::IRRADIANCE_SIDE, [&](const u32 x, const u32 y, const std::size_t from) {
            put(light_x + x, light_y + y, light[from].x, light[from].y, light[from].z, 1.0f);
        });

        constexpr u32 DISTANCE_TILE = LightProbes::DISTANCE_SIDE + 2;
        const u32 distance_x = probe % (ATLAS_WIDTH / DISTANCE_TILE) * DISTANCE_TILE;
        const u32 distance_y = m_distance_row + probe / (ATLAS_WIDTH / DISTANCE_TILE) * DISTANCE_TILE;
        const auto& distances = update.distances;
        each_texel(LightProbes::DISTANCE_SIDE, [&](const u32 x, const u32 y, const std::size_t from) {
            put(distance_x + x, distance_y + y, distances[from].x, distances[from].y, 0.0f, 0.0f);
        });

        const auto& state = update.probe;
        put(probe % ATLAS_WIDTH, m_state_row + probe / ATLAS_WIDTH, state.offset.x, state.offset.y, state.offset.z,
            state.is_active ? 1.0f : 0.0f);
    }

    void IndirectLight::upload(const u32 first_row, const u32 rows) const {
        const std::size_t row_size = static_cast<std::size_t>(ATLAS_WIDTH) * 4;
        m_device.context()->update_texture(m_atlas, ATLAS_WIDTH, rows, m_texels.data() + first_row * row_size,
                                           rows * row_size * sizeof(u16), first_row);
    }

    void IndirectLight::follow_scene(const RenderScene& scene, const SkyMap& sky) {
        if (m_upcoming) {
            if (!m_upcoming->is_ready.load(std::memory_order_acquire))
                return;
            m_scene = m_upcoming->scene;
            m_probes.doubt(m_upcoming->disturbance);
            m_pieces = std::move(m_upcoming->pieces);
            m_upcoming.reset();
        }
        if (auto now = pieces_of(scene, &sky); now != m_pieces && prepare_meshes(scene))
            prepare_scene(scene, std::move(now));
    }

    void IndirectLight::update(const RenderScene& scene, const std::shared_ptr<const SkyMap>& sky,
                               const Detail detail) {
        auto volumes =
            m_jobs && scene.active && detail != Detail::Off ? volumes_in(scene, detail) : std::vector<ProbeVolume>{};
        if (volumes != m_probes.volumes())
            start(std::move(volumes));
        if (m_probes.count() == 0 || !sky || m_batch.remaining.load(std::memory_order_acquire) > 0)
            return;
        m_cores = CORES_WHEN_CALM[static_cast<std::size_t>(detail)];
        finish_batch();

        follow_scene(scene, *sky);
        if (m_scene && Clock::now() >= m_rests_until && !m_probes.is_settled())
            launch(sky);
    }
} // namespace star::rendering
