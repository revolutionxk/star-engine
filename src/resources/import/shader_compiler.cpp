#include "star/resources/import/shader_compiler.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <future>
#include <regex>
#include <sstream>

#include "star/core/file.hpp"
#include "star/core/hash.hpp"
#include "star/core/platform.hpp"
#include "star/core/uuid.hpp"
#include "star/platform/system.hpp"

namespace star::resources {
    using graphics::ShaderLanguage;

    struct ShaderPart {
        const char* interpolants;
        const char* before;
        const char* pass;
    };

    struct PassParts {
        ShaderPass pass;
        ShaderPart vertex;
        ShaderPart fragment;
    };

    constexpr const char* NO_DERIVATIVES = "#undef texture2D\n#undef dFdx\n#undef dFdy\n#undef fwidth\n"
                                           "#define texture2D(_sampler, _uv) texture2DLod(_sampler, _uv, 0.0)\n"
                                           "#define dFdx(_x) ((_x) * 0.0)\n#define dFdy(_x) ((_x) * 0.0)\n"
                                           "#define fwidth(_x) ((_x) * 0.0)\n";
    constexpr ShaderPart SURFACE_VERTEX{
        "$input a_position, a_normal, a_tangent, a_texcoord0, a_indices, a_weight, i_data0, i_data1, i_data2, i_data3\n"
        "$output v_position, v_normal, v_tangent, v_texcoord0, v_object, v_curClip, "
        "v_prevClip, v_color0\n",
        NO_DERIVATIVES, "surface_vertex.sh"};
    constexpr ShaderPart SHADOW_VERTEX{
        "$input a_position, a_normal, a_texcoord0, a_indices, a_weight, i_data0, i_data1, i_data2, i_data3\n"
        "$output v_texcoord0, v_object, v_color0\n",
        NO_DERIVATIVES, "shadow_vertex.sh"};
    constexpr const char* SURFACE_PIXEL =
        "$input v_position, v_normal, v_tangent, v_texcoord0, v_object, v_curClip, v_prevClip, v_color0\n";
    constexpr const char* SHADOW_PIXEL = "$input v_texcoord0, v_object, v_color0\n";

    constexpr std::array SURFACE_PASSES{
        PassParts{ShaderPass::Color, SURFACE_VERTEX, {SURFACE_PIXEL, "", "color.sh"}},
        PassParts{ShaderPass::Geometry, SURFACE_VERTEX, {SURFACE_PIXEL, "", "geometry.sh"}},
        PassParts{ShaderPass::GeometryMasked, SURFACE_VERTEX, {SURFACE_PIXEL, "#define MASKED\n", "geometry.sh"}},
        PassParts{ShaderPass::Shadow, SHADOW_VERTEX, {SHADOW_PIXEL, "", "shadow_solid.sh"}},
        PassParts{ShaderPass::ShadowMasked, SHADOW_VERTEX, {SHADOW_PIXEL, "", "shadow.sh"}},
    };
    constexpr std::array EFFECT_PASSES{
        PassParts{ShaderPass::Effect,
                  {"$input a_position\n$output v_texcoord0\n", "", "effect_vertex.sh"},
                  {"$input v_texcoord0\n", "", "effect.sh"}},
    };

    struct Target {
        ShaderLanguage language;
        const char* platform;
        const char* profile;
    };

    constexpr std::array TARGETS{
        Target{ShaderLanguage::Metal, "osx", "metal"},    Target{ShaderLanguage::SpirV, "linux", "spirv"},
        Target{ShaderLanguage::Glsl, "linux", "430"},     Target{ShaderLanguage::Essl, "linux", "320_es"},
        Target{ShaderLanguage::Dxbc, "windows", "s_5_0"},
    };

    struct ShaderCompiler::Job {
        std::filesystem::path source;
        std::filesystem::path output;
        const char* type;
        Target target;
    };

    static bool has_function(const std::string& source, const std::string& name) {
        return std::regex_search(source, std::regex{"\\bvoid\\s+" + name + "\\s*\\("});
    }

    static std::optional<ShaderKind> kind_in(const std::string& source) {
        if (has_function(source, "effect"))
            return ShaderKind::Effect;
        if (has_function(source, "grade"))
            return ShaderKind::Grade;
        if (has_function(source, "surface") || has_function(source, "vertex"))
            return ShaderKind::Surface;
        return std::nullopt;
    }

