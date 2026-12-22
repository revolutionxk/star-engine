#include "star/ui/canvas.hpp"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/FileInterface.h>

#include "star/core/logger.hpp"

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

        std::string source;
        if (!Rml::GetFileInterface()->LoadFile(file, source))
            return fail(UiError::NotFound, file);

        auto* loaded = m_context->LoadDocumentFromMemory(source, file);
        if (!loaded)
            return fail(UiError::Malformed, file);
        m_documents[file] = loaded;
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
    }

    const rendering::RenderTarget& Canvas::target() {
        if (m_width > 0 && m_height > 0 &&
            (!m_target.is_valid() || m_target.width() != m_width || m_target.height() != m_height))
            m_target.create(m_device, m_width, m_height, {graphics::TextureFormat::RGBA8},
                            {.depth = true, .multisampled = true});
        return m_target;
    }
} // namespace star::ui
