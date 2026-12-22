#include "code_project.hpp"

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>

#include <spdlog/fmt/fmt.h>

#include "star/core/file.hpp"
#include "star/core/logger.hpp"
#include "star/core/uuid.hpp"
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
  </PropertyGroup>
  <ItemGroup>
    <Using Include="System" />
    <Using Include="System.Collections.Generic" />
    <Using Include="System.Linq" />
    <Using Include="System.Threading.Tasks" />
    <Using Include="Star" />
{}    <Reference Include="$(StarEngine)/Star.Engine.dll" />
    <Reference Include="$(StarEngine)/Microsoft.*.dll" Exclude="$(StarEngine)/Microsoft.CodeAnalysis*.dll" />
    <Analyzer Include="$(MSBuildProjectDirectory)/**/*.dll" />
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

    void write_code_project(const project::Project& project, const std::filesystem::path& managed_folder,
                            const bool has_screens) {
        std::error_code ec;
        std::filesystem::create_directories(project.code_dir(), ec);
        write(project.root() / "Directory.Build.props",
              fmt::format(SHARED, managed_folder.generic_string(), has_screens ? SCREENS : ""));
        if (has_screens)
            write_once(project.code_dir() / "_Imports.razor", IMPORTS);
        write_once(project.code_dir() / (project.name() + ".csproj"), PROJECT);
        write_once(project.solution_path(),
                   fmt::format(SOLUTION, project.name(), project::layout::CODE, guid_for(project.name())));
    }
} // namespace star::editor
