#include "picture_decorator.hpp"

#include <algorithm>
#include <array>
#include <string>

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementUtilities.h>
#include <RmlUi/Core/Geometry.h>
#include <RmlUi/Core/MeshUtilities.h>
#include <RmlUi/Core/PropertyDefinition.h>
#include <RmlUi/Core/PropertyParser.h>
#include <RmlUi/Core/RenderManager.h>
#include <RmlUi/Core/StyleSheetSpecification.h>

#include "star/core/types.hpp"
#include "words.hpp"

namespace star::ui {
    using Rml::Vector2f;

    constexpr int SMOOTH = 0;
    constexpr int PIXELATED = 1;

    struct Drawn {
        Rml::Geometry geometry;
        int texture{SMOOTH};
    };

    class PictureDecorator final : public Rml::Decorator {
      public:
        PictureDecorator(const Rml::Texture smooth, const Rml::Texture pixelated, const bool is_mask)
            : m_prefix(is_mask ? "mask" : "background") {
            AddTexture(smooth);
            AddTexture(pixelated);
        }

        Rml::DecoratorDataHandle GenerateElementData(Rml::Element* element, Rml::BoxArea area) const override;

        void ReleaseElementData(const Rml::DecoratorDataHandle data) const override {
            delete reinterpret_cast<Drawn*>(data);
        }

        void RenderElement(Rml::Element* element, const Rml::DecoratorDataHandle data) const override {
            const auto& drawn = *reinterpret_cast<Drawn*>(data);
            drawn.geometry.Render(element->GetAbsoluteOffset(Rml::BoxArea::Border), GetTexture(drawn.texture));
        }

      private:
        [[nodiscard]] std::vector<std::string> words(Rml::Element& element, const char* property) const;

        const char* m_prefix;
    };

    static f32 length_of(Rml::Element& element, const std::string& word, const f32 whole) {
        Rml::Property property;
        if (!Rml::StyleSheetSpecification::GetParser("length_percent")->ParseValue(property, word, {}))
            return 0.0f;
        return element.ResolveNumericValue(property.GetNumericValue(), whole);
    }

    static Vector2f size_of(Rml::Element& element, const std::vector<std::string>& words, const Vector2f natural,
                            const Vector2f room) {
        const auto first = words.empty() ? std::string{"auto"} : words.front();
        const auto ratio = Vector2f{room.x / natural.x, room.y / natural.y};
        if (first == "cover")
            return natural * std::max(ratio.x, ratio.y);
        if (first == "contain")
            return natural * std::min(ratio.x, ratio.y);
        const auto second = words.size() > 1 ? words[1] : std::string{"auto"};
        const bool has_width = first != "auto";
        const bool has_height = second != "auto";
        Vector2f size = natural;
        if (has_width)
            size.x = length_of(element, first, room.x);
        if (has_height)
            size.y = length_of(element, second, room.y);
        if (has_width && !has_height)
            size.y = size.x * natural.y / natural.x;
        if (has_height && !has_width)
            size.x = size.y * natural.x / natural.y;
        return size;
    }

    static Vector2f place_of(Rml::Element& element, const std::vector<std::string>& words, const Vector2f left) {
        Vector2f place{0.0f, left.y * (words.size() == 1 ? 0.5f : 0.0f)};
        const auto side = [&](const std::string& word, const f32 whole) {
            if (word == "center")
                return whole * 0.5f;
            if (word == "right" || word == "bottom")
                return whole;
            return word == "left" || word == "top" ? 0.0f : length_of(element, word, whole);
        };
        const auto is_vertical = [](const std::string& word) { return word == "top" || word == "bottom"; };
        if (words.size() == 1) {
            if (is_vertical(words[0]))
                place = {left.x * 0.5f, side(words[0], left.y)};
            else
                place.x = side(words[0], left.x);
        } else if (words.size() > 1) {
            const bool is_swapped = is_vertical(words[0]) || words[1] == "left" || words[1] == "right";
            place = {side(words[is_swapped ? 1 : 0], left.x), side(words[is_swapped ? 0 : 1], left.y)};
        }
        return place;
    }

    std::vector<std::string> PictureDecorator::words(Rml::Element& element, const char* property) const {
        const auto* value = element.GetProperty(std::string{m_prefix} + "-" + property);
        return value ? words_of(value->Get<Rml::String>()) : std::vector<std::string>{};
    }

