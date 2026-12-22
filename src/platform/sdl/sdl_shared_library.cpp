#include <SDL3/SDL_loadso.h>

#include "star/platform/shared_library.hpp"

namespace star::platform {
    std::optional<SharedLibrary> SharedLibrary::load(const std::filesystem::path& file) {
        const auto name = file.u8string();
        auto* handle = SDL_LoadObject(reinterpret_cast<const char*>(name.c_str()));
        return handle ? std::optional{SharedLibrary{handle}} : std::nullopt;
    }

    void* SharedLibrary::find(const char* function) const {
        return reinterpret_cast<void*>(SDL_LoadFunction(static_cast<SDL_SharedObject*>(m_handle), function));
    }
} // namespace star::platform
