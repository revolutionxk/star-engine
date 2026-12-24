#pragma once

#include <deque>
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"

namespace star::graphics {
    struct Texture;
} // namespace star::graphics

namespace star::rendering {
    struct RenderContext;
    class Viewport;
} // namespace star::rendering

namespace star::editor {
    class EditorWindow;
    class Studio;

    class Thumbnails {
      public:
        explicit Thumbnails(EditorWindow& editor);
        ~Thumbnails();

        Thumbnails(const Thumbnails&) = delete;
        Thumbnails& operator=(const Thumbnails&) = delete;

        [[nodiscard]] std::string picture_of(const std::filesystem::path& file);
        void forget_requests();

        void update(f32 delta_time);
        void draw(const rendering::RenderContext& ctx);

        [[nodiscard]] u32 revision() const noexcept {
            return m_revision;
        }

      private:
        struct Request {
            std::filesystem::path file;
            std::string name;
        };

        [[nodiscard]] std::filesystem::path folder() const;
        [[nodiscard]] static std::string name_of(const std::filesystem::path& file);
        void follow_project();
        void open_studio();
        void close_studio();
        void finish(bool has_picture);
        void collect_picture();

        EditorWindow& m_editor;
        std::filesystem::path m_project;
        std::unique_ptr<rendering::Viewport> m_viewport;
        std::unique_ptr<Studio> m_studio;
        std::deque<Request> m_wanted;
        std::set<std::string> m_without_picture;
        Request m_current;
        Handle<graphics::Texture> m_copy;
        std::vector<u8> m_pixels;
        u32 m_ready_frame{0};
        f32 m_idle{0.0f};
        u32 m_revision{0};
    };
} // namespace star::editor
