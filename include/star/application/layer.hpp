#pragma once
#include <string>
#include <string_view>

#include "star/core/types.hpp"

namespace star::application {
    class Layer {
      public:
        explicit Layer(std::string_view name = "Layer");
        virtual ~Layer() = default;

        virtual bool initialize() {
            return true;
        }

        virtual void shutdown() {}

        virtual void update(f32 delta_time) {}

        virtual void pre_render(f32 delta_time) {}

        virtual void render() {}

        virtual void on_imgui_render() {}

        virtual void on_attach() {}

        virtual void on_detach() {}

        virtual void on_imgui_init() {}

        [[nodiscard]] const std::string& name() const {
            return m_name;
        }

      protected:
        std::string m_name;
    };
} // namespace star::application
