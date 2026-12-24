// clang-format off
#ifdef STAR_PLATFORM_WINDOWS
    #include "star/core/platform_win32.hpp"
    #include <shellapi.h>

EXTERN_C DECLSPEC_IMPORT void STDAPICALLTYPE SHAddToRecentDocs(UINT flags, LPCVOID item);
#endif
// clang-format on

#ifdef __APPLE__
    #include <mach-o/dyld.h>
    #include <sys/resource.h>
#endif

#include <array>
#include <mutex>

#define SDL_MAIN_HANDLED
#include <SDL3/SDL_clipboard.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_misc.h>
#include <SDL3/SDL_process.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_video.h>
#include <spdlog/fmt/fmt.h>

#include "star/platform/process.hpp"
#include "star/platform/system.hpp"
#include "star/platform/window.hpp"

namespace star::platform {
    static std::filesystem::path from_utf8(const char* path) {
        return path ? std::filesystem::path{reinterpret_cast<const char8_t*>(path)} : std::filesystem::path{};
    }

    int run_app(const int count, char** arguments, Main* main) {
        return SDL_RunApp(count, arguments, main, nullptr);
    }

    std::filesystem::path base_path() {
#ifdef STAR_PLATFORM_ANDROID
        return {};
#else
        return from_utf8(SDL_GetBasePath());
#endif
    }

    std::filesystem::path executable_path() {
        std::error_code ec;
#if defined(STAR_PLATFORM_WINDOWS)
        std::array<wchar_t, 32768> path{};
        const auto length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        return std::filesystem::path{path.data(), path.data() + length};
#elif defined(__APPLE__)
        std::array<char, 4096> path{};
        auto size = static_cast<uint32_t>(path.size());
        if (_NSGetExecutablePath(path.data(), &size) != 0)
            return {};
        return std::filesystem::weakly_canonical(from_utf8(path.data()), ec);
#else
        return std::filesystem::read_symlink("/proc/self/exe", ec);
#endif
    }

    std::filesystem::path user_data_path(const std::string& application) {
        char* folder = SDL_GetPrefPath(nullptr, application.c_str());
        auto path = from_utf8(folder);
        SDL_free(folder);
        return path;
    }

#ifndef STAR_PLATFORM_MACOS
    static void open_folder(const std::filesystem::path& folder) {
        const auto path = folder.generic_u8string();
        std::string url = "file://";
        if (!path.starts_with(u8'/'))
            url += '/';
        for (const char8_t c : path) {
            const auto byte = static_cast<unsigned char>(c);
            if (SDL_isalnum(byte) || SDL_strchr("/-_.~:", byte))
                url += static_cast<char>(byte);
            else
                url += fmt::format("%{:02X}", byte);
        }
        SDL_OpenURL(url.c_str());
    }

    #ifdef STAR_PLATFORM_WINDOWS
    void show_file(const std::filesystem::path& file) {
        auto path = file;
        const auto arguments = L"/select,\"" + path.make_preferred().wstring() + L"\"";
        if (reinterpret_cast<INT_PTR>(
                ShellExecuteW(nullptr, L"open", L"explorer.exe", arguments.c_str(), nullptr, SW_SHOWNORMAL)) <= 32)
            open_folder(file.parent_path());
    }

