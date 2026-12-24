#include "preview.hpp"

#include <algorithm>
#include <cmath>

#include <spdlog/fmt/fmt.h>

#include "../editor_window.hpp"
#include "../ui/popups.hpp"
#include "star/application/application.hpp"
#include "star/project/project.hpp"
#include "star/rendering/render_pass.hpp"
#include "star/rendering/viewport.hpp"
#include "star/ui/dom.hpp"
#include "star/ui/ui.hpp"

namespace star::editor {
    constexpr u32 WIDTH = 768;
    constexpr u32 HEIGHT = 576;
    constexpr u32 LARGEST_TEXTURE = 1024;
    constexpr u32 FRAMES_TO_SETTLE = 24;
    constexpr f32 TURN_PER_POINT = 0.01f;
    constexpr f32 STEEPEST = 1.5f;
    constexpr f32 CLOSEST = 0.25f;
    constexpr f32 FARTHEST = 3.0f;
    constexpr const char* AT_REST = "At rest";

    static std::string grouped(const u32 number) {
        auto digits = std::to_string(number);
        for (auto place = static_cast<std::ptrdiff_t>(digits.size()) - 3; place > 0; place -= 3)
            digits.insert(static_cast<std::size_t>(place), " ");
        return digits;
    }

    static std::string length_of(const f32 meters) {
        return meters < 0.1f ? fmt::format("{:.1f} cm", meters * 100.0f) : fmt::format("{:.2f} m", meters);
    }

    Preview::Preview(EditorWindow& editor, Popups& popups, const std::string& name)
        : m_editor(editor), m_popups(popups), m_source("studio/" + name) {
        m_editor.events().subscribe<AssetMoved>([this](const AssetMoved&) { open_again(); });
    }

    Preview::~Preview() = default;

    void Preview::show_in(ui::Model& model) {
        model.show("stage_picture", m_picture);
        model.show("stage_note", m_note);
        model.show("stage_clip", m_clip);
        model.show("stage_has_clips", m_has_clips);
        model.show("stage_facts", m_facts);
        model.on("stage_hold", [this](Rml::Event& event) { m_mouse = ui::mouse_of(event); });
        model.on("stage_turn", [this](Rml::Event& event) {
            const auto mouse = ui::mouse_of(event);
            const auto moved = (mouse - m_mouse) / ui::scale_of(*event.GetCurrentElement()) * TURN_PER_POINT;
            m_mouse = mouse;
            m_camera.yaw -= moved.x;
            m_camera.pitch = std::clamp(m_camera.pitch + moved.y, -STEEPEST, STEEPEST);
            redraw();
        });
        model.on("stage_zoom", [this](Rml::Event& event) {
            event.StopPropagation();
            const f32 steps = event.GetParameter("wheel_delta_y", 0.0f);
            m_camera.distance = std::clamp(m_camera.distance * std::exp(steps * 0.12f), CLOSEST, FARTHEST);
            redraw();
        });
        model.on("stage_reset", [this] {
            m_camera = {};
            redraw();
        });
        model.on("stage_choose_clip", [this](Rml::Event& event) {
            auto& button = *event.GetCurrentElement();
            const auto origin = ui::origin_of(button);
            choose_clip({origin.x, origin.y + ui::size_of(button).y});
        });
    }

    void Preview::show(const std::filesystem::path& file) {
        const auto* project = m_editor.projects().active();
        if (!project || !Studio::can_show(file))
            return close();
        auto& device = m_editor.device();
        if (!m_viewport) {
            m_viewport = std::make_unique<rendering::Viewport>(device, rendering::ViewportOutput::Texture, m_source);
            m_viewport->resize(WIDTH, HEIGHT);
            m_viewport->allocate();
            m_editor.ui().lend(m_source, m_viewport->color_texture(),
                               {static_cast<f32>(WIDTH), static_cast<f32>(HEIGHT)});
        }
        if (!m_studio)
            m_studio = std::make_unique<Studio>(
                device, application::Application::instance().jobs(), *m_viewport,
                Studio::Settings{.project = project->root(), .largest_texture = LARGEST_TEXTURE, .is_moving = true});
        m_can_move = file.extension() == project::layout::MATERIAL_EXTENSION;
        m_camera = {};
        m_file = file;
        m_studio->show(file);
        show_state();
    }

    void Preview::open_again() {
        std::error_code ec;
        if (std::exchange(m_studio, nullptr) && std::filesystem::exists(m_file, ec))
            show(std::filesystem::path{m_file});
        else
            show_state();
    }

    void Preview::wear(const nlohmann::json& material) {
        if (!m_studio)
            return;
        m_studio->wear(material);
        redraw();
    }

    void Preview::close() {
        if (!m_studio)
            return;
        m_studio.reset();
        m_is_due = false;
        show_state();
    }

    void Preview::redraw() {
        m_frames_left = FRAMES_TO_SETTLE;
    }

    void Preview::play(const std::string& clip) {
        if (!m_studio)
            return;
        m_studio->play(clip);
        m_clip = clip.empty() ? AT_REST : clip;
        redraw();
    }

    void Preview::choose_clip(const Vector2& at) {
        std::vector<MenuItem> items{{.label = AT_REST, .action = [this] { play({}); }, .checked = *m_clip == AT_REST}};
        for (const auto& clip : m_studio->facts().clips)
            items.push_back({.label = clip, .action = [this, clip] { play(clip); }, .checked = *m_clip == clip});
        m_popups.open_menu(at, items);
    }

    void Preview::show_state() {
        m_seen = m_studio ? m_studio->state() : Studio::State::Empty;
        const bool is_ready = m_seen == Studio::State::Ready;
        m_picture = is_ready ? "/" + m_source : std::string{};
        m_note = m_seen == Studio::State::Loading  ? "Opening"
                 : m_seen == Studio::State::Failed ? m_studio->problem()
                                                   : std::string{};
        m_clip = std::string{AT_REST};
        std::vector<Fact> facts;
        if (is_ready) {
            const auto& [size, triangles, vertices, meshes, materials, textures, joints, clips] = m_studio->facts();
            const auto add = [&facts](const char* name, const u32 count) {
                if (count > 0)
                    facts.push_back({name, grouped(count)});
            };
            if (!m_can_move)
                facts.push_back({"Size", length_of(size.x) + " × " + length_of(size.y) + " × " + length_of(size.z)});
            add("Triangles", triangles);
            add("Vertices", vertices);
            add("Meshes", meshes);
            add("Materials", materials);
            add("Textures", textures);
            add("Joints", joints);
            add("Animations", static_cast<u32>(clips.size()));
            redraw();
        }
        m_has_clips = is_ready && !m_studio->facts().clips.empty();
        m_facts = std::move(facts);
    }

    void Preview::update(const f32 delta_time) {
        if (!m_studio)
            return;
        m_studio->update(delta_time);
        if (m_studio->state() != m_seen)
            show_state();
        if (m_studio->is_animated() || m_can_move)
            m_frames_left = std::max(m_frames_left, 1u);
        m_is_due = m_frames_left > 0;
    }

    void Preview::draw(const rendering::RenderContext& ctx) {
        if (!m_studio || !std::exchange(m_is_due, false))
            return;
        --m_frames_left;
        m_studio->draw(ctx.frame, ctx.gpu, m_camera);
    }
} // namespace star::editor
