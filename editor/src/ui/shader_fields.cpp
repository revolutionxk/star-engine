#include "shader_fields.hpp"

#include <cctype>

#include "../core/asset_kinds.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::editor {
    static std::string label_of(const std::string& name) {
        std::string label;
        for (const char c : name.substr(name.find('_') + 1)) {
            const auto byte = static_cast<unsigned char>(c);
            if (std::isupper(byte) && !label.empty())
                label += ' ';
            label += label.empty() ? static_cast<char>(std::toupper(byte)) : static_cast<char>(std::tolower(byte));
        }
        return label;
    }

    void add_shader_fields(PropertyList& list, resources::ResourceManager& resources,
                           const Handle<resources::Shader> shader, std::function<resources::ShaderInputs*()> inputs,
                           const Edit& edit) {
        using Kind = resources::ShaderParameter::Kind;
        const auto* asset = resources.get(shader);
        if (!asset)
            return;

        for (const auto& parameter : asset->parameters) {
            const auto label = label_of(parameter.name);
            if (parameter.is_texture()) {
                const auto use =
                    parameter.kind == Kind::ColorTexture ? resources::TextureUse::Color : resources::TextureUse::Data;
                list.add_asset(label, "image",
                               [&resources, inputs, parameter] {
                                   const auto* taken = inputs();
                                   return taken ? resources.id_of(taken->image_of(parameter)).name : std::string{};
                               },
                               {.accept =
                                    [&resources, inputs, parameter, use, edit](const std::string& name) {
                                        const auto texture = resources.load_texture({.name = name}, use);
                                        auto* taken = inputs();
                                        if (!texture || !taken)
                                            return;
                                        edit.begin();
                                        taken->set(parameter.name, *texture);
                                        edit.commit();
                                    },
                                .fits = is_picture});
                continue;
            }

            const Binding<Vector4> value{.get =
                                             [inputs, parameter] {
                                                 const auto* taken = inputs();
                                                 return taken ? taken->value_of(parameter) : parameter.initial;
                                             },
                                         .set =
                                             [inputs, parameter](const Vector4& wanted) {
                                                 if (auto* taken = inputs())
                                                     taken->set(parameter.name, wanted);
                                             }};
            auto& property = parameter.kind == Kind::Color ? list.add_color(label, value, true, edit)
                                                           : list.add_vector(label, value, parameter.numbers,
                                                                             {.step = 0.01f, .decimals = 2}, edit);
            property.is_changed = [value, parameter] { return value.get() != parameter.initial; };
            property.reset = [value, parameter, edit] {
                edit.begin();
                value.set(parameter.initial);
                edit.commit();
            };
        }
    }
} // namespace star::editor
