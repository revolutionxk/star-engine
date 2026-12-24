#include "thumbnails.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include <spdlog/fmt/fmt.h>

#include "../core/asset_kinds.hpp"
#include "../editor_window.hpp"
#include "star/application/application.hpp"
#include "star/core/file.hpp"
#include "star/core/hash.hpp"
#include "star/core/logger.hpp"
#include "star/graphics/device.hpp"
#include "star/graphics/device_context.hpp"
#include "star/project/project.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/rendering/viewport.hpp"
#include "star/ui/ui.hpp"
#include "studio.hpp"

namespace star::editor {
    constexpr const char* MOUNT = "thumbnails";
    constexpr u32 LOOK_VERSION = 1;
    constexpr u32 WIDTH = 256;
    constexpr u32 HEIGHT = 192;
    constexpr u32 SAMPLES = 2;
    constexpr u32 LARGEST_TEXTURE = 512;
    constexpr std::uintmax_t LARGEST_PICTURE = 4u * 1024 * 1024;
    constexpr std::uintmax_t LARGEST_FILE = 256u * 1024 * 1024;
    constexpr f32 SECONDS_KEPT_OPEN = 4.0f;

    static std::vector<u8> smaller(const std::vector<u8>& pixels, const bool is_upside_down) {
        constexpr std::array<u8, 18> header{
            0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, WIDTH & 0xff, WIDTH >> 8, HEIGHT & 0xff, HEIGHT >> 8, 24, 0x20};
        std::vector<u8> file{header.begin(), header.end()};
        file.reserve(header.size() + std::size_t{WIDTH} * HEIGHT * 3);
        for (u32 y = 0; y < HEIGHT; ++y) {
            const u32 row = is_upside_down ? HEIGHT - 1 - y : y;
            for (u32 x = 0; x < WIDTH; ++x)
                for (const u32 channel : {2u, 1u, 0u}) {
                    u32 sum = 0;
                    for (u32 sample = 0; sample < SAMPLES * SAMPLES; ++sample) {
                        const std::size_t from_x = x * SAMPLES + sample % SAMPLES;
                        const std::size_t from_y = row * SAMPLES + sample / SAMPLES;
                        sum += pixels[(from_y * WIDTH * SAMPLES + from_x) * 4 + channel];
                    }
                    file.push_back(static_cast<u8>((sum + SAMPLES * SAMPLES / 2) / (SAMPLES * SAMPLES)));
                }
        }
        return file;
    }

    Thumbnails::Thumbnails(EditorWindow& editor) : m_editor(editor) {
        m_editor.events().subscribe<AssetMoved>([this](const AssetMoved&) { close_studio(); });
    }

    Thumbnails::~Thumbnails() {
        if (m_ready_frame > 0)
            m_editor.device().context()->finish_read(m_ready_frame);
        if (m_copy.is_valid())
            m_editor.device().destroy_texture(m_copy);
    }

    std::filesystem::path Thumbnails::folder() const {
        return m_project / project::layout::CACHE / "Thumbnails";
    }

    std::string Thumbnails::name_of(const std::filesystem::path& file) {
        std::error_code ec;
        const auto name = file.generic_string();
        const auto changed = std::filesystem::last_write_time(file, ec).time_since_epoch().count();
        Hasher place;
        place.add(name.data(), name.size());
        Hasher content;
        content.add(changed);
        content.add(LOOK_VERSION);
        return fmt::format("{:016x}_{:016x}.tga", place.value(), content.value());
    }

    void Thumbnails::follow_project() {
        const auto* project = m_editor.projects().active();
        const auto root = project ? project->root() : std::filesystem::path{};
        if (root == m_project)
            return;
        m_project = root;
        m_wanted.clear();
        m_without_picture.clear();
        close_studio();
        if (!m_project.empty())
            m_editor.ui().mount(MOUNT, folder());
    }

