#include "game_code.hpp"

#include <algorithm>
#include <cctype>
#include <ranges>

#include <spdlog/fmt/fmt.h>

#include "code_cache.hpp"
#include "code_project.hpp"
#include "star/core/file.hpp"
#include "star/core/logger.hpp"
#include "star/core/reflection/type_registry.hpp"
#include "star/platform/system.hpp"
#include "star/publish/game_exporter.hpp"
#include "star/runtime/game_manifest.hpp"
#include "star/scene/prefab_library.hpp"
#include "star/scene/scene.hpp"

namespace star::editor {
    constexpr f32 SECONDS_BETWEEN_LOOKS = 0.4f;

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

    static bool is_code(const std::filesystem::path& extension) {
        return extension == project::layout::CODE_EXTENSION;
    }

    static bool is_screen(const std::filesystem::path& extension) {
        return extension == project::layout::SCREEN_EXTENSION;
    }

    static bool is_generator(const std::filesystem::path& extension) {
        return extension == ".dll";
    }

    static scripting::ScriptFolders script_folders() {
        const auto player = publish::player_folder(platform::base_path() / "players", publish::host_system());
        return {.managed = platform::base_path() / "managed", .dotnet = player / "dotnet"};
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
            (void)load({});
        m_project = project;
        m_files = {};
        m_loaded.clear();
        m_has_loaded = false;
        look();
        load_kept();
        if (std::error_code ec; std::filesystem::exists(project.code_dir(), ec))
            write_project();
    }

    void GameCode::write_project() const {
        const bool has_screens = std::ranges::any_of(m_files.code | std::views::keys,
                                                     [](const auto& file) { return is_screen(file.extension()); });
        write_code_project(*m_project, script_folders().managed, has_screens);
    }

    GameCode::Files GameCode::find_files() const {
        Files files;
        std::error_code ec;
        for (std::filesystem::recursive_directory_iterator it{m_project->code_dir(), ec}, end; !ec && it != end;
             it.increment(ec)) {
            const auto name = it->path().filename();
            const auto kind = name.extension();
            if (it->is_directory(ec)) {
                if (name == "obj" || name == "bin")
                    it.disable_recursion_pending();
            } else if (is_code(kind) || is_screen(kind) || is_generator(kind))
                files.code.emplace(it->path(), it->last_write_time(ec));
            else if (std::ranges::contains(project::layout::STYLE_EXTENSIONS, kind.string()))
                files.styles.emplace(it->path(), it->last_write_time(ec));
        }
        return files;
    }

    void GameCode::update(const f32 delta_time) {
        collect();
        m_waited += delta_time;
        if (m_waited < SECONDS_BETWEEN_LOOKS || !m_project)
            return;
        m_waited = 0.0f;
        look();
    }

