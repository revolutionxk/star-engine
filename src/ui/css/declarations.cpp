#include "declarations.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <map>
#include <string_view>

#include <RmlUi/Core/Property.h>
#include <RmlUi/Core/PropertyParser.h>
#include <RmlUi/Core/StyleSheetSpecification.h>
#include <spdlog/fmt/fmt.h>

#include "words.hpp"

namespace star::ui {
    using Declarations = std::vector<Declaration>;
    using Translate = void (*)(const std::string& name, const std::string& value, Declarations& into);
    using Names = std::map<std::string_view, std::string_view>;

    constexpr const char* PILL_RADIUS = "10000px";

    static bool is_any(const std::string_view word, const auto&... options) {
        return ((word == options) || ...);
    }

    static std::string renamed(const std::string& word, const Names& names) {
        const auto it = names.find(word);
        return it != names.end() ? std::string{it->second} : word;
    }

    static std::string inside(const std::string_view function) {
        const auto open = function.find('(');
        const auto close = function.rfind(')');
        return open != std::string_view::npos && close != std::string_view::npos && open < close
                   ? trimmed(function.substr(open + 1, close - open - 1))
                   : std::string{};
    }

    static bool is_color(const std::string& word) {
        Rml::Property property;
        return Rml::StyleSheetSpecification::GetParser("color")->ParseValue(property, word, {});
    }

    static bool is_length(const std::string& word) {
        Rml::Property property;
        return Rml::StyleSheetSpecification::GetParser("length_percent")->ParseValue(property, word, {});
    }

    static void keep(const std::string& name, const std::string& value, Declarations& into) {
        into.emplace_back(name, value);
    }

    static void ignore(const std::string&, const std::string&, Declarations&) {}

    static bool is_line_style(const std::string_view word) {
        return is_any(word, "solid", "dashed", "dotted", "double", "groove", "ridge", "inset", "outset");
    }

    static void translate_line(const std::string& name, const std::string& value, Declarations& into) {
        auto words = words_of(value);
        if (std::ranges::any_of(words, [](const auto& word) { return word == "none" || word == "hidden"; })) {
            into.emplace_back(name + "-width", "0px");
            return;
        }
        std::erase_if(words, is_line_style);
        std::ranges::stable_partition(words, [](const auto& word) { return is_length(word); });
        if (!words.empty())
            into.emplace_back(name, joined(words, " "));
    }

    static void translate_line_style(const std::string& name, const std::string& value, Declarations& into) {
        if (value == "none" || value == "hidden")
            into.emplace_back(replaced(name, "-style", "-width"), "0px");
    }

    static void translate_radius(const std::string& name, const std::string& value, Declarations& into) {
        auto words = words_of(value.substr(0, value.find('/')));
        for (auto& word : words)
            if (word.ends_with('%'))
                word = std::strtof(word.c_str(), nullptr) >= 50.0f ? PILL_RADIUS : word;
        into.emplace_back(name, joined(words, " "));
    }

    static void translate_logical(const std::string& name, const std::string& value, Declarations& into) {
        const bool is_inset = name.starts_with("inset");
        const bool is_inline = name.contains("-inline");
        const std::string box = is_inset ? "" : name.substr(0, name.find('-')) + "-";
        const std::string first = box + (is_inline ? "left" : "top");
        const std::string second = box + (is_inline ? "right" : "bottom");
        if (name.ends_with("-start")) {
            into.emplace_back(first, value);
        } else if (name.ends_with("-end")) {
            into.emplace_back(second, value);
        } else {
            const auto words = words_of(value);
            into.emplace_back(first, words.empty() ? value : words.front());
            into.emplace_back(second, words.empty() ? value : words.back());
        }
    }

    static void translate_alignment(const std::string& name, const std::string& value, Declarations& into) {
        static const Names NAMES{{"start", "flex-start"}, {"end", "flex-end"},   {"left", "flex-start"},
                                 {"right", "flex-end"},   {"normal", "stretch"}, {"self-start", "flex-start"},
                                 {"self-end", "flex-end"}};
        const auto wanted = renamed(value, NAMES);
        into.emplace_back(name, name == "justify-content" && wanted == "stretch" ? "flex-start" : wanted);
    }

