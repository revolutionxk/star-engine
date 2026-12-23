#pragma once

#include <string>
#include <unordered_map>
#include <utility>

#include "star/core/types.hpp"
#include "star/graphics/texture.hpp"

namespace star::graphics {
    enum class ResourceKind : u8 {
        Texture,
        Target,
        VertexBuffer,
        IndexBuffer,
        Shader
    };

    struct ResourceRecord {
        ResourceKind kind{ResourceKind::Texture};
        u32 id{0};
        std::string name;
        u32 width{0};
        u32 height{0};
        u32 depth{1};
        u32 mip_levels{1};
        TextureFormat format{TextureFormat::RGBA8};
        bool is_srgb{false};
        bool is_multisampled{false};
        bool is_readable{true};
        u64 bytes{0};
    };

    class Inventory {
      public:
        void add(ResourceRecord record) {
            m_records.insert_or_assign(key(record.kind, record.id), std::move(record));
        }

        void remove(const ResourceKind kind, const u32 id) {
            m_records.erase(key(kind, id));
        }

        [[nodiscard]] const ResourceRecord* texture(const u32 id) const {
            const auto it = m_records.find(key(ResourceKind::Texture, id));
            return it != m_records.end() ? &it->second : nullptr;
        }

        [[nodiscard]] u64 bytes() const {
            u64 total = 0;
            for (const auto& [key, record] : m_records)
                total += record.bytes;
            return total;
        }

        [[nodiscard]] const std::unordered_map<u64, ResourceRecord>& records() const noexcept {
            return m_records;
        }

      private:
        [[nodiscard]] static u64 key(const ResourceKind kind, const u32 id) noexcept {
            const u64 space = kind == ResourceKind::Target        ? 0
                              : kind == ResourceKind::IndexBuffer ? static_cast<u64>(ResourceKind::VertexBuffer)
                                                                  : static_cast<u64>(kind);
            return space << 32 | id;
        }

        std::unordered_map<u64, ResourceRecord> m_records;
    };
} // namespace star::graphics
