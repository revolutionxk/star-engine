#include <string>

#include <renderdoc/renderdoc_app.h>

#include "frame_capture.hpp"
#include "star/core/types.hpp"

#ifdef _WIN32
    #include <windows.h>
#else
    #include <dlfcn.h>
#endif

namespace star::graphics {
    static pRENDERDOC_GetAPI find_renderdoc() {
#ifdef _WIN32
        if (auto* library = GetModuleHandleW(L"renderdoc.dll"))
            return reinterpret_cast<pRENDERDOC_GetAPI>(GetProcAddress(library, "RENDERDOC_GetAPI"));
#else
        if (auto* library = dlopen("librenderdoc.so", RTLD_NOW | RTLD_NOLOAD))
            return reinterpret_cast<pRENDERDOC_GetAPI>(dlsym(library, "RENDERDOC_GetAPI"));
#endif
        return nullptr;
    }

    class RenderDocCapture final : public FrameCapture {
      public:
        RenderDocCapture() {
            if (const auto open = find_renderdoc())
                open(eRENDERDOC_API_Version_1_6_0, reinterpret_cast<void**>(&m_api));
        }

        Result<void, CaptureError> begin(const std::filesystem::path& folder) override {
            if (!m_api)
                return fail(CaptureError::NoTool, {}, "start the editor from RenderDoc");
            if (m_is_waiting)
                return fail(CaptureError::AlreadyCapturing);
            m_api->SetCaptureFilePathTemplate((folder / "frame").string().c_str());
            m_captures = m_api->GetNumCaptures();
            m_api->TriggerCapture();
            m_is_waiting = true;
            return {};
        }

        void next_frame() override {
            if (!m_is_waiting || m_api->GetNumCaptures() == m_captures)
                return;
            m_is_waiting = false;
            u32 length = 0;
            m_api->GetCapture(m_captures, nullptr, &length, nullptr);
            std::string path(length, '\0');
            if (m_api->GetCapture(m_captures, path.data(), &length, nullptr))
                m_file = std::filesystem::path{path.c_str()};
        }

      private:
        RENDERDOC_API_1_6_0* m_api{nullptr};
        u32 m_captures{0};
        bool m_is_waiting{false};
    };

    std::unique_ptr<FrameCapture> FrameCapture::create() {
        return std::make_unique<RenderDocCapture>();
    }
} // namespace star::graphics