    static std::string timing(const std::string& word) {
        static const Names NAMES{{"ease", "cubic-bezier|0.25|0.1|0.25|1"},
                                 {"ease-in", "cubic-bezier|0.42|0|1|1"},
                                 {"ease-out", "cubic-bezier|0|0|0.58|1"},
                                 {"ease-in-out", "cubic-bezier|0.42|0|0.58|1"},
                                 {"linear", "linear-in-out"},
                                 {"step-start", "steps|1|start"},
                                 {"step-end", "steps|1|end"},
                                 {"sin-ease-in", "sine-in"},
                                 {"sin-ease-out", "sine-out"},
                                 {"sin-ease-in-out", "sine-in-out"}};
        const auto arguments = split(inside(word), ',');
        if (word.starts_with("cubic-bezier(") && arguments.size() == 4)
            return "cubic-bezier|" + joined(arguments, "|");
        if (word.starts_with("steps(") && !arguments.empty()) {
            const bool is_start = arguments.size() > 1 && (arguments[1] == "start" || arguments[1] == "jump-start");
            return "steps|" + arguments[0] + (is_start ? "|start" : "|end");
        }
        return renamed(word, NAMES);
    }

    static std::string seconds(const std::string& word) {
        char* end = nullptr;
        const f32 number = std::strtof(word.c_str(), &end);
        return end != word.c_str() && std::string_view{end} == "ms" ? fmt::format("{}s", number / 1000.0f) : word;
    }

    static void translate_motion(const std::string& name, const std::string& value, Declarations& into) {
        const bool is_animation = name.starts_with("animation");
        const bool is_shorthand = name == "animation" || name == "transition";
        std::vector<std::string> motions;
        for (const auto& motion : split(value, ',')) {
            std::vector<std::string> words;
            for (const auto& word : words_of(motion)) {
                if (is_shorthand && is_animation && word == "both")
                    words.emplace_back("forwards");
                else if (!is_shorthand || !is_animation || !is_any(word, "normal", "running", "backwards"))
                    words.push_back(seconds(timing(word)));
            }
            motions.push_back(joined(words, " "));
        }
        into.emplace_back(name, joined(motions, ", "));
    }

    static std::string picture(const std::string& image, const bool is_mask) {
        return image.starts_with("url(") ? "picture(" + inside(image) + (is_mask ? ", mask)" : ")") : image;
    }

    static bool is_image(const std::string_view word) {
        return word.starts_with("url(") || word.contains("gradient(");
    }

    static void translate_images(const std::string& name, const std::string& value, Declarations& into) {
        const bool is_mask = name == "mask-image";
        auto images = split(value, ',');
        for (auto& image : images)
            image = picture(image, is_mask);
        into.emplace_back(is_mask ? name : "decorator", joined(images, ", "));
    }

    static void translate_layers(const std::string& name, const std::string& value, Declarations& into) {
        const bool is_mask = name == "mask";
        const std::string prefix = is_mask ? "mask" : "background";
        std::vector<std::string> images;
        std::string color, position, size, repeat;
        const auto add = [](std::string& list, const std::string& word) { list += (list.empty() ? "" : " ") + word; };
        for (const auto& layer : split(value, ',')) {
            bool is_size = false;
            for (const auto& word : words_of(replaced(layer, "/", " / "))) {
                if (is_image(word))
                    images.push_back(picture(replaced(word, " / ", "/"), is_mask));
                else if (word == "/")
                    is_size = true;
                else if (word.contains("repeat"))
                    add(repeat, word);
                else if (is_any(word, "scroll", "fixed", "local", "border-box", "padding-box", "content-box", "none"))
                    continue;
                else if (is_any(word, "left", "right", "top", "bottom", "center", "cover", "contain", "auto") ||
                         is_length(word))
                    add(is_size ? size : position, word);
                else
                    color = word;
            }
        }
        if (images.empty() && (value.contains("var(") || !color.empty())) {
            into.emplace_back(is_mask ? "mask-image" : "background-color", color.empty() ? value : color);
            return;
        }
        if (!is_mask)
            into.emplace_back("background-color", color.empty() ? "transparent" : color);
        into.emplace_back(is_mask ? "mask-image" : "decorator", images.empty() ? "none" : joined(images, ", "));
        if (!position.empty())
            into.emplace_back(prefix + "-position", position);
        if (!size.empty())
            into.emplace_back(prefix + "-size", size);
        if (!repeat.empty())
            into.emplace_back(prefix + "-repeat", repeat);
    }