    static bool open_with_its_app(const std::filesystem::path& file) {
        return reinterpret_cast<INT_PTR>(
                   ShellExecuteW(nullptr, L"open", file.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
    }

    void edit_code(const std::filesystem::path& solution, const std::filesystem::path& file) {
        const bool is_open = open_with_its_app(solution);
        if (is_open && !file.empty())
            (void)open_with_its_app(file);
        else if (!is_open)
            edit_text_file(file.empty() ? solution : file);
    }

    void remember_recent_file(const std::filesystem::path& file) {
        constexpr UINT WIDE_PATH = 3;
        SHAddToRecentDocs(WIDE_PATH, file.wstring().c_str());
    }

    bool move_to_trash(const std::filesystem::path& file) {
        auto path = std::filesystem::absolute(file).make_preferred().wstring();
        path.push_back(L'\0');
        SHFILEOPSTRUCTW operation{};
        operation.wFunc = FO_DELETE;
        operation.pFrom = path.c_str();
        operation.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
        return SHFileOperationW(&operation) == 0 && !operation.fAnyOperationsAborted;
    }

    bool prefers_reduced_motion() {
        BOOL animates = TRUE;
        SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animates, 0);
        return !animates;
    }
    #else
    void show_file(const std::filesystem::path& file) {
        open_folder(file.parent_path());
    }

    void edit_code(const std::filesystem::path& solution, const std::filesystem::path& file) {
        std::vector<std::string> arguments{"code", solution.parent_path().string()};
        if (!file.empty())
            arguments.push_back(file.string());
        if (!run_process(arguments))
            edit_text_file(file.empty() ? solution : file);
    }

    void remember_recent_file(const std::filesystem::path&) {}

    bool move_to_trash(const std::filesystem::path& file) {
        return run_process({"gio", "trash", file.string()});
    }

    bool prefers_reduced_motion() {
        return false;
    }
    #endif

    void set_appearance(Appearance) {}

    bool can_pick_screen_color() {
        return false;
    }

    void pick_screen_color(std::function<void(const Vector3&)>) {}
#endif

    void show_error(const std::string& title, const std::string& message) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title.c_str(), message.c_str(), nullptr);
    }

    std::size_t ask(const Window& owner, const std::string& title, const std::string& message,
                    const std::span<const char* const> answers) {
        std::vector<SDL_MessageBoxButtonData> buttons;
        for (std::size_t i = 0; i < answers.size(); ++i)
            buttons.push_back({.flags = i == 0                    ? SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT
                                        : i + 1 == answers.size() ? SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT
                                                                  : 0u,
                               .buttonID = static_cast<int>(i),
                               .text = answers[i]});
        const SDL_MessageBoxData data{
            .flags = SDL_MESSAGEBOX_WARNING | SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT,
            .window = static_cast<SDL_Window*>(owner.handle()),
            .title = title.c_str(),
            .message = message.c_str(),
            .numbuttons = static_cast<int>(buttons.size()),
            .buttons = buttons.data(),
            .colorScheme = nullptr,
        };
        int chosen = -1;
        const bool is_answered = SDL_ShowMessageBox(&data, &chosen) && chosen >= 0;
        return is_answered ? static_cast<std::size_t>(chosen) : answers.size() - 1;
    }

    bool prefers_light_colors() {
        return SDL_GetSystemTheme() == SDL_SYSTEM_THEME_LIGHT;
    }

    std::string clipboard_text() {
        char* text = SDL_GetClipboardText();
        std::string copy = text ? text : "";
        SDL_free(text);
        return copy;
    }

    void go_without_display() {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    }

    void set_clipboard_text(const std::string& text) {
        SDL_SetClipboardText(text.c_str());
    }

    static SDL_Process* start(const SDL_PropertiesID options) {
#ifdef STAR_PLATFORM_MACOS
        static const int limited = [] {
            constexpr rlim_t MOST_OPEN_FILES = 10240;
            rlimit limit{};
            if (getrlimit(RLIMIT_NOFILE, &limit) != 0 || limit.rlim_cur <= MOST_OPEN_FILES)
                return 0;
            limit.rlim_cur = MOST_OPEN_FILES;
            return setrlimit(RLIMIT_NOFILE, &limit);
        }();
        (void)limited;
#endif
        SDL_Process* process = SDL_CreateProcessWithProperties(options);
        SDL_DestroyProperties(options);
        return process;
    }

    static std::vector<const char*> null_terminated(const std::vector<std::string>& arguments) {
        std::vector<const char*> argv;
        argv.reserve(arguments.size() + 1);
        for (const auto& argument : arguments)
            argv.push_back(argument.c_str());
        argv.push_back(nullptr);
        return argv;
    }

    static SDL_Process* start_aside(const std::vector<std::string>& arguments, const bool is_detached) {
        const auto argv = null_terminated(arguments);
        const SDL_PropertiesID options = SDL_CreateProperties();
        SDL_SetPointerProperty(options, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, const_cast<const char**>(argv.data()));
        SDL_SetNumberProperty(options, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_NULL);
        SDL_SetNumberProperty(options, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_NULL);
        SDL_SetBooleanProperty(options, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, is_detached);
        return start(options);
    }

    bool start_process(const std::vector<std::string>& arguments) {
        SDL_Process* process = start_aside(arguments, true);
        SDL_DestroyProcess(process);
        return process != nullptr;
    }

    std::optional<Process> Process::start(const std::vector<std::string>& arguments) {
        auto* process = start_aside(arguments, false);
        return process ? std::optional{Process{process}} : std::nullopt;
    }

    bool Process::is_running() const {
        return !SDL_WaitProcess(m_process.get(), false, nullptr);
    }

    void Process::stop() const {
        SDL_KillProcess(m_process.get(), false);
    }

    void Process::Close::operator()(SDL_Process* process) const noexcept {
        SDL_DestroyProcess(process);
    }

    bool run_process(const std::vector<std::string>& arguments) {
        const auto argv = null_terminated(arguments);
        const SDL_PropertiesID options = SDL_CreateProperties();
        SDL_SetPointerProperty(options, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, const_cast<const char**>(argv.data()));
        SDL_Process* process = start(options);
        if (!process)
            return false;

        int exit_code = -1;
        const bool finished = SDL_WaitProcess(process, true, &exit_code);
        SDL_DestroyProcess(process);
        return finished && exit_code == 0;
    }

    void edit_text_file(const std::filesystem::path& file) {
#if defined(STAR_PLATFORM_MACOS)
        (void)run_process({"/usr/bin/open", "-t", file.string()});
#elif defined(STAR_PLATFORM_WINDOWS)
        ShellExecuteW(nullptr, L"open", L"notepad.exe", (L"\"" + file.wstring() + L"\"").c_str(), nullptr,
                      SW_SHOWNORMAL);
#else
        (void)run_process({"xdg-open", file.string()});
#endif
    }

