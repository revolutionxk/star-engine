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
using scripting::ScreenEvent;
using scripting::ScriptContact;
using scripting::ScriptTouch;
using scripting::Volume;

template<typename T>
struct Same {};

static std::string name_in_csharp(Same<void>) {
    return "void";
}

static std::string name_in_csharp(Same<i32>) {
    return "int";
}

static std::string name_in_csharp(Same<u32>) {
    return "uint";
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

static std::string name_in_csharp(Same<PackedVector4>) {
    return "Color";
}

static std::string name_in_csharp(Same<Quaternion>) {
    return "Quaternion";
}

static std::string name_in_csharp(Same<RayHit>) {
    return "RawHit";
}

static std::string name_in_csharp(Same<platform::Insets>) {
    return "Edges";
}

static std::string name_in_csharp(Same<ScriptTouch>) {
    return "RawTouch";
}

static std::string name_in_csharp(Same<Volume>) {
    return "RawVolume";
}

static std::string name_in_csharp(Same<ecs::Chunk>) {
    return "RawChunk";
}

static std::string name_in_csharp(Same<ScreenEvent>) {
    return "RawUiEvent";
}

static std::string name_in_csharp(Same<audio::VoiceSettings>) {
    return "RawVoice";
}

static std::string name_in_csharp(Same<audio::MixerSettings>) {
    return "RawMixer";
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
        {typeid(bool), "bool"},       {typeid(i32), "int"},
        {typeid(u32), "uint"},        {typeid(u8), "byte"},
        {typeid(f32), "float"},       {typeid(f64), "double"},
        {typeid(Vector2), "Vector2"}, {typeid(Vector3), "Vector3"},
        {typeid(Vector4), "Vector4"}, {typeid(Quaternion), "Quaternion"},
    };
    const auto it = types.find(field.value_type);
    if (it == types.end())
        return {};
    return it->second == "Vector4" && field.has_attr<reflection::attr::Color>() ? "Color" : it->second;
}

static std::ptrdiff_t offset_of(const reflection::RuntimeTypeInfo& type, const reflection::RuntimeField& field) {
    return static_cast<const std::byte*>(field.get(type.defaults.get()).data) -
           static_cast<const std::byte*>(type.defaults.get());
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
        std::string summary;
        if (const auto tip = field.find_attr<reflection::attr::Tooltip>())
            summary = fmt::format("\n    /// <summary>{}</summary>", escape_xml(tip->text));

        if (field.value_type == typeid(std::string)) {
            code += summary +
                    fmt::format("\n    public string {0} {{ get => Text(\"{1}\"); set => SetText(\"{1}\", value); }}\n",
                                member, field.key);
            continue;
        }
        const auto kind = field.enum_labels.empty() ? value_type(field) : name + member;
        if (kind.empty())
            continue;
        if (!field.enum_labels.empty())
            enums += write_enum(kind, field);
        const auto offset = offset_of(type, field);
        code += summary + fmt::format("\n    public ref {0} {1} => ref *({0}*)Field({2});\n", kind, member, offset);
    }
    return code + "}\n" + enums;
}

static std::string write_data(const reflection::RuntimeTypeInfo& type) {
    std::string code = fmt::format("\n/// <summary>The plain values of a {0}, for queries.</summary>\n"
                                   "[EngineData(\"{0}\")]\n[StructLayout(LayoutKind.Explicit, Size = {1})]\n"
                                   "public unsafe struct {0}Data : IComponent\n{{\n",
                                   type.name, type.size);
    std::vector<bool> is_used(type.size);
    std::set<std::string> used;
    for (const auto& field : type.fields) {
        if (field.has_attr<reflection::attr::HideInEditor>())
            continue;
        const auto short_name = pascal_case(field.label);
        const auto member = used.insert(short_name).second ? short_name : pascal_case(field.key);
        const auto kind = field.enum_labels.empty() ? value_type(field) : std::string{type.name} + member;
        if (kind.empty())
            continue;
        const auto offset = offset_of(type, field);
        std::fill_n(is_used.begin() + offset, field.size, true);
        code += fmt::format("    [FieldOffset({})] public {} {};\n", offset, kind, member);
    }
    for (std::size_t start = 0; start < type.size; ++start) {
        if (is_used[start])
            continue;
        const auto end = std::find(is_used.begin() + static_cast<std::ptrdiff_t>(start), is_used.end(), true);
        const auto length = static_cast<std::size_t>(end - is_used.begin()) - start;
        code += fmt::format("    [FieldOffset({0})] private fixed byte _rest{0}[{1}];\n", start, length);
        start += length;
    }
    return code + "}\n";
}