    std::vector<ShaderParameter> ShaderCompiler::parameters_of(const std::string& source) {
        static const std::regex VALUE{R"(uniform\s+vec4\s+(\w+)\s*;[ \t]*(?://\s*(color)?\s*([-\d.,\s]*))?)"};
        static const std::regex IMAGE{R"(SAMPLER2D\s*\(\s*(\w+)\s*,\s*(\d+)\s*\)\s*;[ \t]*(//\s*color)?)"};
        std::vector<ShaderParameter> parameters;
        for (std::sregex_iterator it{source.begin(), source.end(), VALUE}, end; it != end; ++it) {
            ShaderParameter parameter{.name = (*it)[1]};
            if ((*it)[2].matched)
                parameter.kind = ShaderParameter::Kind::Color;
            auto numbers = (*it)[3].str();
            std::ranges::replace(numbers, ',', ' ');
            std::istringstream stream{numbers};
            u8 count = 0;
            for (f32 Vector4::* part : {&Vector4::x, &Vector4::y, &Vector4::z, &Vector4::w})
                if (stream >> parameter.initial.*part)
                    ++count;
            parameter.numbers = count > 0 ? count : u8{4};
            parameters.push_back(std::move(parameter));
        }
        for (std::sregex_iterator it{source.begin(), source.end(), IMAGE}, end; it != end; ++it)
            parameters.push_back(
                {.name = (*it)[1],
                 .kind = (*it)[3].matched ? ShaderParameter::Kind::ColorTexture : ShaderParameter::Kind::DataTexture,
                 .stage = static_cast<u8>(std::stoi((*it)[2]))});
        return parameters;
    }

    static std::string wrapped(const ShaderPart& part, const std::string& source, const ShaderKind kind) {
        std::string text = part.interpolants;
        text += "\n#define HAS_CUSTOM\n";
        for (const char* name : {"vertex", "surface", "effect", "grade"})
            if (has_function(source, name)) {
                std::string upper{name};
                std::ranges::transform(upper, upper.begin(), [](const unsigned char c) { return std::toupper(c); });
                text += "#define HAS_" + upper + "\n";
            }
        text += "#include <bgfx_shader.sh>\n";
        text += kind == ShaderKind::Surface ? "#include <star/material.sh>\n" : "#include <star/image.sh>\n";
        text += part.before;
        text += source + "\n#include <star/pass/" + part.pass + ">\n";
        return text;
    }

    static std::string complaint_in(const std::string& output) {
        std::istringstream lines{output};
        std::string complaint;
        for (std::string line; std::getline(lines, line);) {
            if (line.starts_with(">>>") && line.find_first_not_of("> \t0123456789:^") != std::string::npos)
                complaint += line.substr(line.find(':') + 1) + "\n";
            else if (line.contains("error") && !line.contains("compilation errors") && !line.contains("parsing failed"))
                complaint += line + "\n";
        }
        return complaint.empty() ? output.substr(0, 2000) : complaint;
    }

    ShaderCompiler::ShaderCompiler(std::filesystem::path program, std::filesystem::path library,
                                   std::filesystem::path scratch)
        : m_program(std::move(program)), m_library(std::move(library)), m_scratch(std::move(scratch)) {}

    ShaderCompiler ShaderCompiler::beside_the_program() {
        const auto base = platform::base_path();
#ifdef STAR_PLATFORM_WINDOWS
        constexpr std::string_view PROGRAM = "shaderc.exe";
#else
        constexpr std::string_view PROGRAM = "shaderc";
#endif
        std::error_code ec;
        return {base / "tools" / PROGRAM, base / "assets" / "shaders",
                std::filesystem::temp_directory_path(ec) / "star_engine_shaders"};
    }

    std::vector<ShaderLanguage> ShaderCompiler::languages_of_this_system() {
#if defined(STAR_PLATFORM_MACOS)
        return {ShaderLanguage::Metal, ShaderLanguage::SpirV, ShaderLanguage::Glsl};
#elif defined(STAR_PLATFORM_WINDOWS)
        return {ShaderLanguage::Dxbc, ShaderLanguage::SpirV, ShaderLanguage::Glsl};
#else
        return {ShaderLanguage::SpirV, ShaderLanguage::Glsl};
#endif
    }