    void GameCode::look() {
        if (m_build.valid())
            return;
        auto files = find_files();
        const bool has_new_code = files.code != m_files.code;
        const bool has_new_styles = files.styles != m_files.styles;
        m_files = std::move(files);
        if (has_new_code && start_scripts())
            build();
        else if (has_new_styles && m_scripts)
            m_scripts->read_styles_again();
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

    std::string GameCode::signature() const {
        std::string signature;
        const auto add = [&signature](const std::filesystem::path& file, const std::filesystem::file_time_type time) {
            const auto name = file.u8string();
            signature.append(name.begin(), name.end());
            signature += fmt::format(" {}\n", time.time_since_epoch().count());
        };
        std::error_code ec;
        for (const auto* name : {"Star.Engine.dll", "Star.Compiler.dll"})
            add(name, std::filesystem::last_write_time(script_folders().managed / name, ec));
        for (const auto& [file, time] : m_files.code)
            add(file, time);
        return signature;
    }

    std::filesystem::path GameCode::kept_folder() const {
        return m_project->cache_dir() / project::layout::CODE;
    }

    std::error_code GameCode::copy_to(const std::filesystem::path& folder) const {
        std::error_code ec;
        std::filesystem::remove(folder / runtime::CODE_FILE, ec);
        const auto game = m_loaded.empty() ? std::nullopt : read_kept_code(kept_folder(), m_loaded);
        if (!game)
            return {};
        const auto write = [&folder](const char* name, const std::vector<u8>& bytes) {
            return write_file(folder / name, {reinterpret_cast<const char*>(bytes.data()), bytes.size()});
        };
        const auto error = write(runtime::SYMBOLS_FILE, game->symbols);
        return error ? error : write(runtime::CODE_FILE, game->code);
    }

    void GameCode::load_kept() {
        if (!m_build.valid())
            return;
        if (const auto game = read_kept_code(kept_folder(), m_building); game && load(*game))
            m_loaded = m_building;
    }

    void GameCode::build() {
        write_project();
        m_building = signature();
        m_build = std::async(std::launch::async, [scripts = m_scripts.get(), sources = sources()] {
            return sources.is_empty() ? scripting::CompiledCode{} : scripts->compile(sources);
        });
    }

    std::expected<std::filesystem::path, std::string> GameCode::create_script(const std::string& name) const {
        const auto class_name = class_name_from(name);
        if (class_name.empty())
            return std::unexpected("The name needs a letter");
        const auto file = m_project->code_dir() / (class_name + std::string{project::layout::CODE_EXTENSION});
        std::error_code ec;
        if (std::filesystem::exists(file, ec) || find_script(class_name))
            return std::unexpected("There is already a script named " + class_name);
        std::filesystem::create_directories(file.parent_path(), ec);
        if (const auto error = write_file(file, fmt::format(NEW_SCRIPT, class_name)))
            return std::unexpected(error.message());
        return file;
    }

    void GameCode::edit(const std::string_view script) const {
        write_project();
        platform::edit_code(m_project->solution_path(), script.empty() ? std::filesystem::path{} : file_of(script));
    }

    std::filesystem::path GameCode::file_of(const std::string_view script) const {
        const std::string name{script.substr(script.rfind('.') + 1)};
        for (const auto& file : m_files.code | std::views::keys)
            if (file.stem() == name)
                return file;
        for (const auto& file : m_files.code | std::views::keys)
            if (const auto text = read_file(file)) {
                const std::string_view code{reinterpret_cast<const char*>(text->data()), text->size()};
                if (code.contains("class " + name) || code.contains("struct " + name))
                    return file;
            }
        return {};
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
        scripting::CodeSources sources{.name = m_project->name(), .root = m_project->root()};
        for (const auto& file : m_files.code | std::views::keys)
            (is_code(file.extension())     ? sources.files
             : is_screen(file.extension()) ? sources.razor
                                           : sources.generators)
                .push_back(file);
        return sources;
    }

    GameCode::ReleaseBuild GameCode::release_build() const {
        auto wanted = sources();
        wanted.is_release = true;
        return [scripts = m_scripts.get(),
                sources = std::move(wanted)]() -> std::expected<scripting::CompiledCode, std::string> {
            if (!scripts || sources.is_empty())
                return scripting::CompiledCode{};
            auto game = scripts->compile(sources);
            if (!game.is_usable())
                return std::unexpected(game.problems.empty() ? "" : describe(game.problems.front()));
            return game;
        };
    }

    bool GameCode::is_current() {
        look();
        return !is_compiling();
    }

    void GameCode::collect() {
        if (!m_build.valid() || m_build.wait_for(std::chrono::seconds{0}) != std::future_status::ready)
            return;
        const auto game = m_build.get();
        report(game);
        if (game.is_usable() && m_building != m_loaded && load(game)) {
            m_loaded = m_building;
            keep_code(kept_folder(), m_loaded, game);
        } else if (sources().is_empty() && load({}))
            m_loaded.clear();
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

    bool GameCode::load(const scripting::CompiledCode& game) {
        ecs::World* worlds[]{&m_scene->world(), &m_scene->prefabs().world()};
        ++m_revision;
        if (const auto loaded = m_scripts->load(game, worlds, m_resources); !loaded) {
            m_problem = m_notifications.error("The code was not loaded", star::describe(loaded.error()));
            return false;
        }
        if (std::exchange(m_has_loaded, true) && game.is_usable())
            m_notifications.info("Reloaded the code");
        return true;
    }
} // namespace star::editor