    std::string Thumbnails::picture_of(const std::filesystem::path& file) {
        follow_project();
        std::error_code ec;
        if (is_picture(file.filename().string()) && std::filesystem::file_size(file, ec) < LARGEST_PICTURE && !ec)
            return "/" + file.lexically_relative(m_project).generic_string();
        if (m_project.empty() || !Studio::can_show(file) || std::filesystem::file_size(file, ec) > LARGEST_FILE)
            return {};
        auto name = name_of(file);
        if (std::filesystem::exists(folder() / name, ec))
            return fmt::format("/{}/{}", MOUNT, name);
        if (!m_without_picture.contains(name) && m_current.name != name &&
            !std::ranges::contains(m_wanted, name, &Request::name))
            m_wanted.push_back({file, std::move(name)});
        return {};
    }

    void Thumbnails::forget_requests() {
        m_wanted.clear();
    }

    void Thumbnails::open_studio() {
        auto& device = m_editor.device();
        if (!m_viewport) {
            m_viewport = std::make_unique<rendering::Viewport>(device, rendering::ViewportOutput::Texture, "Thumbnail");
            m_viewport->resize(WIDTH * SAMPLES, HEIGHT * SAMPLES);
            m_copy = device.create_readback_texture(WIDTH * SAMPLES, HEIGHT * SAMPLES);
        }
        m_studio = std::make_unique<Studio>(device, application::Application::instance().jobs(), *m_viewport,
                                            Studio::Settings{.project = m_project, .largest_texture = LARGEST_TEXTURE});
    }

    void Thumbnails::close_studio() {
        m_studio.reset();
        m_current = {};
        m_ready_frame = 0;
    }

    void Thumbnails::update(const f32 delta_time) {
        follow_project();
        if (m_ready_frame > 0)
            return collect_picture();
        if (m_current.name.empty()) {
            if (m_wanted.empty()) {
                m_idle += delta_time;
                if (m_studio && m_idle > SECONDS_KEPT_OPEN)
                    close_studio();
                return;
            }
            if (m_editor.play_state() != PlayState::Editing || m_editor.opening())
                return;
            m_idle = 0.0f;
            m_current = std::move(m_wanted.front());
            m_wanted.pop_front();
            if (!m_studio)
                open_studio();
            m_studio->show(m_current.file);
        }
        m_studio->update(0.0f);
        if (m_studio->state() == Studio::State::Failed) {
            STAR_LOG_WARN(LogCategory::Editor, "'{}' has no picture. {}", m_current.file.filename().string(),
                          m_studio->problem());
            finish(false);
        }
    }

    void Thumbnails::draw(const rendering::RenderContext& ctx) {
        if (!m_studio || m_current.name.empty() || m_ready_frame > 0 || m_studio->state() != Studio::State::Ready)
            return;
        m_studio->draw(ctx.frame, ctx.gpu, {});
        const auto view = ctx.frame.views.acquire("Thumbnail");
        ctx.gpu.blit(view, m_copy, 0, 0, m_viewport->color_texture(), 0, 0, WIDTH * SAMPLES, HEIGHT * SAMPLES);
        m_pixels.resize(std::size_t{WIDTH} * SAMPLES * HEIGHT * SAMPLES * 4);
        m_ready_frame = ctx.gpu.read_texture(m_copy, m_pixels.data());
    }

    void Thumbnails::collect_picture() {
        if (m_editor.device().context()->current_frame() < m_ready_frame)
            return;
        m_ready_frame = 0;
        const auto picture = smaller(m_pixels, m_viewport->needs_uv_y_flip());
        std::error_code ec;
        std::filesystem::create_directories(folder(), ec);
        const auto place = m_current.name.substr(0, m_current.name.find('_') + 1);
        for (const auto& old : std::filesystem::directory_iterator{folder(), ec})
            if (old.path().filename().string().starts_with(place))
                std::filesystem::remove(old.path(), ec);
        const auto error =
            write_file(folder() / m_current.name, {reinterpret_cast<const char*>(picture.data()), picture.size()});
        if (error)
            STAR_LOG_WARN(LogCategory::Editor, "The picture of '{}' was not kept. {}",
                          m_current.file.filename().string(), error.message());
        finish(!error);
    }

    void Thumbnails::finish(const bool has_picture) {
        if (!has_picture)
            m_without_picture.insert(m_current.name);
        m_current = {};
        ++m_revision;
    }
} // namespace star::editor
