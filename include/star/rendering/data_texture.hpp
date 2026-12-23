#pragma once

#include <string>
#include <vector>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/graphics/texture.hpp"

namespace star::graphics {
    class Device;
} // namespace star::graphics

namespace star::rendering {
    class DataTexture {
      public:
        DataTexture(graphics::Device& device, graphics::TextureFormat format, u32 texel_size, std::string name);
        ~DataTexture();

        DataTexture(const DataTexture&) = delete;
        DataTexture& operator=(const DataTexture&) = delete;

        template<typename T>
        void upload(const std::vector<T>& data) {
            upload(data.data(), data.size() * sizeof(T));
        }

        [[nodiscard]] Handle<graphics::Texture> handle() const noexcept {
            return m_texture;
        }

      private:
        static constexpr u32 WIDTH = 1024;

        void upload(const void* data, std::size_t size_in_bytes);
        void grow_to(u32 rows);

        graphics::Device& m_device;
        std::string m_name;
        graphics::TextureFormat m_format;
        std::size_t m_row_size;
        Handle<graphics::Texture> m_texture;
        u32 m_rows{0};
        std::vector<u8> m_uploaded;
        std::vector<u8> m_staging;
    };
} // namespace star::rendering