static std::string repeat(const int count, const std::string_view separator, const auto& write) {
    std::string text;
    for (int i = 1; i <= count; ++i)
        text += (i > 1 ? std::string{separator} : std::string{}) + write(std::to_string(i));
    return text;
}

static std::string write_queries() {
    std::string code = "#nullable enable\nusing Star.Runtime;\n\nnamespace Star;\n";
    std::string for_systems;
    std::string for_everyone;
    for (int count = 1; count <= static_cast<int>(ecs::Chunk::MAX_COLUMNS); ++count) {
        const auto types = repeat(count, ", ", [](const auto& i) { return "T" + i; });
        const auto rules = repeat(count, " ", [](const auto& i) { return "where T" + i + " : unmanaged, IComponent"; });
        const auto parameters = repeat(count, ", ", [](const auto& i) { return "ref T" + i + " c" + i; });
        const auto columns = repeat(count, " ", [](const auto& i) {
            return fmt::format("var c{0} = (T{0}*)chunk.Columns[{1}];", i, std::stoi(i) - 1);
        });
        const auto row = repeat(count, ", ", [](const auto& i) { return "ref c" + i + "[i]"; });
        const auto ids = repeat(count, ", ", [](const auto& i) { return "ComponentId<T" + i + ">.Value"; });
        code += fmt::format(R"(
public delegate void Each<{0}>({1}) {2};

public delegate void EachEntity<{0}>(EntityId entity, {1}) {2};

/// <summary>Every entity that has these components.</summary>
public readonly unsafe struct Query<{0}> {2}
{{
    private static readonly QueryShape Base = new([{3}], [], {4});

    private readonly QueryShape? _shape;

    private Query(QueryShape shape) => _shape = shape;

    private QueryShape Shape => _shape ?? Base;

    public int Count => Shape.Count();

    /// <summary>Only entities that also have this one.</summary>
    public Query<{0}> With<T>() where T : unmanaged, IComponent => new(Shape.Also(ComponentId<T>.Value, true));

    /// <summary>Only entities that do not have this one.</summary>
    public Query<{0}> Without<T>() where T : unmanaged, IComponent => new(Shape.Also(ComponentId<T>.Value, false));

    /// <summary>Runs for each entity. The values are the ones in the scene, so writing to them changes it.</summary>
    public void Each(Each<{0}> work)
    {{
        using var walk = Shape.Walk();
        foreach (ref readonly var chunk in walk.Chunks)
        {{
            {5}
            for (var i = 0; i < chunk.Count; ++i)
                work({6});
        }}
    }}

    /// <summary>Runs for each entity, and tells which one it is.</summary>
    public void Each(EachEntity<{0}> work)
    {{
        using var walk = Shape.Walk();
        foreach (ref readonly var chunk in walk.Chunks)
        {{
            {5}
            for (var i = 0; i < chunk.Count; ++i)
                work(new EntityId(chunk.Entities[i]), {6});
        }}
    }}

    /// <summary>Runs on every core at the same time. The work may only touch the values it receives.</summary>
    public void EachParallel(Each<{0}> work)
    {{
        using var walk = Shape.Walk();
        walk.Split((chunk, from, to) =>
        {{
            {5}
            for (var i = from; i < to; ++i)
                work({6});
        }});
    }}
}}
)",
                            types, parameters, rules, ids, count, columns, row);
        const auto maker = fmt::format("static Query<{0}> Query<{0}>() {1} => default;\n", types, rules);
        for_systems += "    protected " + maker;
        for_everyone += "    public " + maker;
    }
    return code + "\npublic abstract partial class GameSystem\n{\n" + for_systems + "}\n" +
           "\npublic static unsafe partial class Scene\n{\n" + for_everyone + "}\n";
}

static std::string write_components() {
    const auto& registry = reflection::TypeRegistry::instance();
    std::map<std::string_view, const reflection::RuntimeTypeInfo*> sorted;
    for (const auto& type : registry.all_types())
        if (const auto* storage = registry.extension<ecs::EcsComponentInfo>(type.id);
            storage &&
            !ecs::has_flag(storage->flags, ecs::RegistrationFlags::Hidden | ecs::RegistrationFlags::Internal))
            sorted.emplace(type.name, &type);
    std::string code = "using System.Runtime.InteropServices;\nusing Star.Runtime;\n\nnamespace Star;\n";
    for (const auto& [name, type] : sorted) {
        code += write_component(*type);
        if (type->is_plain && !type->fields.empty())
            code += write_data(*type);
    }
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
    const bool is_written = save(folder / "Functions.g.cs", write_functions()) &&
                            save(folder / "Components.g.cs", write_components()) &&
                            save(folder / "Queries.g.cs", write_queries());
    return is_written ? 0 : 1;
}
