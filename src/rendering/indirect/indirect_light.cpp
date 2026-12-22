#include "star/rendering/indirect/indirect_light.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <thread>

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
    constexpr u32 PROBES_PER_JOB = 8;
    constexpr u32 MOST_BLOCKS_PER_BATCH = 24;
    constexpr std::chrono::milliseconds HURRIED_BATCH{12};
    constexpr std::chrono::milliseconds CALM_BATCH{6};
    constexpr u32 HURRIED_SAMPLES = 12;
    constexpr std::size_t MOST_INDICES_COPIED = 60000;
    constexpr f32 BRIGHTEST_ALBEDO = 0.92f;
    constexpr std::array SPACINGS{0.0f, 1.6f, 1.25f, 1.0f, 0.8f};

    class Hash {
      public:
        void add(const void* data, const std::size_t size) {
            const auto* bytes = static_cast<const u8*>(data);
            for (std::size_t i = 0; i < size; i += sizeof(u64)) {
                u64 word = 0;
                std::memcpy(&word, bytes + i, std::min(sizeof(word), size - i));
                m_value = (m_value ^ word) * 0x9e3779b97f4a7c15ull;
                m_value ^= m_value >> 29;
            }
        }

        template<typename T>
        void add(const T& value) {
            add(&value, sizeof(T));
        }

        [[nodiscard]] u64 value() const noexcept {
            return m_value;
        }

      private:
        u64 m_value{0xcbf29ce484222325ull};
    };

    struct Shade {
        Vector3 albedo;
        Vector3 emissive;
        bool is_solid{true};
        bool is_two_sided{false};
    };

    static f32 to_linear(const u8 value) {
        const f32 c = static_cast<f32>(value) / 255.0f;
        return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
    }

    static Vector4 average_of(const resources::Texture* texture) {
        if (!texture || texture->format != graphics::TextureFormat::RGBA8 || texture->pixels.size() < 4)
            return {1.0f, 1.0f, 1.0f, 1.0f};
        const u8* last = texture->pixels.data() + texture->pixels.size() - 4;
        return {to_linear(last[0]), to_linear(last[1]), to_linear(last[2]), static_cast<f32>(last[3]) / 255.0f};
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
            .is_solid = material->alpha_mode == resources::AlphaMode::Opaque ||
                        (material->alpha_mode == resources::AlphaMode::Mask && base.w * paint.w > 0.5f),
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
        m_fingerprint = {};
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

        m_capacity = (m_probes.count() + BLOCK - 1) / BLOCK * BLOCK;
        m_distance_row = m_capacity / BLOCK * (LightProbes::IRRADIANCE_SIDE + 2);
        m_state_row = m_distance_row + m_capacity / BLOCK * 2 * (LightProbes::DISTANCE_SIDE + 2);
        m_texels.assign(static_cast<std::size_t>(ATLAS_WIDTH) * atlas_height() * 4, 0);
        m_atlas = m_device.create_texture({
            .width = ATLAS_WIDTH,
            .height = atlas_height(),
            .format = graphics::TextureFormat::RGBA16F,
            .wrap = graphics::TextureWrap::Clamp,
        });
        upload(0, atlas_height());
    }

    IndirectLight::Fingerprint IndirectLight::fingerprint_of(const RenderScene& scene, const SkyMap* sky) const {
        Hash shapes;
        Hash light;
        for (const auto& renderable : scene.renderables) {
            const auto shade = shade_of(renderable, m_resources);
            if (!shade.is_solid)
                continue;
            shapes.add(renderable.mesh);
            shapes.add(renderable.model_matrix);
            light.add(shade.albedo);
            light.add(shade.emissive);
        }
        for (const auto& lamp : scene.lights) {
            light.add(lamp.type);
            light.add(lamp.position);
            light.add(lamp.direction);
            light.add(lamp.color);
            light.add(lamp.intensity);
            light.add(lamp.range);
            light.add(lamp.inner_cone_angle_deg);
            light.add(lamp.outer_cone_angle_deg);
        }
        light.add(sky);
        return {shapes.value(), light.value()};
    }

    bool IndirectLight::prepare_meshes(const RenderScene& scene) {
        bool is_ready = true;
        std::size_t copied = 0;
        for (const auto& renderable : scene.renderables) {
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

    void IndirectLight::prepare_scene(const RenderScene& scene, const Fingerprint& fingerprint) {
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
            }
            if (light.color.length_squared() > 0.0f)
                lights.push_back(light);
        }

        m_upcoming = std::make_shared<Upcoming>();
        m_upcoming->fingerprint = fingerprint;
        m_jobs->dispatch([upcoming = m_upcoming, objects = std::move(objects), lights = std::move(lights)]() mutable {
            upcoming->scene = std::make_shared<const TraceScene>(std::move(objects), std::move(lights));
            upcoming->is_ready.store(true, std::memory_order_release);
        });
    }

    void IndirectLight::launch(const std::shared_ptr<const SkyMap>& sky) {
        const u32 blocks = m_capacity / BLOCK;
        const u32 first = m_next_block * BLOCK;
        const u32 taken = std::min(m_blocks_per_batch, blocks - m_next_block);
        const u32 count = std::min(taken * BLOCK, m_probes.count() - first);

        m_batch.first = first;
        m_batch.updates.resize(count);
        m_batch.scene = m_scene;
        m_batch.sky = sky;
        m_batch.started = Clock::now();
        const u32 jobs = (count + PROBES_PER_JOB - 1) / PROBES_PER_JOB;
        m_batch.remaining.store(jobs, std::memory_order_release);
        for (u32 job = 0; job < jobs; ++job)
            m_jobs->dispatch([this, job, count, seed = m_sweep] {
                const u32 end = std::min((job + 1) * PROBES_PER_JOB, count);
                for (u32 i = job * PROBES_PER_JOB; i < end; ++i) {
                    m_probes.trace(m_batch.first + i, *m_batch.scene, *m_batch.sky, seed, m_batch.updates[i]);
                    write_tiles(m_batch.first + i, m_batch.updates[i]);
                }
                m_batch.finished.store(Clock::now().time_since_epoch().count(), std::memory_order_relaxed);
                m_batch.remaining.fetch_sub(1, std::memory_order_acq_rel);
            });

        m_next_block += taken;
        if (m_next_block == blocks) {
            m_next_block = 0;
            ++m_sweep;
        }
    }

    void IndirectLight::finish_batch() {
        if (m_batch.updates.empty())
            return;
        const Clock::duration spent = Clock::duration{m_batch.finished.load()} - m_batch.started.time_since_epoch();
        const auto wanted = m_probes[m_batch.first].samples < HURRIED_SAMPLES ? HURRIED_BATCH : CALM_BATCH;
        if (spent * 3 < wanted * 2)
            m_blocks_per_batch = std::min(m_blocks_per_batch + 1, MOST_BLOCKS_PER_BATCH);
        else if (spent > wanted)
            m_blocks_per_batch = std::max(m_blocks_per_batch - 1, 1u);
        const auto count = static_cast<u32>(m_batch.updates.size());
        for (u32 i = 0; i < count; ++i)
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
            m_probes.doubt(m_upcoming->fingerprint.shapes != m_fingerprint.shapes);
            m_fingerprint = m_upcoming->fingerprint;
            m_upcoming.reset();
        }
        if (const auto now = fingerprint_of(scene, &sky); now != m_fingerprint && prepare_meshes(scene))
            prepare_scene(scene, now);
    }

    void IndirectLight::update(const RenderScene& scene, const std::shared_ptr<const SkyMap>& sky,
                               const Detail detail) {
        auto volumes =
            m_jobs && scene.active && detail != Detail::Off ? volumes_in(scene, detail) : std::vector<ProbeVolume>{};
        if (volumes != m_probes.volumes())
            start(std::move(volumes));
        if (m_probes.count() == 0 || !sky || m_batch.remaining.load(std::memory_order_acquire) > 0)
            return;
        finish_batch();

        follow_scene(scene, *sky);
        if (m_scene && !m_probes.is_settled())
            launch(sky);
    }
} // namespace star::rendering