    static void translate_filter(const std::string& name, const std::string& value, Declarations& into) {
        auto filters = words_of(value);
        for (auto& filter : filters) {
            if (!filter.starts_with("drop-shadow("))
                continue;
            auto words = words_of(inside(filter));
            std::ranges::stable_partition(words, [](const auto& word) { return !is_length(word); });
            if (!words.empty() && is_length(words.front()))
                words.insert(words.begin(), "black");
            filter = "drop-shadow(" + joined(words, " ") + ")";
        }
        into.emplace_back(name, joined(filters, " "));
    }

    static void translate_blend(const std::string& name, const std::string& value, Declarations& into) {
        into.emplace_back(name, value == "normal" ? "none" : "mix-blend(" + value + ")");
    }

    static void translate_transform(const std::string& name, const std::string& value, Declarations& into) {
        auto steps = words_of(value);
        for (auto& step : steps)
            if (step.starts_with("translate(") && split(inside(step), ',').size() == 1)
                step = "translateX(" + inside(step) + ")";
        into.emplace_back(name, joined(steps, " "));
    }

    static void translate_family(const std::string& name, const std::string& value, Declarations& into) {
        const auto families = split(value, ',');
        const auto wanted = std::ranges::find_if_not(families, [](const std::string& family) {
            return is_any(family, "serif", "sans-serif", "monospace", "cursive", "fantasy", "system-ui");
        });
        if (wanted != families.end())
            into.emplace_back(name, *wanted);
    }

    static void translate_ratio(const std::string& name, const std::string& value, Declarations& into) {
        auto ratio = value;
        std::erase_if(ratio, [](const char letter) { return letter == ' '; });
        into.emplace_back(name, ratio.starts_with("auto") && ratio.size() > 4 ? ratio.substr(4) : ratio);
    }

    static void translate_opacity(const std::string& name, const std::string& value, Declarations& into) {
        into.emplace_back(name, value.ends_with('%') ? fmt::format("{}", std::strtof(value.c_str(), nullptr) / 100.0f)
                                                     : value);
    }

    static void translate_text_line(const std::string&, const std::string& value, Declarations& into) {
        for (const auto& word : words_of(value))
            if (is_any(word, "none", "underline", "overline", "line-through"))
                into.emplace_back("text-decoration", word);
        if (into.empty())
            into.emplace_back("text-decoration", value);
    }

    static void translate_wrap(const std::string&, const std::string& value, Declarations& into) {
        into.emplace_back("word-break", value == "normal" ? "normal" : "break-word");
    }

    static void translate_flex(const std::string& name, const std::string& value, Declarations& into) {
        into.emplace_back(name, value == "initial" ? "0 1 auto" : value == "auto" ? "1 1 auto" : value);
    }

    static void translate_word(const std::string& name, const std::string& value, Declarations& into) {
        static const std::map<std::string_view, Names> WORDS{
            {"overflow", {{"clip", "hidden"}, {"overlay", "auto"}}},
            {"overflow-x", {{"clip", "hidden"}, {"overlay", "auto"}}},
            {"overflow-y", {{"clip", "hidden"}, {"overlay", "auto"}}},
            {"pointer-events", {{"all", "auto"}, {"visible", "auto"}}},
            {"text-align", {{"start", "left"}, {"end", "right"}}},
            {"line-height", {{"normal", "1.2"}}},
            {"font-weight", {{"bolder", "bold"}, {"lighter", "300"}}},
            {"image-rendering", {{"crisp-edges", "pixelated"}, {"smooth", "auto"}}},
        };
        into.emplace_back(name, renamed(value, WORDS.at(name)));
    }

