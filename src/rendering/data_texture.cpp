#include "star/rendering/data_texture.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <utility>

#include "star/graphics/device.hpp"
#include "star/graphics/device_context.hpp"

namespace star::rendering {
    DataTexture::DataTexture(graphics::Device& device, const graphics::TextureFormat format, const u32 texel_size,
                             std::string name)
        : m_device(device), m_name(std::move(name)), m_format(format),
          m_row_size(static_cast<std::size_t>(WIDTH) * texel_size) {
        grow_to(1);
    }

    DataTexture::~DataTexture() {
        if (m_texture.is_valid())
            m_device.destroy_texture(m_texture);
    }

    void DataTexture::grow_to(const u32 rows) {
        if (rows <= m_rows)
            return;
        if (m_texture.is_valid())
            m_device.destroy_texture(m_texture);
        m_rows = std::bit_ceil(rows);
        m_uploaded.clear();
        m_texture = m_device.create_texture({
            .width = WIDTH,
            .height = m_rows,
            .format = m_format,
            .wrap = graphics::TextureWrap::Clamp,
            .name = m_name,
        });
    }

    void DataTexture::upload(const void* data, const std::size_t size_in_bytes) {
        const auto rows = static_cast<u32>((std::max<std::size_t>(size_in_bytes, 1) + m_row_size - 1) / m_row_size);
        grow_to(rows);

        m_staging.assign(rows * m_row_size, 0);
        if (size_in_bytes > 0)
            std::memcpy(m_staging.data(), data, size_in_bytes);
        if (m_staging == m_uploaded)
            return;
        m_device.context()->update_texture(m_texture, WIDTH, rows, m_staging.data(), m_staging.size());
        m_uploaded.swap(m_staging);
    }
} // namespace star::rendering
