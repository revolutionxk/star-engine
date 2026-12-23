#include "frame_capture.hpp"

#import <Metal/Metal.h>

#include <string>

#include <bgfx/platform.h>

#include "star/core/types.hpp"

namespace star::graphics {
    constexpr u32 FRAMES = 3;

    static std::filesystem::path free_name(const std::filesystem::path& folder) {
        for (u32 number = 1;; ++number)
            if (auto file = folder / ("frame-" + std::to_string(number) + ".gputrace"); !std::filesystem::exists(file))
                return file;
    }

    class MetalCapture final : public FrameCapture {
      public:
        Result<void, CaptureError> begin(const std::filesystem::path& folder) override {
            if (m_frames_left > 0)
                return fail(CaptureError::AlreadyCapturing);
            auto* manager = [MTLCaptureManager sharedCaptureManager];
            if (![manager supportsDestination:MTLCaptureDestinationGPUTraceDocument])
                return fail(CaptureError::NoTool);

            m_target = free_name(folder);
            auto* request = [MTLCaptureDescriptor new];
            request.captureObject = (__bridge id<MTLDevice>) bgfx::getInternalData()->context;
            request.destination = MTLCaptureDestinationGPUTraceDocument;
            request.outputURL = [NSURL fileURLWithPath:@(m_target.c_str())];
            NSError* error = nil;
            if (![manager startCaptureWithDescriptor:request error:&error])
                return fail(CaptureError::Refused, {}, error ? error.localizedDescription.UTF8String : "");
            m_frames_left = FRAMES;
            return {};
        }

        void next_frame() override {
            if (m_frames_left == 0 || --m_frames_left > 0)
                return;
            [[MTLCaptureManager sharedCaptureManager] stopCapture];
            m_file = m_target;
        }

      private:
        std::filesystem::path m_target;
        u32 m_frames_left{0};
    };

    std::unique_ptr<FrameCapture> FrameCapture::create() {
        return std::make_unique<MetalCapture>();
    }
} // namespace star::graphics
