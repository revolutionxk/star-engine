#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "star/ui/model.hpp"
#include "studio.hpp"

namespace star::rendering {
    struct RenderContext;
    class Viewport;
} // namespace star::rendering

namespace star::editor {
    class EditorWindow;
    class Popups;

    class Preview {
      public:
        Preview(EditorWindow& editor, Popups& popups, const std::string& name);
        ~Preview();

        Preview(const Preview&) = delete;
        Preview& operator=(const Preview&) = delete;

        void show_in(ui::Model& model);
        void show(const std::filesystem::path& file);
        void wear(const nlohmann::json& material);
        void close();

        void update(f32 delta_time);
        void draw(const rendering::RenderContext& ctx);

        [[nodiscard]] bool is_ready() const {
            return m_studio && m_studio->state() == Studio::State::Ready;
        }

      private:
        struct Fact {
            std::string name;
            std::string value;

            bool operator==(const Fact&) const = default;

            static void describe(auto&& member) {
                member("name", &Fact::name);
                member("value", &Fact::value);
            }
        };

        void open_again();
        void show_state();
        void play(const std::string& clip);
        void choose_clip(const Vector2& at);
        void redraw();

        EditorWindow& m_editor;
        Popups& m_popups;
        std::string m_source;
        std::filesystem::path m_file;
        std::unique_ptr<rendering::Viewport> m_viewport;
        std::unique_ptr<Studio> m_studio;
        Studio::State m_seen{Studio::State::Empty};
        bool m_can_move{false};
        StudioCamera m_camera;
        Vector2 m_mouse;
        u32 m_frames_left{0};
        bool m_is_due{false};

        ui::Value<std::string> m_picture;
        ui::Value<std::string> m_note;
        ui::Value<std::string> m_clip;
        ui::Value<bool> m_has_clips{false};
        ui::Value<std::vector<Fact>> m_facts;
    };
} // namespace star::editor
