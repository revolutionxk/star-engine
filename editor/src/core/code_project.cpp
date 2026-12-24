#include "code_project.hpp"

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>

#include <spdlog/fmt/fmt.h>

#include "star/core/file.hpp"
#include "star/core/json_file.hpp"
#include "star/core/logger.hpp"
#include "star/core/uuid.hpp"
#include "star/platform/system.hpp"
#include "star/project/project.hpp"

namespace star::editor {
    constexpr std::string_view PROJECT = R"(<Project Sdk="Microsoft.NET.Sdk.Razor">
  <PropertyGroup>
    <TargetFramework>net11.0</TargetFramework>
  </PropertyGroup>
</Project>
)";

    constexpr std::string_view SHARED = R"(<Project>
  <PropertyGroup>
    <StarEngine>{}</StarEngine>
    <RootNamespace>Game</RootNamespace>
    <LangVersion>latest</LangVersion>
    <Nullable>annotations</Nullable>
    <AllowUnsafeBlocks>true</AllowUnsafeBlocks>
    <BaseIntermediateOutputPath>$(MSBuildThisFileDirectory)Cache/Code/obj/</BaseIntermediateOutputPath>
    <BaseOutputPath>$(MSBuildThisFileDirectory)Cache/Code/bin/</BaseOutputPath>
    <DefaultItemExcludes>$(DefaultItemExcludes);bin/**;obj/**</DefaultItemExcludes>
  </PropertyGroup>
  <ItemGroup>
    <Using Include="System" />
    <Using Include="System.Collections.Generic" />
    <Using Include="System.Linq" />
    <Using Include="System.Threading.Tasks" />
    <Using Include="Star" />
{}    <Reference Include="$(StarEngine)/Star.Engine.dll" />
    <Reference Include="$(StarEngine)/Microsoft.*.dll" Exclude="$(StarEngine)/Microsoft.CodeAnalysis*.dll" />
    <Analyzer Include="$(MSBuildProjectDirectory)/**/*.dll" Exclude="$(MSBuildProjectDirectory)/bin/**;$(MSBuildProjectDirectory)/obj/**" />
  </ItemGroup>
</Project>
)";

    constexpr std::string_view SCREENS = "    <Using Include=\"Game\" />\n";

    constexpr std::string_view IMPORTS = R"(@using System
@using System.Collections.Generic
@using System.Linq
@using Microsoft.AspNetCore.Components
@using Microsoft.AspNetCore.Components.Web
@using Star
)";

    constexpr std::string_view SOLUTION = R"(
Microsoft Visual Studio Solution File, Format Version 12.00
# Visual Studio Version 17
VisualStudioVersion = 17.0.31903.59
MinimumVisualStudioVersion = 10.0.40219.1
Project("{{9A19103F-16F7-4668-BE54-9A1E7A4F7556}}") = "{0}", "{1}\{0}.csproj", "{{{2}}}"
EndProject
Global
	GlobalSection(SolutionConfigurationPlatforms) = preSolution
		Debug|Any CPU = Debug|Any CPU
		Release|Any CPU = Release|Any CPU
	EndGlobalSection
	GlobalSection(ProjectConfigurationPlatforms) = postSolution
		{{{2}}}.Debug|Any CPU.ActiveCfg = Debug|Any CPU
		{{{2}}}.Debug|Any CPU.Build.0 = Debug|Any CPU
		{{{2}}}.Release|Any CPU.ActiveCfg = Release|Any CPU
		{{{2}}}.Release|Any CPU.Build.0 = Release|Any CPU
	EndGlobalSection
EndGlobal
)";

    constexpr const char* LAUNCH_NAME = "Star Engine";
    constexpr const char* ATTACH_NAME = "Attach to Star Engine";

    static std::string guid_for(const std::string& name) {
        auto text = UUID::derive({}, name).to_string();
        std::erase(text, '-');
        std::ranges::transform(text, text.begin(), [](const unsigned char c) { return std::toupper(c); });
        for (const std::size_t dash : {20u, 16u, 12u, 8u})
            text.insert(dash, 1, '-');
        return text;
    }

    static void write(const std::filesystem::path& file, const std::string_view text) {
        if (const auto old = read_file(file); old && std::ranges::equal(*old, text))
            return;
        if (const auto error = write_file(file, text))
            STAR_LOG_WARN(LogCategory::Scripting, "{} was not written. {}", file.string(), error.message());
    }

    static void write_once(const std::filesystem::path& file, const std::string_view text) {
        if (std::error_code ec; !std::filesystem::exists(file, ec))
            write(file, text);
    }

    static std::string text_of(const std::filesystem::path& path) {
        const auto text = path.generic_u8string();
        return {text.begin(), text.end()};
    }

    static void keep_entry(const std::filesystem::path& file, const nlohmann::json& fresh, const auto& place_entry) {
        auto document = fresh;
        if (std::error_code ec; std::filesystem::exists(file, ec)) {
            const auto known = read_json(file);
            if (!known || !known->is_object())
                return;
            document = *known;
        }
        place_entry(document);
        write(file, document.dump(2) + "\n");
    }

    static void write_launch_settings(const project::Project& project, const std::filesystem::path& editor) {
        const nlohmann::json opened{{"commandName", "Executable"},
                                    {"executablePath", text_of(editor)},
                                    {"commandLineArgs", "\"" + text_of(project.manifest_path()) + "\""},
                                    {"workingDirectory", text_of(project.root())}};
        keep_entry(project.code_dir() / "Properties" / "launchSettings.json", nlohmann::json::object(),
                   [&](nlohmann::json& document) { document["profiles"][LAUNCH_NAME] = opened; });

        const nlohmann::json launch{{"name", LAUNCH_NAME},
                                    {"type", "coreclr"},
                                    {"request", "launch"},
                                    {"program", text_of(editor)},
                                    {"args", {text_of(project.manifest_path())}},
                                    {"cwd", text_of(project.root())}};
        const nlohmann::json attach{{"name", ATTACH_NAME},
                                    {"type", "coreclr"},
                                    {"request", "attach"},
                                    {"processName", text_of(editor.filename())}};
        keep_entry(project.root() / ".vscode" / "launch.json", {{"version", "0.2.0"}}, [&](nlohmann::json& document) {
            auto& all = document["configurations"];
            if (!all.is_array())
                all = nlohmann::json::array();
            for (const auto& wanted : {launch, attach}) {
                const auto same = std::ranges::find_if(all, [&](const nlohmann::json& one) {
                    return one.is_object() && one.value("name", "") == wanted.value("name", "");
                });
                if (same != all.end())
                    *same = wanted;
                else
                    all.push_back(wanted);
            }
        });
    }

    void write_code_project(const project::Project& project, const std::filesystem::path& managed_folder,
                            const bool has_screens) {
        std::error_code ec;
        std::filesystem::create_directories(project.code_dir(), ec);
        write(project.root() / "Directory.Build.props",
              fmt::format(SHARED, managed_folder.generic_string(), has_screens ? SCREENS : ""));
        if (has_screens)
            write_once(project.code_dir() / "_Imports.razor", IMPORTS);
        write_once(project.code_dir() / (project.name() + ".csproj"), PROJECT);
        write_launch_settings(project, platform::executable_path());
        write_once(project.solution_path(),
                   fmt::format(SOLUTION, project.name(), project::layout::CODE, guid_for(project.name())));
    }
} // namespace star::editor