    Rml::DecoratorDataHandle PictureDecorator::GenerateElementData(Rml::Element* element,
                                                                   const Rml::BoxArea area) const {
        const auto* rendering = element->GetProperty(Rml::PropertyId::ImageRendering);
        const int picked = rendering && rendering->Get<int>() == PIXELATED ? PIXELATED : SMOOTH;
        const auto texture = GetTexture(picked);
        const auto dimensions = Vector2f{texture.GetDimensions()};
        const auto box = element->GetRenderBox(area);
        const auto room = box.GetFillSize();
        const auto corner = box.GetFillOffset();
        if (dimensions.x <= 0.0f || dimensions.y <= 0.0f || room.x <= 0.0f || room.y <= 0.0f)
            return INVALID_DECORATORDATAHANDLE;

        const auto natural = dimensions * Rml::ElementUtilities::GetDensityIndependentPixelRatio(element);
        const auto size = Rml::Math::Max(size_of(*element, words(*element, "size"), natural, room), Vector2f{1.0f});
        const auto start = place_of(*element, words(*element, "position"), room - size);
        const auto ways = words(*element, "repeat");
        const auto repeats = [&ways](const std::size_t axis, const char* only) {
            const auto& way = ways.empty() ? std::string{"repeat"} : ways[std::min(axis, ways.size() - 1)];
            return ways.size() == 1 && way.starts_with("repeat-") ? way == only : way != "no-repeat";
        };

        const bool repeats_x = repeats(0, "repeat-x");
        const bool repeats_y = repeats(1, "repeat-y");
        const Vector2f low{repeats_x ? 0.0f : std::max(start.x, 0.0f), repeats_y ? 0.0f : std::max(start.y, 0.0f)};
        const Vector2f high{repeats_x ? room.x : std::min(start.x + size.x, room.x),
                            repeats_y ? room.y : std::min(start.y + size.y, room.y)};
        if (high.x <= low.x || high.y <= low.y)
            return INVALID_DECORATORDATAHANDLE;

        const auto& computed = element->GetComputedValues();
        const auto* tint = element->GetProperty(Rml::PropertyId::BackgroundTint);
        const auto color = (tint ? tint->Get<Rml::Colourb>() : Rml::Colourb{}).ToPremultiplied(computed.opacity());
        const auto inset = Vector2f{0.5f / dimensions.x, 0.5f / dimensions.y};
        const auto seen_at = [&](const Vector2f place) {
            Vector2f seen{(place.x - start.x) / size.x, (place.y - start.y) / size.y};
            if (!repeats_x)
                seen.x = std::clamp(seen.x, inset.x, 1.0f - inset.x);
            if (!repeats_y)
                seen.y = std::clamp(seen.y, inset.y, 1.0f - inset.y);
            return seen;
        };

        Rml::Mesh mesh;
        if (low == Vector2f{} && high == room) {
            Rml::MeshUtilities::GenerateBackground(mesh, box, color);
            for (auto& vertex : mesh.vertices)
                vertex.tex_coord = seen_at(vertex.position - corner);
        } else {
            Rml::MeshUtilities::GenerateQuad(mesh, corner + low, high - low, color, seen_at(low), seen_at(high));
        }
        auto* drawn = new Drawn{element->GetRenderManager()->MakeGeometry(std::move(mesh)), picked};
        return reinterpret_cast<Rml::DecoratorDataHandle>(drawn);
    }

    PictureInstancer::PictureInstancer() {
        m_source = RegisterProperty("source", "").AddParser("string").GetId();
        m_use = RegisterProperty("use", "background").AddParser("keyword", "background, mask").GetId();
        RegisterShorthand("decorator", "source, use?", Rml::ShorthandType::RecursiveCommaSeparated);
    }

    Rml::SharedPtr<Rml::Decorator>
    PictureInstancer::InstanceDecorator(const Rml::String&, const Rml::PropertyDictionary& properties,
                                        const Rml::DecoratorInstancerInterface& interface) {
        const auto source = properties.GetProperty(m_source)->Get<Rml::String>();
        return Rml::MakeShared<PictureDecorator>(interface.GetTexture(source),
                                                 interface.GetTexture(source + ".pixelated"),
                                                 properties.GetProperty(m_use)->Get<int>() == 1);
    }
} // namespace star::ui