#ifdef STAR_PLATFORM_WINDOWS
    static std::wstring quoted(const std::string& argument) {
        std::wstring text = L"\"";
        std::size_t slashes = 0;
        for (const wchar_t c : std::filesystem::path{argument}.wstring()) {
            if (c == L'"')
                text.append(slashes + 1, L'\\');
            slashes = c == L'\\' ? slashes + 1 : 0;
            text += c;
        }
        return text.append(slashes, L'\\') + L"\" ";
    }

    ProcessResult run_and_read(const std::vector<std::string>& arguments) {
        std::wstring command;
        for (const auto& argument : arguments)
            command += quoted(argument);

        HANDLE output = nullptr;
        PROCESS_INFORMATION process{};
        {
            static std::mutex s_starting;
            const std::lock_guard lock{s_starting};
            HANDLE written = nullptr;
            if (!CreatePipe(&output, &written, nullptr, 0))
                return {.output = fmt::format("it could not be started, error {}", GetLastError())};
            SetHandleInformation(written, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
            STARTUPINFOW startup{.cb = sizeof(STARTUPINFOW), .dwFlags = STARTF_USESTDHANDLES};
            startup.hStdOutput = written;
            startup.hStdError = written;
            const bool is_started =
                CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE,
                               CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, nullptr, nullptr, &startup, &process);
            const auto error = GetLastError();
            CloseHandle(written);
            if (!is_started) {
                CloseHandle(output);
                return {.output = fmt::format("it could not be started, error {}", error)};
            }
        }

        ProcessResult result;
        std::array<char, 4096> part{};
        for (DWORD size = 0;
             ReadFile(output, part.data(), static_cast<DWORD>(part.size()), &size, nullptr) && size > 0;)
            result.output.append(part.data(), size);
        DWORD exit_code = 0;
        WaitForSingleObject(process.hProcess, INFINITE);
        if (GetExitCodeProcess(process.hProcess, &exit_code))
            result.exit_code = static_cast<int>(exit_code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        CloseHandle(output);
        return result;
    }
#else
    ProcessResult run_and_read(const std::vector<std::string>& arguments) {
        const auto argv = null_terminated(arguments);
        const SDL_PropertiesID options = SDL_CreateProperties();
        SDL_SetPointerProperty(options, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, const_cast<const char**>(argv.data()));
        SDL_SetNumberProperty(options, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
        SDL_SetNumberProperty(options, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
        SDL_SetBooleanProperty(options, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
        SDL_Process* process = start(options);
        if (!process)
            return {.output = SDL_GetError()};

        ProcessResult result;
        std::size_t size = 0;
        if (void* output = SDL_ReadProcess(process, &size, &result.exit_code)) {
            result.output.assign(static_cast<const char*>(output), size);
            SDL_free(output);
        }
        SDL_DestroyProcess(process);
        return result;
    }
#endif
} // namespace star::platform
