#include "star/ui/canvas.hpp"

#include <algorithm>
#include <cmath>

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/FileInterface.h>

#include "star/core/logger.hpp"
#include "star/ui/side_window.hpp"

namespace star::ui {
    std::string_view describe(const UiError error) {
        switch (error) {
            case UiError::NotFound:
                return "the screen file does not exist";
            case UiError::Malformed:
                return "the screen file is damaged";
        }
        return "unknown error";
    }

    Canvas::Canvas(std::string name, graphics::Device& device, platform::Window& window)
        : m_name(std::move(name)), m_device(device), m_window(window) {
        m_context = Rml::CreateContext(m_name, {1, 1});
    }

    Canvas::~Canvas() {
        m_models.clear();
        Rml::RemoveContext(m_name);
    }

    Result<Rml::ElementDocument*, UiError> Canvas::open(const std::string& file) {
        if (auto* opened = document(file))
            return opened;
        return open_another(file).transform([this, &file](auto* loaded) { return m_documents[file] = loaded; });
    }

    Result<Rml::ElementDocument*, UiError> Canvas::open_another(const std::string& file) {
        std::string source;
        if (!Rml::GetFileInterface()->LoadFile(file, source))
            return fail(UiError::NotFound, file);

        auto* loaded = m_context->LoadDocumentFromMemory(source, file);
        if (!loaded)
            return fail(UiError::Malformed, file);
        return loaded;
    }

    void Canvas::close(const std::string& file) {
        const auto it = m_documents.find(file);
        if (it == m_documents.end())
            return;
        it->second->Close();
        m_documents.erase(it);
    }

    Rml::ElementDocument* Canvas::document(const std::string& file) const {
        const auto it = m_documents.find(file);
        return it != m_documents.end() ? it->second : nullptr;
    }

    void Canvas::reload() {
        Rml::Factory::ClearStyleSheetCache();
        Rml::Factory::ClearTemplateCache();
        for (auto& [file, opened] : m_documents) {
            std::string source;
            auto* fresh = Rml::GetFileInterface()->LoadFile(file, source)
                              ? m_context->LoadDocumentFromMemory(source, file)
                              : nullptr;
            if (!fresh) {
                STAR_LOG_WARN(LogCategory::Ui, "Kept the previous version of '{}'", file);
                continue;
            }
            if (opened->IsVisible())
                fresh->Show(Rml::ModalFlag::None, Rml::FocusFlag::None);
            opened->Close();
            opened = fresh;
        }
    }

    bool Canvas::is_empty() const {
        return m_context->GetNumDocuments() == 0;
    }

    Model& Canvas::create_model(const std::string& name) {
        remove_model(name);
        return *(m_models[name] = std::make_unique<Model>(*m_context, name, m_known_types));
    }

    void Canvas::remove_model(const std::string& name) {
        m_models.erase(name);
    }

    void Canvas::resize(const u32 width, const u32 height, const f32 scale) {
        m_width = width;
        m_height = height;
        m_context->SetDimensions({static_cast<int>(width), static_cast<int>(height)});
        m_context->SetDensityIndependentPixelRatio(scale);
        for (const auto* side : m_sides)
            side->follow_density();
    }

    void Canvas::fit(rendering::RenderTarget& target, graphics::Device& device, const u32 width, const u32 height) {
        if (width > 0 && height > 0 && (!target.is_valid() || target.width() != width || target.height() != height))
            target.create(device, width, height, {graphics::TextureFormat::RGBA8},
                          {.name = "Interface", .depth = true, .multisampled = true});
    }

    const rendering::RenderTarget& Canvas::target() {
        fit(m_target, m_device, m_width, m_height);
        return m_target;
    }

    Vector2 Canvas::add_side(SideWindow& side) {
        f32 place = SideWindow::STRIDE;
        while (std::ranges::any_of(m_sides, [place](const auto* other) { return other->m_origin.x == place; }))
            place += SideWindow::STRIDE;
        m_sides.push_back(&side);
        return {place, 0.0f};
    }

    void Canvas::remove_side(const SideWindow& side) {
        std::erase(m_sides, &side);
    }

    Screen Canvas::screen_at(const Vector2& pixel) const {
        for (const auto* side : m_sides)
            if (std::abs(pixel.x - side->m_origin.x) < SideWindow::STRIDE * 0.5f)
                return side->screen();
        return {.window = &m_window, .size = {static_cast<f32>(m_width), static_cast<f32>(m_height)}};
    }
} // namespace star::ui
