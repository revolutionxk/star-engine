#include "dotnet_runtime.hpp"

#include <algorithm>
#include <cstdlib>
#include <ranges>
#include <vector>

#include <spdlog/fmt/fmt.h>

#include "star/core/file.hpp"
#include "star/core/logger.hpp"
#include "star/core/platform.hpp"
#include "star/platform/shared_library.hpp"

namespace star::scripting {
    using HostChar = std::filesystem::path::value_type;
    using Handle = void*;

    struct InitializeParameters {
        std::size_t size;
        const HostChar* host_path;
        const HostChar* dotnet_root;
    };

    using Initialize = i32(const HostChar* config, const InitializeParameters* parameters, Handle* context);
    using GetDelegate = i32(Handle context, i32 kind, void** delegate);
    using Close = i32(Handle context);
    using LoadAssembly = i32(const HostChar* assembly, const HostChar* type, const HostChar* method,
                             const HostChar* delegate_type, void* reserved, void** function);

    constexpr i32 LOAD_ASSEMBLY_AND_GET_FUNCTION = 5;
    constexpr const char* CONFIG = "Star.Engine.runtimeconfig.json";

#if defined(STAR_PLATFORM_WINDOWS)
    constexpr const char* HOST_LIBRARY = "hostfxr.dll";
#elif defined(STAR_PLATFORM_MACOS)
    constexpr const char* HOST_LIBRARY = "libhostfxr.dylib";
#else
    constexpr const char* HOST_LIBRARY = "libhostfxr.so";
#endif

    static std::vector<u32> version_of(const std::filesystem::path& folder) {
        std::vector<u32> numbers;
        for (const auto part : folder.filename().string() | std::views::split('.'))
            numbers.push_back(
                static_cast<u32>(std::strtoul(std::string{part.begin(), part.end()}.c_str(), nullptr, 10)));
        return numbers;
    }

    static std::filesystem::path newest_host_in(const std::filesystem::path& dotnet) {
        std::filesystem::path newest;
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator{dotnet / "host" / "fxr", ec})
            if (std::filesystem::exists(entry.path() / HOST_LIBRARY, ec) &&
                (newest.empty() || version_of(newest) < version_of(entry.path())))
                newest = entry.path();
        return newest.empty() ? newest : newest / HOST_LIBRARY;
    }

    static std::filesystem::path from_environment(const char* name) {
        const char* value = std::getenv(name);
        return value && *value ? std::filesystem::path{value} : std::filesystem::path{};
    }

    static std::vector<std::filesystem::path> usual_places() {
        std::vector<std::filesystem::path> places{from_environment("DOTNET_ROOT")};
#if defined(STAR_PLATFORM_WINDOWS)
        if (const auto programs = from_environment("ProgramFiles"); !programs.empty())
            places.push_back(programs / "dotnet");
        if (const auto home = from_environment("USERPROFILE"); !home.empty())
            places.push_back(home / ".dotnet");
#else
        if (const auto registered = read_file("/etc/dotnet/install_location")) {
            const std::string text{registered->begin(), registered->end()};
            places.emplace_back(text.substr(0, text.find_first_of("\r\n")));
        }
        if (const auto home = from_environment("HOME"); !home.empty())
            places.push_back(home / ".dotnet");
        for (const char* place :
             {"/usr/local/share/dotnet", "/opt/homebrew/opt/dotnet/libexec", "/usr/local/opt/dotnet/libexec",
              "/usr/share/dotnet", "/usr/lib/dotnet", "/usr/lib64/dotnet"})
            places.emplace_back(place);
#endif
        return places;
    }

    std::filesystem::path find_dotnet(const std::filesystem::path& managed_folder) {
        if (const auto own = managed_folder.parent_path() / "dotnet"; !newest_host_in(own).empty())
            return own;
        for (const auto& place : usual_places())
            if (!place.empty() && !newest_host_in(place).empty())
                return place;
        return {};
    }

    Result<DotnetRuntime, ScriptError> DotnetRuntime::start(const std::filesystem::path& managed_folder) {
        const auto config = managed_folder / CONFIG;
        std::error_code ec;
        if (!std::filesystem::exists(config, ec))
            return fail(ScriptError::EngineMissing, config.string());
        const auto dotnet = find_dotnet(managed_folder);
        if (dotnet.empty())
            return fail(ScriptError::RuntimeMissing);

        const auto library = newest_host_in(dotnet);
        const auto host = platform::SharedLibrary::load(library);
        if (!host)
            return fail(ScriptError::RuntimeFailed, library.string(), "it could not be loaded");
        const auto initialize = reinterpret_cast<Initialize*>(host->find("hostfxr_initialize_for_runtime_config"));
        const auto get_delegate = reinterpret_cast<GetDelegate*>(host->find("hostfxr_get_runtime_delegate"));
        const auto close = reinterpret_cast<Close*>(host->find("hostfxr_close"));
        if (!initialize || !get_delegate || !close)
            return fail(ScriptError::RuntimeFailed, library.string(), "it is not a .NET host");

        const InitializeParameters parameters{sizeof(parameters), nullptr, dotnet.c_str()};
        Handle context = nullptr;
        const i32 started = initialize(config.c_str(), &parameters, &context);
        DotnetRuntime runtime;
        runtime.m_folder = managed_folder;
        const i32 found =
            started >= 0 && context ? get_delegate(context, LOAD_ASSEMBLY_AND_GET_FUNCTION, &runtime.m_load) : started;
        if (context)
            close(context);
        if (!runtime.m_load)
            return fail(ScriptError::RuntimeFailed, dotnet.string(),
                        fmt::format("error {:#010x}", static_cast<u32>(found)));
        STAR_LOG_INFO(LogCategory::Scripting, ".NET is running from {}", dotnet.string());
        return runtime;
    }

    void* DotnetRuntime::find(const std::string& assembly, const std::string& type, const std::string& method) const {
        const auto* unmanaged_callers_only = reinterpret_cast<const HostChar*>(-1);
        const auto file = m_folder / (assembly + ".dll");
        const std::filesystem::path type_name{type + ", " + assembly};
        const std::filesystem::path method_name{method};
        void* function = nullptr;
        const i32 result = reinterpret_cast<LoadAssembly*>(m_load)(file.c_str(), type_name.c_str(), method_name.c_str(),
                                                                   unmanaged_callers_only, nullptr, &function);
        if (result != 0)
            STAR_LOG_ERROR(LogCategory::Scripting, "{}.{} was not found in {} (error {:#010x})", type, method,
                           file.string(), static_cast<u32>(result));
        return function;
    }
} // namespace star::scripting
