#include <SDL3/SDL_clipboard.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_misc.h>
#include <SDL3/SDL_process.h>
#include <SDL3/SDL_stdinc.h>
#include <spdlog/fmt/fmt.h>

#include "star/platform/system.hpp"

namespace star::platform {
    namespace detail {
        std::filesystem::path from_utf8(const char* path) {
            return path ? std::filesystem::path{reinterpret_cast<const char8_t*>(path)} : std::filesystem::path{};
        }
    } // namespace detail

    std::filesystem::path base_path() {
        return detail::from_utf8(SDL_GetBasePath());
    }

    std::filesystem::path user_data_path(const std::string& application) {
        char* folder = SDL_GetPrefPath(nullptr, application.c_str());
        auto path = detail::from_utf8(folder);
        SDL_free(folder);
        return path;
    }

    void show_folder(const std::filesystem::path& folder) {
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

    void show_error(const std::string& title, const std::string& message) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title.c_str(), message.c_str(), nullptr);
    }

    std::string clipboard_text() {
        char* text = SDL_GetClipboardText();
        std::string copy = text ? text : "";
        SDL_free(text);
        return copy;
    }

    void set_clipboard_text(const std::string& text) {
        SDL_SetClipboardText(text.c_str());
    }

    bool run_process(const std::vector<std::string>& arguments) {
        std::vector<const char*> argv;
        argv.reserve(arguments.size() + 1);
        for (const auto& argument : arguments)
            argv.push_back(argument.c_str());
        argv.push_back(nullptr);

        SDL_Process* process = SDL_CreateProcess(argv.data(), false);
        if (!process)
            return false;

        int exit_code = -1;
        const bool finished = SDL_WaitProcess(process, true, &exit_code);
        SDL_DestroyProcess(process);
        return finished && exit_code == 0;
    }
} // namespace star::platform
