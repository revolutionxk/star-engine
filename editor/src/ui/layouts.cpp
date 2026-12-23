#include "layouts.hpp"

namespace star::editor {
    using nlohmann::json;

    static json tabs(const std::vector<std::string>& titles, const float size = 0.0f) {
        return {{"tabs", titles}, {"size", size}};
    }

    static json row(const std::vector<json>& panes, const float size = 0.0f) {
        return {{"row", panes}, {"size", size}};
    }

    static json column(const std::vector<json>& panes, const float size = 0.0f) {
        return {{"column", panes}, {"size", size}};
    }

    const std::vector<NamedLayout>& layouts() {
        static const std::vector<NamedLayout> LAYOUTS{
            {"Default", "panels-top-left",
             row({tabs({"Hierarchy"}, 250.0f), column({tabs({"Scene", "Game"}), tabs({"Content", "Console"}, 230.0f)}),
                  tabs({"Inspector", "Rendering", "Metrics", "GPU"}, 330.0f)})},
            {"Scene and game side by side", "grid-2x2",
             row({tabs({"Hierarchy"}, 230.0f),
                  column(
                      {row({tabs({"Scene"}, 500.0f), tabs({"Game"}, 500.0f)}), tabs({"Content", "Console"}, 210.0f)}),
                  tabs({"Inspector", "Rendering", "Metrics", "GPU"}, 320.0f)})},
            {"Tall panels on the right", "layers",
             row({column({tabs({"Scene", "Game"}), tabs({"Content", "Console"}, 210.0f)}), tabs({"Hierarchy"}, 240.0f),
                  tabs({"Inspector", "Rendering", "Metrics", "GPU"}, 330.0f)})},
            {"Animation", "workflow",
             row({tabs({"Hierarchy"}, 230.0f),
                  column({tabs({"Scene", "Game"}), tabs({"Graph", "Content", "Console"}, 380.0f)}),
                  tabs({"Inspector", "Rendering", "Metrics", "GPU"}, 300.0f)})},
            {"Only the scene", "monitor", tabs({"Scene", "Game"})},
        };
        return LAYOUTS;
    }
} // namespace star::editor
