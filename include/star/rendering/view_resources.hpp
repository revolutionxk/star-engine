#pragma once

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "star/core/types.hpp"
#include "star/graphics/texture.hpp"
#include "star/rendering/render_target.hpp"

namespace star::graphics {
    class Device;
} // namespace star::graphics

namespace star::rendering {
    namespace resource_names {
        inline constexpr std::string_view HDR = "hdr";
        inline constexpr std::string_view NORMAL = "normal";
        inline constexpr std::string_view VELOCITY = "velocity";
        inline constexpr std::string_view DEPTH = "depth";
        inline constexpr std::string_view HALF_DEPTH = "half_depth";
        inline constexpr std::string_view LIT = "lit";
        inline constexpr std::string_view DECALS = "decals";
        inline constexpr std::string_view AO = "ao";
        inline constexpr std::string_view REFLECTIONS = "reflections";
        inline constexpr std::string_view BEHIND = "behind";
        inline constexpr std::string_view FOG = "fog";
        inline constexpr std::string_view BLOOM = "bloom";
        inline constexpr std::string_view LDR = "ldr";
        inline constexpr std::string_view EXPOSURE = "exposure";
        inline constexpr std::string_view SKY_VIEW = "sky_view";
        inline constexpr std::string_view SKY_TRANSMITTANCE = "sky_transmittance";
    } // namespace resource_names

    class ViewResources {
      public:
        explicit ViewResources(graphics::Device& device, std::string owner = {})
            : m_device(&device), m_owner(std::move(owner)) {}

        ~ViewResources();

        ViewResources(const ViewResources&) = delete;
        ViewResources& operator=(const ViewResources&) = delete;

        void begin_frame();

        RenderTarget* target(std::string_view id, u32 width, u32 height, graphics::TextureFormat format,
                             bool with_depth = false, u32 layers = 1);

        [[nodiscard]] Handle<graphics::Texture> volume(std::string_view id, u32 width, u32 height, u32 depth,
                                                       graphics::TextureFormat format);

        [[nodiscard]] RenderTarget* find(std::string_view id) const;

        void publish(std::string_view id, Handle<graphics::Texture> handle);

        [[nodiscard]] Handle<graphics::Texture> texture(std::string_view id) const;

        u64& counter(std::string_view id, u64 initial = 0);

        void clear();

        [[nodiscard]] std::size_t target_count() const noexcept {
            return m_targets.size();
        }

      private:
        struct Entry {
            std::unique_ptr<RenderTarget> target;
            u32 width{0};
            u32 height{0};
            graphics::TextureFormat format{graphics::TextureFormat::RGBA8};
            bool depth{false};
            u32 layers{1};
        };

        [[nodiscard]] std::string full_name(std::string_view id) const {
            return m_owner.empty() ? std::string{id} : m_owner + ": " + std::string{id};
        }

        graphics::Device* m_device;
        std::string m_owner;
        std::map<std::string, Entry, std::less<>> m_targets;
        std::map<std::string, Handle<graphics::Texture>, std::less<>> m_volumes;
        std::map<std::string, Handle<graphics::Texture>, std::less<>> m_published;
        std::map<std::string, u64, std::less<>> m_counters;
    };
} // namespace star::rendering