    static void translate_alias(const std::string& name, const std::string& value, Declarations& into) {
        static const Names NAMES{{"background-image-tint", "background-tint"},
                                 {"-webkit-text-stroke", "text-stroke"},
                                 {"font-color", "color"},
                                 {"-webkit-backdrop-filter", "backdrop-filter"},
                                 {"-webkit-mask-image", "mask-image"}};
        translate_declaration(renamed(name, NAMES), value, into);
    }

    static const std::map<std::string_view, Translate>& translations() {
        static const auto TABLE = [] {
            std::map<std::string_view, Translate> table{
                {"background", translate_layers},
                {"mask", translate_layers},
                {"background-image", translate_images},
                {"mask-image", translate_images},
                {"filter", translate_filter},
                {"backdrop-filter", translate_filter},
                {"mix-blend-mode", translate_blend},
                {"transform", translate_transform},
                {"font-family", translate_family},
                {"aspect-ratio", translate_ratio},
                {"opacity", translate_opacity},
                {"text-decoration", translate_text_line},
                {"text-decoration-line", translate_text_line},
                {"overflow-wrap", translate_wrap},
                {"word-wrap", translate_wrap},
                {"flex", translate_flex},
            };
            const auto use = [&table](const Translate translate, const auto... names) {
                (table.emplace(names, translate), ...);
            };
            use(translate_line, "border", "border-top", "border-right", "border-bottom", "border-left", "outline");
            use(translate_line_style, "border-style", "border-top-style", "border-right-style", "border-bottom-style",
                "border-left-style", "outline-style");
            use(translate_radius, "border-radius", "border-top-left-radius", "border-top-right-radius",
                "border-bottom-right-radius", "border-bottom-left-radius");
            use(translate_logical, "margin-inline", "margin-inline-start", "margin-inline-end", "margin-block",
                "margin-block-start", "margin-block-end", "padding-inline", "padding-inline-start",
                "padding-inline-end", "padding-block", "padding-block-start", "padding-block-end", "inset-inline",
                "inset-inline-start", "inset-inline-end", "inset-block", "inset-block-start", "inset-block-end");
            use(translate_alignment, "justify-content", "align-items", "align-self", "align-content");
            use(translate_motion, "animation", "animation-duration", "animation-delay", "animation-timing-function",
                "transition", "transition-duration", "transition-delay", "transition-timing-function");
            use(translate_word, "overflow", "overflow-x", "overflow-y", "pointer-events", "text-align", "line-height",
                "font-weight", "image-rendering");
            use(translate_alias, "background-image-tint", "-webkit-text-stroke", "font-color",
                "-webkit-backdrop-filter", "-webkit-mask-image");
            use(ignore, "user-select", "-webkit-user-select", "will-change", "isolation", "appearance", "font-smooth",
                "-webkit-font-smoothing", "touch-action", "backface-visibility", "text-rendering",
                "background-attachment", "background-origin", "scrollbar-width", "scrollbar-color", "scrollbar-gutter",
                "text-decoration-skip-ink", "font-variant-numeric");
            return table;
        }();
        return TABLE;
    }

    static std::string with_known_units(const std::string& value) {
        auto result = value;
        for (const auto* unit : {"dvh", "svh", "lvh", "dvw", "svw", "lvw"})
            if (result.contains(unit))
                result = replaced(result, unit, unit + 1);
        return result;
    }

    void translate_declaration(const std::string& name, const std::string& value, std::vector<Declaration>& into) {
        const auto it = translations().find(name);
        if (it == translations().end() || is_any(value, "inherit", "initial", "unset", "revert")) {
            keep(name == "background" ? "background-color" : name, with_known_units(value), into);
            return;
        }
        it->second(name, with_known_units(value), into);
    }
} // namespace star::ui