    ShaderKind ShaderCompiler::kind_of(const std::string& source) {
        return kind_in(source).value_or(ShaderKind::Surface);
    }

    u64 ShaderCompiler::fingerprint() const {
        std::error_code ec;
        std::vector<std::filesystem::path> files;
        for (std::filesystem::recursive_directory_iterator it{m_library, ec}, end; !ec && it != end; it.increment(ec))
            if (it->is_regular_file(ec) &&
                (it->path().extension() == ".sh" || it->path().filename() == "varying.def.sc"))
                files.push_back(it->path());
        std::ranges::sort(files);
        Hasher hasher;
        hasher.add(std::filesystem::file_size(m_program, ec));
        for (const auto& file : files)
            if (const auto bytes = read_file(file)) {
                hasher.add(bytes->size());
                hasher.add(bytes->data(), bytes->size());
            }
        return hasher.value();
    }

    std::vector<std::string> ShaderCompiler::arguments_for(const Job& job) const {
        return {m_program.string(),
                "-f",
                job.source.string(),
                "-o",
                job.output.string(),
                "--type",
                job.type,
                "--platform",
                job.target.platform,
                "-p",
                job.target.profile,
                "-O",
                "3",
                "--varyingdef",
                (m_library / "varying.def.sc").string(),
                "-i",
                m_library.string()};
    }

    Result<RawShader, AssetError> ShaderCompiler::compile(const std::string& name, const std::string& source,
                                                          const std::vector<ShaderLanguage>& languages) const {
        const auto kind = kind_in(source);
        if (!kind)
            return fail(AssetError::Malformed, name, "it needs a surface(), vertex(), effect() or grade() function");
        std::error_code ec;
        if (!std::filesystem::exists(m_program, ec))
            return fail(AssetError::Unsupported, name, "this program has no shader compiler");

        const auto folder = m_scratch / UUID::generate().to_string();
        std::filesystem::create_directories(folder, ec);

        const std::span<const PassParts> passes =
            *kind == ShaderKind::Surface ? std::span<const PassParts>{SURFACE_PASSES} : EFFECT_PASSES;
        RawShader shader{.name = name, .kind = *kind, .parameters = parameters_of(source)};

        std::vector<Job> jobs;
        for (const auto language : languages)
            for (const auto& parts : passes) {
                const auto target = *std::ranges::find(TARGETS, language, &Target::language);
                const auto stem =
                    std::to_string(static_cast<int>(language)) + "_" + std::to_string(static_cast<int>(parts.pass));
                for (const auto& [part, type] :
                     {std::pair{parts.vertex, "vertex"}, std::pair{parts.fragment, "fragment"}}) {
                    const auto file = folder / (stem + "_" + type + ".sc");
                    std::ofstream{file} << wrapped(part, source, *kind);
                    jobs.push_back({file, std::filesystem::path{file}.replace_extension(".bin"), type, target});
                }
            }

        std::vector<std::future<platform::ProcessResult>> running;
        for (const auto& job : jobs)
            running.push_back(std::async(
                std::launch::async, [arguments = arguments_for(job)] { return platform::run_and_read(arguments); }));

        std::string complaint;
        for (auto& process : running)
            if (const auto result = process.get(); result.exit_code != 0 && complaint.empty())
                complaint = complaint_in(result.output);

        for (std::size_t i = 0; complaint.empty() && i < jobs.size(); i += 2) {
            const auto vertex = read_file(jobs[i].output);
            const auto fragment = read_file(jobs[i + 1].output);
            if (!vertex || !fragment) {
                complaint = "the compiled files could not be read";
                break;
            }
            if (i / 2 % passes.size() == 0)
                shader.variants.push_back({.language = jobs[i].target.language});
            shader.variants.back().programs[static_cast<std::size_t>(passes[i / 2 % passes.size()].pass)] = {
                std::move(*vertex), std::move(*fragment)};
        }
        std::filesystem::remove_all(folder, ec);
        if (!complaint.empty())
            return fail(AssetError::Malformed, name, complaint);
        return shader;
    }
} // namespace star::resources
