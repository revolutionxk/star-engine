#include "star/graphics/capture_error.hpp"

namespace star::graphics {
    std::string_view describe(const CaptureError error) {
        switch (error) {
            case CaptureError::NoTool:
                return "there is no tool to capture a frame with";
            case CaptureError::AlreadyCapturing:
                return "a frame is already being captured";
            case CaptureError::Refused:
                return "the graphics tool refused to capture";
        }
        return "unknown capture error";
    }
} // namespace star::graphics
