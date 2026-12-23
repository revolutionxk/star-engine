#include "star/rendering/particle_system.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <functional>
#include <numbers>
#include <utility>

#include "star/core/logger.hpp"
#include "star/graphics/buffer.hpp"
#include "star/graphics/device.hpp"
#include "star/rendering/passes/post_pass.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/render_view.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/rendering/view_resources.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::rendering {
    using graphics::TextureFormat;
    using resources::BuiltinShader;

    constexpr u32 ROW = 1024;
    constexpr u32 PARAMETERS = 16;
    constexpr u32 SAMPLES = 32;
    constexpr u32 TABLE = PARAMETERS + 2 * SAMPLES;
    constexpr u32 PER_GROUP = 64;
    constexpr u32 LEAST_SLOTS = 64;
    constexpr u32 SORTED_RUN = 512;
    constexpr u32 QUADS = 16384;
    constexpr u32 BIRTH_NUMBERS = 1u << 20;
    constexpr f32 LONGEST_STEP = 0.1f;
    constexpr f32 GRAVITY = 9.81f;
    constexpr f32 COVERS = 0.5f;

    struct ParticleDetail {
        u32 slots{0};
        u32 most_each{0};
        f32 share{0.0f};
        bool sorts{false};
        bool lights{false};
    };

    constexpr std::array<ParticleDetail, 5> DETAILS_OF{{{},
                                                        {16384, 2048, 0.4f, false, false},
                                                        {32768, 8192, 0.7f, true, true},
                                                        {65536, 32768, 1.0f, true, true},
                                                        {131072, 65536, 1.0f, true, true}}};

    static const ParticleDetail& detail_of(const FrameContext& frame) {
        return DETAILS_OF[static_cast<std::size_t>(frame.quality.particles)];
    }

    ParticleSystem::ParticleSystem(graphics::Device& device, resources::ResourceManager& resources,
                                   RenderSystem& render_system)
        : m_device(device), m_resources(resources), m_render_system(render_system),
          m_table(device, TextureFormat::RGBA32F, sizeof(Vector4), "Particle table") {}

    ParticleSystem::~ParticleSystem() {
        destroy_storage();
        for (const auto buffer : {m_corners, m_indices})
            if (buffer.is_valid())
                m_device.destroy_buffer(buffer);
    }

    void ParticleSystem::restart() {
        for (auto& [id, emitter] : m_emitters)
            m_slots.give_back(emitter.first, emitter.capacity);
        m_emitters.clear();
    }

    void ParticleSystem::destroy_storage() {
        for (auto* texture : {&m_places[0], &m_places[1], &m_moves[0], &m_moves[1], &m_order})
            if (texture->is_valid()) {
                m_device.destroy_texture(*texture);
                *texture = {};
            }
    }

    void ParticleSystem::create_storage(const u32 slots) {
        const auto create = [&](const char* name, const TextureFormat format) {
            return m_device.create_texture({.width = ROW,
                                            .height = slots / ROW,
                                            .format = format,
                                            .wrap = graphics::TextureWrap::Clamp,
                                            .is_written_by_compute = true,
                                            .name = name});
        };
        destroy_storage();
        for (std::size_t i = 0; i < 2; ++i) {
            m_places[i] = create("Particle places", TextureFormat::RGBA32F);
            m_moves[i] = create("Particle movement", TextureFormat::RGBA32F);
        }
        m_order = create("Particle order", TextureFormat::R32F);
        m_slots.reset(slots);
        m_emitters.clear();
    }

    void ParticleSystem::create_quads() {
        std::vector<Vector3> corners;
        std::vector<u32> indices;
        corners.reserve(QUADS * 4);
        indices.reserve(QUADS * 6);
        for (u32 quad = 0; quad < QUADS; ++quad) {
            const auto slot = static_cast<f32>(quad);
            for (const auto& [x, y] : {std::pair{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}})
                corners.emplace_back(x, y, slot);
            for (const u32 corner : {0u, 1u, 2u, 0u, 2u, 3u})
                indices.push_back(quad * 4 + corner);
        }
        m_corners = m_device.create_buffer({.size_in_bytes = corners.size() * sizeof(Vector3),
                                            .type = graphics::BufferDescriptor::Type::Corner,
                                            .initial_data = corners.data(),
                                            .name = "Particle corners"});
        m_indices = m_device.create_buffer({.size_in_bytes = indices.size() * sizeof(u32),
                                            .type = graphics::BufferDescriptor::Type::Index32,
                                            .initial_data = indices.data(),
                                            .name = "Particle indices"});
    }

    void ParticleSystem::find_uniforms(graphics::DeviceContext& gpu) {
        using enum graphics::UniformType;
        m_uniforms = {.set = gpu.uniform("u_particleSet", Vec4),
                      .spawn = gpu.uniform("u_particleSpawn", Vec4),
                      .before = gpu.uniform("u_particleBefore", Vec4),
                      .carried = gpu.uniform("u_particleCarried", Vec4),
                      .now = gpu.uniform("u_emitterNow", Mat4),
                      .earlier = gpu.uniform("u_emitterEarlier", Mat4),
                      .draw = gpu.uniform("u_particleDraw", Vec4),
                      .sort = gpu.uniform("u_particleSort", Vec4),
                      .sheet = gpu.uniform("u_particleSheet", Vec4),
                      .places = gpu.uniform("s_particlePlaces", Sampler),
                      .moves = gpu.uniform("s_particleMoves", Sampler),
                      .table = gpu.uniform("s_particleTable", Sampler),
                      .order = gpu.uniform("s_particleOrder", Sampler),
                      .sprite = gpu.uniform("s_sprite", Sampler),
                      .half_depth = gpu.uniform("s_halfDepth", Sampler)};
    }

    bool ParticleSystem::prepare(graphics::DeviceContext& gpu, const Detail detail) {
        const u32 slots = DETAILS_OF[static_cast<std::size_t>(detail)].slots;
        if (slots == 0 || !m_device.caps().supports_compute_shaders)
            return false;
        if (!m_uniforms.set.is_valid())
            find_uniforms(gpu);
        if (!m_corners.is_valid())
            create_quads();
        if (!m_order.is_valid() || m_slot_count != slots) {
            create_storage(slots);
            m_slot_count = slots;
        }
        return m_order.is_valid();
    }

    bool ParticleSystem::make_room(Emitter& emitter, const u32 wanted) {
        if (wanted <= emitter.capacity)
            return emitter.capacity > 0;
        const auto place = m_slots.take(wanted);
        if (!place) {
            if (!std::exchange(m_was_full, true))
                STAR_LOG_WARN(LogCategory::Rendering,
                              "There is no room for more particles. Lower their rate or their life, or raise the "
                              "quality of particles");
            return emitter.capacity > 0;
        }
        m_slots.give_back(emitter.first, emitter.capacity);
        emitter.before_first = emitter.first;
        emitter.before_count = emitter.capacity;
        emitter.spawned = emitter.capacity;
        emitter.first = *place;
        emitter.capacity = wanted;
        return true;
    }

    static f32 turns_in(const f32 from, const f32 to, const f32 length) {
        return std::floor(to / length) - (from > 0.0f ? std::floor(from / length) : -1.0f);
    }

    void ParticleSystem::advance(Emitter& emitter, const ParticleSnapshot& source, const f32 dt, const f32 share) {
        const auto& look = source.look;
        const bool starts = std::exchange(emitter.is_new, false) || emitter.restarts != look.restarts;
        if (starts) {
            emitter.clock = 0.0f;
            emitter.owed = 0.0f;
            emitter.emitted = look.emitted;
            emitter.restarts = look.restarts;
            emitter.earlier = source.place;
        } else
            emitter.earlier = emitter.now;
        emitter.now = source.place;
        emitter.source = &source;
        const Vector3 moved{source.place[3].x - emitter.earlier[3].x, source.place[3].y - emitter.earlier[3].y,
                            source.place[3].z - emitter.earlier[3].z};
        if (dt > 0.0f)
            emitter.velocity = moved / dt;

        const f32 duration = std::max(look.duration, 0.05f);
        const f32 longest_life = std::max({look.life.x, look.life.y, 0.01f});
        const f32 rate = look.enabled ? std::max(look.rate, 0.0f) * share : 0.0f;
        const auto burst = static_cast<f32>(look.enabled ? look.burst : 0u) * share;

        f32 from = emitter.clock - look.delay;
        emitter.clock += dt;
        f32 to = emitter.clock - look.delay;
        if (!look.loops) {
            from = std::min(from, duration);
            to = std::min(to, duration - 1e-4f);
        }
        f32 bursting = 0.0f;
        if (dt > 0.0f && to > 0.0f && to > from) {
            emitter.owed += rate * (to - std::max(from, 0.0f));
            bursting = burst * turns_in(from, to, duration);
        }
        const u32 asked = look.emitted - emitter.emitted;
        emitter.emitted = look.emitted;

        const f32 turns_alive = look.loops ? std::ceil(longest_life / duration) + 1.0f : 1.0f;
        const f32 most_alive = rate * longest_life * 1.1f + burst * turns_alive + static_cast<f32>(asked) * 1.5f;
        const u32 limit = std::bit_floor(DETAILS_OF[static_cast<std::size_t>(m_detail)].most_each);
        emitter.is_sorted = DETAILS_OF[static_cast<std::size_t>(m_detail)].sorts && look.glow < COVERS;
        const u32 least = emitter.is_sorted ? SORTED_RUN : LEAST_SLOTS;
        const u32 wanted = std::clamp(std::bit_ceil(static_cast<u32>(most_alive) + 1), least, limit);

        const bool fills = starts && look.prewarms && look.loops && look.enabled;
        const auto due = std::floor(emitter.owed);
        emitter.owed -= due;
        auto count = static_cast<u32>(due + bursting) + asked;
        if (fills)
            count = static_cast<u32>(rate * longest_life);
        emitter.fills = fills;
        emitter.alive_for = count > 0 ? longest_life : emitter.alive_for - dt;
        if (count == 0 && emitter.capacity == 0) {
            emitter.spawning = 0;
            return;
        }
        emitter.spawning = make_room(emitter, wanted) ? std::min(count, emitter.capacity) : 0;
    }

    void ParticleSystem::write_table(Emitter& emitter) {
        const auto& look = emitter.source->look;
        const auto radians_of = [](const f32 degrees) { return degrees * std::numbers::pi_v<f32> / 180.0f; };
        const auto as_number = [](const auto value) { return static_cast<f32>(value); };
        const bool lights = DETAILS_OF[static_cast<std::size_t>(m_detail)].lights && look.is_lit;
        emitter.table = static_cast<u32>(m_table_data.size());

        const std::array<Vector4, PARAMETERS> parameters{{
            {look.life.x, look.life.y, look.speed.x, look.speed.y},
            {look.size.x, look.size.y, radians_of(look.rotation.x), radians_of(look.rotation.y)},
            {radians_of(look.spin.x), radians_of(look.spin.y), look.gravity * GRAVITY, look.drag},
            {look.wind.x, look.wind.y, look.wind.z, look.inherited},
            {look.turbulence, 1.0f / std::max(look.turbulence_size, 0.01f), 0.0f, look.swirl},
            {look.pull, look.bounce, as_number(look.collides), (look.size.x + look.size.y) * 0.125f},
            {as_number(look.shape), look.radius, std::tan(radians_of(std::clamp(look.angle, 0.0f, 89.0f))),
             as_number(look.from_surface)},
            {look.box.x, look.box.y, look.box.z, look.scatter},
            look.first_color,
            look.second_color,
            {look.brightness, look.glow, as_number(lights), look.softness},
            {as_number(look.sprite), as_number(std::max(look.columns, 1u)), as_number(std::max(look.rows, 1u)),
             look.frames_per_second},
            {as_number(look.facing), look.stretch, look.breakup, as_number(emitter.source->texture.is_valid())},
            {as_number(look.is_local), 0.0f, 0.0f, 0.0f},
        }};
        m_table_data.insert(m_table_data.end(), parameters.begin(), parameters.end());
        for (u32 i = 0; i < SAMPLES; ++i)
            m_table_data.push_back(look.color_over_life.at(as_number(i) / as_number(SAMPLES - 1)));
        for (u32 i = 0; i < SAMPLES; ++i) {
            const f32 time = as_number(i) / as_number(SAMPLES - 1);
            m_table_data.emplace_back(std::max(look.size_over_life.at(time), 0.0f), look.speed_over_life.at(time), 0.0f,
                                      0.0f);
        }
    }

    void ParticleSystem::follow_scene(const FrameContext& frame, const f32 dt) {
        const f32 share = detail_of(frame).share;
        m_table_data.clear();
        for (const auto& source : frame.scene->particles) {
            auto [known, is_new] = m_emitters.try_emplace(source.entity_id);
            auto& emitter = known->second;
            if (is_new)
                emitter.seed = m_next_seed++;
            emitter.seen_in = frame.frame_index;
            advance(emitter, source, dt, share);
            write_table(emitter);
        }
        std::erase_if(m_emitters, [&](const auto& entry) {
            const auto& emitter = entry.second;
            if (emitter.seen_in == frame.frame_index)
                return false;
            m_slots.give_back(emitter.first, emitter.capacity);
            m_was_full = false;
            return true;
        });
        m_table.upload(m_table_data);
    }

    void ParticleSystem::set_place(graphics::DeviceContext& gpu, const Emitter& emitter, const f32 dt) const {
        const Vector4 set{static_cast<f32>(emitter.table), static_cast<f32>(emitter.first),
                          static_cast<f32>(emitter.capacity), dt};
        gpu.set_uniform(m_uniforms.set, &set);
        gpu.set_uniform(m_uniforms.now, &emitter.now);
        gpu.set_texture(m_uniforms.places, 0, m_places[m_current], graphics::Sampling::Point);
        gpu.set_texture(m_uniforms.moves, 1, m_moves[m_current], graphics::Sampling::Point);
        gpu.set_texture(m_uniforms.table, 2, m_table.handle(), graphics::Sampling::Point);
    }

    void ParticleSystem::step(const RenderContext& ctx) {
        const auto& frame = ctx.frame;
        if (!frame.scene || !frame.scene->active || !frame.viewport || !frame.viewport->has_camera() || !frame.view ||
            frame.view->is_capture || m_stepped_frame == frame.frame_index)
            return;
        if (frame.scene->particles.empty() && m_emitters.empty())
            return;
        m_detail = frame.quality.particles;
        auto& gpu = ctx.gpu;
        if (!prepare(gpu, m_detail))
            return;
        const auto program = m_resources.program(BuiltinShader::ParticleStep);
        if (!program.is_valid())
            return;
        m_stepped_frame = frame.frame_index;

        const f32 dt = std::min(frame.delta_time * frame.scene->time_scale, LONGEST_STEP);
        follow_scene(frame, dt);

        const auto& viewport = *frame.viewport;
        const auto half_depth = viewport.resources().texture(resource_names::HALF_DEPTH);
        m_render_system.describe_view(gpu, ctx.view_id, viewport);
        const u32 next = 1 - m_current;
        for (auto& [id, emitter] : m_emitters) {
            if (emitter.capacity == 0)
                continue;
            if (emitter.before_count == 0 && emitter.has_stepped) {
                emitter.before_first = emitter.first;
                emitter.before_count = emitter.capacity;
            }
            const u32 first_born = emitter.spawned % emitter.capacity;
            const Vector4 spawn{static_cast<f32>(first_born), static_cast<f32>(emitter.spawning),
                                static_cast<f32>(emitter.spawned % BIRTH_NUMBERS), emitter.fills ? 1.0f : 0.0f};
            const Vector4 before{static_cast<f32>(emitter.before_first), static_cast<f32>(emitter.before_count),
                                 half_depth.is_valid() ? 2.0f / static_cast<f32>(viewport.render_width()) : 0.0f,
                                 half_depth.is_valid() ? 2.0f / static_cast<f32>(viewport.render_height()) : 0.0f};
            const Vector4 carried{emitter.velocity.x, emitter.velocity.y, emitter.velocity.z,
                                  static_cast<f32>(emitter.seed * 7919u % BIRTH_NUMBERS)};
            set_place(gpu, emitter, dt);
            gpu.set_uniform(m_uniforms.spawn, &spawn);
            gpu.set_uniform(m_uniforms.before, &before);
            gpu.set_uniform(m_uniforms.carried, &carried);
            gpu.set_uniform(m_uniforms.earlier, &emitter.earlier);
            gpu.set_texture(m_uniforms.half_depth, 3,
                            half_depth.is_valid() ? half_depth : m_resources.get(m_resources.white_texture())->handle,
                            graphics::Sampling::Point);
            gpu.set_image(4, m_places[next], graphics::ImageAccess::Write, TextureFormat::RGBA32F);
            gpu.set_image(5, m_moves[next], graphics::ImageAccess::Write, TextureFormat::RGBA32F);
            gpu.dispatch(ctx.view_id, program, (emitter.capacity + PER_GROUP - 1) / PER_GROUP, 1, 1);
            emitter.spawned += emitter.spawning;
            emitter.before_count = 0;
            emitter.has_stepped = true;
        }
        m_current = next;
    }

    void ParticleSystem::sort(const RenderContext& ctx, const std::span<const Emitter* const> emitters) {
        const auto program = m_resources.program(BuiltinShader::ParticleSort);
        const bool any = std::ranges::any_of(emitters, [](const auto* emitter) { return emitter->is_sorted; });
        if (!any || !program.is_valid())
            return;

        enum : u32 {
            SORT_RUNS,
            FLIP,
            SPREAD,
            SPREAD_RUNS
        };

        auto& gpu = ctx.gpu;
        const u32 view = ctx.frame.views.acquire("Particle order");
        m_render_system.describe_view(gpu, view, *ctx.frame.viewport);
        for (const auto* emitter : emitters) {
            if (!emitter->is_sorted)
                continue;
            const u32 groups = emitter->capacity / SORTED_RUN;
            const auto run = [&](const u32 mode, const u32 height) {
                const Vector4 sorting{static_cast<f32>(mode), static_cast<f32>(height), 0.0f, 0.0f};
                set_place(gpu, *emitter, 0.0f);
                gpu.set_uniform(m_uniforms.sort, &sorting);
                gpu.set_image(3, m_order, graphics::ImageAccess::ReadWrite, TextureFormat::R32F);
                gpu.dispatch(view, program, groups, 1, 1);
            };
            run(SORT_RUNS, SORTED_RUN);
            for (u32 height = SORTED_RUN * 2; height <= emitter->capacity; height *= 2) {
                run(FLIP, height);
                for (u32 part = height / 2; part > SORTED_RUN; part /= 2)
                    run(SPREAD, part);
                run(SPREAD_RUNS, SORTED_RUN);
            }
        }
    }

    void ParticleSystem::draw(const RenderContext& ctx) {
        const auto& frame = ctx.frame;
        if (m_stepped_frame != frame.frame_index || !frame.viewport || !frame.viewport->has_camera() ||
            !shows_light(frame.viewport->mode()))
            return;
        std::vector<const Emitter*> shown;
        for (const auto& [id, emitter] : m_emitters)
            if (emitter.capacity > 0 && emitter.alive_for > -LONGEST_STEP)
                shown.push_back(&emitter);
        if (shown.empty())
            return;
        const auto& eye = frame.viewport->camera_position();
        const auto away = [&eye](const Emitter* emitter) {
            const auto& place = emitter->now[3];
            return Vector3{place.x, place.y, place.z}.distance_squared_to(eye);
        };
        std::ranges::sort(shown, std::greater{}, away);
        sort(ctx, shown);

        auto& gpu = ctx.gpu;
        const u32 view = ctx.frame.views.acquire("Particles");
        frame.viewport->bind_overlay(gpu, view);
        m_render_system.describe_view(gpu, view, *frame.viewport);
        gpu.keep_draw_order(view, true);
        const auto half_depth = frame.viewport->resources().texture(resource_names::HALF_DEPTH);
        const auto white = m_resources.get(m_resources.white_texture())->handle;
        const auto program = m_resources.program(BuiltinShader::Particle);
        if (!program.is_valid())
            return;
        for (const auto* emitter : shown) {
            const auto& [entity, place, texture, look] = *emitter->source;
            const u32 filled = std::min(emitter->spawned, emitter->capacity);
            const u32 count = emitter->is_sorted ? emitter->capacity : filled;
            const f32 scale = Vector3{place[1].x, place[1].y, place[1].z}.length();
            const Vector4 sheet{static_cast<f32>(std::max(look.columns, 1u)), static_cast<f32>(std::max(look.rows, 1u)),
                                look.frames_per_second, 0.0f};
            for (u32 first = 0; first < count; first += QUADS) {
                const Vector4 drawn{static_cast<f32>(first), emitter->is_sorted ? 1.0f : 0.0f, scale, 0.0f};
                set_place(gpu, *emitter, 0.0f);
                m_render_system.bind_lighting(gpu, *frame.viewport);
                gpu.set_uniform(m_uniforms.draw, &drawn);
                gpu.set_uniform(m_uniforms.sheet, &sheet);
                gpu.set_texture(m_uniforms.order, 3, m_order, graphics::Sampling::Point);
                gpu.set_texture(m_uniforms.sprite, 4, texture.is_valid() ? texture : white);
                gpu.set_texture(m_uniforms.half_depth, 15, half_depth.is_valid() ? half_depth : white);
                gpu.set_vertex_buffer(0, m_corners);
                gpu.set_index_range(m_indices, 0, std::min(count - first, QUADS) * 6);
                gpu.set_pipeline_state({.blend_mode = graphics::BlendMode::Premultiplied,
                                        .cull = graphics::CullMode::None,
                                        .depth_test = graphics::DepthTest::LessEqual,
                                        .depth_write = false});
                gpu.submit(view, program);
            }
        }
    }
} // namespace star::rendering
