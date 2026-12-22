#include "star/graphics/device.hpp"

#include "bgfx/bgfx_device.hpp"
#include "star/graphics/device_context.hpp"

namespace star::graphics {
    Device::Device() = default;
    Device::~Device() = default;

    std::unique_ptr<Device> Device::create(const GraphicsDeviceConfig& config) {
#if defined(STAR_GRAPHICS_API_BGFX)
        auto device = std::make_unique<BGFXDevice>(config);
        if (device->is_initialized())
            return device;
        return nullptr;
#else
    #error "No graphics API defined! Define STAR_GRAPHICS_API_BGFX in CMake."
#endif
    }
} // namespace star::graphics
