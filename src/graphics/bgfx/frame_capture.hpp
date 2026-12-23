#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <utility>

#include "star/graphics/capture_error.hpp"

namespace star::graphics {
    class FrameCapture {
      public:
        virtual ~FrameCapture() = default;

        [[nodiscard]] static std::unique_ptr<FrameCapture> create();

        [[nodiscard]] virtual Result<void, CaptureError> begin(const std::filesystem::path& folder) = 0;
        virtual void next_frame() = 0;

        [[nodiscard]] std::optional<std::filesystem::path> take() {
            return std::exchange(m_file, std::nullopt);
        }

      protected:
        std::optional<std::filesystem::path> m_file;
    };
} // namespace star::graphics
