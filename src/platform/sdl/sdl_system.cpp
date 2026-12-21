#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_stdinc.h>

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

    void show_error(const std::string& title, const std::string& message) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title.c_str(), message.c_str(), nullptr);
    }
} // namespace star::platform
