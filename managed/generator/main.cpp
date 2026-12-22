#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <type_traits>
#include <vector>

#include <spdlog/fmt/fmt.h>

#include "scripting/managed_functions.hpp"
#include "scripting/native_functions.hpp"
#include "star/runtime/components.hpp"

using namespace star;
using scripting::RayHit;
using scripting::Receive;
using scripting::ScriptContact;

template<typename T>
struct Same {};

static std::string name_in_csharp(Same<void>) {
    return "void";
}

static std::string name_in_csharp(Same<i32>) {
    return "int";
}

static std::string name_in_csharp(Same<u64>) {
    return "ulong";
}

static std::string name_in_csharp(Same<u8>) {
    return "byte";
}

static std::string name_in_csharp(Same<char>) {
    return "byte";
}

static std::string name_in_csharp(Same<f32>) {
    return "float";
}

static std::string name_in_csharp(Same<Vector2>) {
    return "Vector2";
}

static std::string name_in_csharp(Same<Vector3>) {
    return "Vector3";
}

static std::string name_in_csharp(Same<Quaternion>) {
    return "Quaternion";
}

static std::string name_in_csharp(Same<RayHit>) {
    return "RawHit";
}

static std::string name_in_csharp(Same<ScriptContact>) {
    return "RawContact";
}

template<typename Result, typename... Arguments>
static std::string name_in_csharp(Same<Result(Arguments...)>);

template<typename T>
static std::string name_in_csharp(Same<T*>) {
    if constexpr (std::is_function_v<T>)
        return name_in_csharp(Same<T>{});
    else
        return name_in_csharp(Same<std::remove_const_t<T>>{}) + "*";
}

template<typename Result, typename... Arguments>
static std::string name_in_csharp(Same<Result(Arguments...)>) {
    std::string list;
    ((list += name_in_csharp(Same<Arguments>{}) + ", "), ...);
    return "delegate* unmanaged[Cdecl]<" + list + name_in_csharp(Same<Result>{}) + ">";
}

static std::string pascal_case(const std::string_view text) {
    std::string name;
    bool starts_word = true;
    for (const char letter : text) {
        const auto code = static_cast<unsigned char>(letter);
        if (!std::isalnum(code)) {
            starts_word = true;
            continue;
        }
        name += starts_word ? static_cast<char>(std::toupper(code)) : letter;
        starts_word = false;
    }
    return name;
}

static std::string escape_xml(const std::string_view text) {
    std::string escaped;
    for (const char letter : text)
        escaped += letter == '&' ? "&amp;" : letter == '<' ? "&lt;" : letter == '>' ? "&gt;" : std::string{letter};
    return escaped;
}

static std::string write_functions() {
    std::string code = "namespace Star.Runtime;\n\ninternal unsafe struct NativeFunctions\n{\n";
#define STAR_NATIVE(name, ...)                                                                                         \
    code += fmt::format("    public {} {};\n", name_in_csharp(Same<__VA_ARGS__>{}), pascal_case(#name));
#include "scripting/native_functions.inl"
#undef STAR_NATIVE
    code += "}\n\ninternal unsafe struct ManagedFunctions\n{\n";
#define STAR_POINTER(name, ...)                                                                                        \
    code += fmt::format("    public {} {};\n", name_in_csharp(Same<__VA_ARGS__>{}), pascal_case(#name));
    STAR_MANAGED_FUNCTIONS(STAR_POINTER)
#undef STAR_POINTER
    return code + "}\n";
}

static std::string write_enum(const std::string& name, const reflection::RuntimeField& field) {
    std::string code = fmt::format("\npublic enum {} : {}\n{{\n", name, field.size == 1 ? "byte" : "int");
    for (const auto label : field.enum_labels)
        code += "    " + pascal_case(label) + ",\n";
    return code + "}\n";
}

static std::string value_type(const reflection::RuntimeField& field) {
    static const std::map<std::type_index, std::string> types{
        {typeid(bool), "bool"},       {typeid(i32), "int"},         {typeid(u32), "uint"},
        {typeid(f32), "float"},       {typeid(f64), "double"},      {typeid(Vector2), "Vector2"},
        {typeid(Vector3), "Vector3"}, {typeid(Vector4), "Vector4"}, {typeid(Quaternion), "Quaternion"},
    };
    const auto it = types.find(field.value_type);
    if (it == types.end())
        return {};
    return it->second == "Vector4" && field.has_attr<reflection::attr::Color>() ? "Color" : it->second;
}

static std::string write_component(const reflection::RuntimeTypeInfo& type) {
    const std::string name{type.name};
    std::string enums;
    std::string code = fmt::format("\npublic sealed unsafe partial class {} : Component\n{{\n", name);
    code += fmt::format("    internal const ulong Id = {:#018x};\n\n    internal override ulong TypeId => Id;\n",
                        type.id.value());

    std::set<std::string> used{name};
    for (const auto& field : type.fields) {
        if (field.has_attr<reflection::attr::HideInEditor>())
            continue;
        const auto short_name = pascal_case(field.label);
        const auto member = used.insert(short_name).second ? short_name : pascal_case(field.key);
        if (const auto tip = field.find_attr<reflection::attr::Tooltip>())
            code += fmt::format("\n    /// <summary>{}</summary>", escape_xml(tip->text));

        if (field.value_type == typeid(std::string)) {
            code += fmt::format("\n    public string {0} {{ get => Text(\"{1}\"); set => SetText(\"{1}\", value); }}\n",
                                member, field.key);
            continue;
        }
        const auto kind = field.enum_labels.empty() ? value_type(field) : name + member;
        if (kind.empty())
            continue;
        if (!field.enum_labels.empty())
            enums += write_enum(kind, field);
        const auto offset = static_cast<const std::byte*>(field.get(type.defaults.get()).data) -
                            static_cast<const std::byte*>(type.defaults.get());
        code += fmt::format("\n    public ref {0} {1} => ref *({0}*)Field({2});\n", kind, member, offset);
    }
    return code + "}\n" + enums;
}

static std::string write_components() {
    const auto& registry = reflection::TypeRegistry::instance();
    std::map<std::string_view, const reflection::RuntimeTypeInfo*> sorted;
    for (const auto& type : registry.all_types())
        if (const auto* storage = registry.extension<ecs::EcsComponentInfo>(type.id);
            storage && !ecs::has_flag(storage->flags, ecs::RegistrationFlags::Hidden))
            sorted.emplace(type.name, &type);
    std::string code = "namespace Star;\n";
    for (const auto& [name, type] : sorted)
        code += write_component(*type);
    return code;
}

static bool save(const std::filesystem::path& file, const std::string& code) {
    std::ofstream out{file, std::ios::binary};
    out << code;
    return static_cast<bool>(out);
}

int main(const int count, char** arguments) {
    if (count != 2) {
        std::cerr << "usage: star_bindings <folder>\n";
        return 1;
    }
    const std::filesystem::path folder{arguments[1]};
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    const bool is_written =
        save(folder / "Functions.g.cs", write_functions()) && save(folder / "Components.g.cs", write_components());
    return is_written ? 0 : 1;
}
