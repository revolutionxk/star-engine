#include "game_code.hpp"

#include <algorithm>
#include <cctype>
#include <ranges>

#include <spdlog/fmt/fmt.h>

#include "star/core/file.hpp"
#include "star/core/logger.hpp"
#include "star/core/reflection/type_registry.hpp"
#include "star/platform/system.hpp"
#include "star/project/project.hpp"
#include "star/publish/game_exporter.hpp"

namespace star::editor {
    constexpr f32 SECONDS_BETWEEN_LOOKS = 0.4f;

    constexpr std::string_view CODE_PROJECT = R"(<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <TargetFramework>net11.0</TargetFramework>
    <LangVersion>latest</LangVersion>
    <Nullable>annotations</Nullable>
    <AllowUnsafeBlocks>true</AllowUnsafeBlocks>
    <EnableDefaultItems>false</EnableDefaultItems>
    <BaseIntermediateOutputPath>Cache/Code/obj/</BaseIntermediateOutputPath>
    <OutputPath>Cache/Code/bin/</OutputPath>
  </PropertyGroup>
  <ItemGroup>
    <Compile Include="Assets/**/*.cs" />
    <Using Include="System" />
    <Using Include="System.Collections.Generic" />
    <Using Include="System.Linq" />
    <Using Include="Star" />
    <Reference Include="Star.Engine">
      <HintPath>{}</HintPath>
    </Reference>
  </ItemGroup>
</Project>
)";

    constexpr std::string_view NEW_SCRIPT = R"(public sealed class {} : Script
{{
    [Property] public float Speed = 5;

    protected override void OnUpdate()
    {{
    }}
}}
)";

    static std::string class_name_from(const std::string& text) {
        std::string name;
        bool starts_word = true;
        for (const char c : text) {
            const auto byte = static_cast<unsigned char>(c);
            if (byte < 128 && !std::isalnum(byte) && c != '_') {
                starts_word = true;
                continue;
            }
            if (name.empty() && std::isdigit(byte))
                name += '_';
            name += starts_word ? static_cast<char>(std::toupper(byte)) : c;
            starts_word = false;
        }
        return name;
    }

    static scripting::ScriptFolders script_folders() {
        const auto player = publish::player_folder(platform::base_path() / "players", publish::host_system());
        return {.managed = platform::base_path() / "managed", .dotnet = player / "dotnet"};
    }

    static void write_code_project(const std::filesystem::path& root, const std::string& name) {
        const auto text = fmt::format(CODE_PROJECT, (script_folders().managed / "Star.Engine.dll").generic_string());
        const auto file = root / (name + ".csproj");
        if (const auto old = read_file(file); old && std::ranges::equal(*old, text))
            return;
        if (const auto error = write_file(file, text))
            STAR_LOG_WARN(LogCategory::Scripting, "{} was not written. {}", file.string(), error.message());
    }

    static std::string describe(const scripting::CodeProblem& problem) {
        const auto place = problem.file.empty() ? std::string{} : fmt::format("{}:{}: ", problem.file, problem.line);
        return place + problem.message + (problem.code.empty() ? "" : " (" + problem.code + ")");
    }

    void GameCode::open(const project::Project& project, scene::Scene& scene) {
        if (m_build.valid())
            (void)m_build.get();
        m_scene = &scene;
        if (m_scripts)
            load({});
        m_root = project.root();
        m_name = project.name();
        m_files.clear();
        m_has_loaded = false;
        look();
    }

    GameCode::Files GameCode::find_files() const {
        Files files;
        std::error_code ec;
        for (std::filesystem::recursive_directory_iterator it{m_root / project::layout::ASSETS, ec}, end;
             !ec && it != end; it.increment(ec))
            if (it->path().extension() == project::layout::CODE_EXTENSION && it->is_regular_file(ec))
                files.emplace(it->path(), it->last_write_time(ec));
        return files;
    }

    void GameCode::update(const f32 delta_time) {
        collect();
        m_waited += delta_time;
        if (m_waited < SECONDS_BETWEEN_LOOKS || m_root.empty())
            return;
        m_waited = 0.0f;
        look();
    }

    void GameCode::look() {
        if (m_build.valid())
            return;
        auto files = find_files();
        if (files == m_files)
            return;
        m_files = std::move(files);
        if (start_scripts())
            build();
    }

    bool GameCode::start_scripts() {
        if (m_scripts || !m_can_start)
            return m_scripts != nullptr;
        auto scripts = scripting::ScriptHost::start(script_folders());
        if (!scripts) {
            m_can_start = false;
            m_notifications.error("The scripts can't run", star::describe(scripts.error()));
            return false;
        }
        m_scripts = std::move(*scripts);
        return true;
    }

    void GameCode::build() {
        write_code_project(m_root, m_name);
        m_build = std::async(std::launch::async, [scripts = m_scripts.get(), sources = sources()] {
            return sources.files.empty() ? scripting::CompiledCode{} : scripts->compile(sources);
        });
    }

    std::expected<std::filesystem::path, std::string> GameCode::create_script(const std::string& name) const {
        const auto class_name = class_name_from(name);
        if (class_name.empty())
            return std::unexpected("The name needs a letter");
        const auto file =
            m_root / project::layout::SCRIPTS / (class_name + std::string{project::layout::CODE_EXTENSION});
        std::error_code ec;
        if (std::filesystem::exists(file, ec) || find_script(class_name))
            return std::unexpected("There is already a script named " + class_name);
        std::filesystem::create_directories(file.parent_path(), ec);
        if (const auto error = write_file(file, fmt::format(NEW_SCRIPT, class_name)))
            return std::unexpected(error.message());
        return file;
    }

    std::optional<reflection::TypeId> GameCode::find_script(const std::string_view name) const {
        if (m_scripts)
            for (const auto type : m_scripts->types()) {
                const auto full_name = reflection::TypeRegistry::instance().find(type)->name;
                if (full_name.substr(full_name.rfind('.') + 1) == name)
                    return type;
            }
        return std::nullopt;
    }

    scripting::CodeSources GameCode::sources() const {
        scripting::CodeSources sources{.name = m_name, .root = m_root};
        for (const auto& file : m_files | std::views::keys)
            sources.files.push_back(file);
        return sources;
    }

    GameCode::ReleaseBuild GameCode::release_build() const {
        auto wanted = sources();
        wanted.is_release = true;
        return [scripts = m_scripts.get(),
                sources = std::move(wanted)]() -> std::expected<scripting::CompiledCode, std::string> {
            if (!scripts || sources.files.empty())
                return scripting::CompiledCode{};
            auto game = scripts->compile(sources);
            if (!game.is_usable())
                return std::unexpected(game.problems.empty() ? "" : describe(game.problems.front()));
            return game;
        };
    }

    void GameCode::finish() {
        if (m_root.empty())
            return;
        look();
        while (m_build.valid()) {
            m_build.wait();
            collect();
        }
    }

    void GameCode::collect() {
        if (!m_build.valid() || m_build.wait_for(std::chrono::seconds{0}) != std::future_status::ready)
            return;
        const auto game = m_build.get();
        report(game);
        if (game.is_usable() || m_files.empty())
            load(game);
        look();
    }

    void GameCode::report(const scripting::CompiledCode& game) {
        m_notifications.dismiss(std::exchange(m_problem, 0));
        std::vector<std::string> errors;
        for (const auto& problem : game.problems) {
            STAR_LOG(LogCategory::Scripting, problem.is_error ? spdlog::level::err : spdlog::level::warn, "{}",
                     describe(problem));
            if (problem.is_error)
                errors.push_back(describe(problem));
        }
        if (errors.empty())
            return;
        const auto rest = errors.size() - 1;
        m_problem = m_notifications.error("The code has errors",
                                          errors.front() + (rest > 0 ? fmt::format(", and {} more", rest) : ""));
    }

    void GameCode::load(const scripting::CompiledCode& game) {
        scene::Scene* scenes[]{m_scene};
        ++m_revision;
        if (const auto loaded = m_scripts->load(game, scenes, m_resources); !loaded)
            m_problem = m_notifications.error("The code was not loaded", star::describe(loaded.error()));
        else if (std::exchange(m_has_loaded, true) && game.is_usable())
            m_notifications.info("Reloaded the code");
    }
} // namespace star::editor
