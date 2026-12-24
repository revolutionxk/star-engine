#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <dlfcn.h>
#include <fcntl.h>
#include <spdlog/fmt/fmt.h>
#include <sys/mman.h>
#include <unistd.h>

#include <nlohmann/json.hpp>

#include "dotnet_runtime.hpp"
#include "star/core/file.hpp"
#include "star/core/logger.hpp"
#include "star/core/platform.hpp"
#include "star/platform/shared_library.hpp"
#include "star/platform/system.hpp"

namespace star::scripting {
    using Initialize = i32(const char* executable, const char* name, i32 count, const char** keys, const char** values,
                           void** host, u32* domain);
    using CreateDelegate = i32(void* host, u32 domain, const char* assembly, const char* type, const char* method,
                               void** function);

    struct HostContract {
        std::size_t size{sizeof(HostContract)};
        void* context{nullptr};
        void* get_property{nullptr};
        void* probe_bundle{nullptr};
        void* find_native{nullptr};
        bool (*find_assembly)(const char* path, void** data, i64* size){nullptr};
        void* find_native_code{nullptr};
    };

    struct Assembly {
        void* data{nullptr};
        i64 size{0};
    };

    struct RuntimeProperty {
        std::string key;
        std::string value;
    };

    constexpr const char* CONFIG = "Star.Engine.runtimeconfig.json";
#ifdef STAR_PLATFORM_ANDROID
    constexpr const char* RUNTIME_LIBRARY = "libcoreclr.so";
#else
    constexpr const char* RUNTIME_LIBRARY = "libcoreclr.dylib";
#endif

#if defined(STAR_PLATFORM_ANDROID) && defined(__aarch64__)
    constexpr const char* PROCESSOR = "arm64-v8a";
#elif defined(STAR_PLATFORM_ANDROID)
    constexpr const char* PROCESSOR = "x86_64";
#else
    constexpr const char* PROCESSOR = "";
#endif

    static std::filesystem::path libraries_of([[maybe_unused]] const ScriptFolders& folders) {
#ifdef STAR_PLATFORM_ANDROID
        Dl_info own{};
        dladdr(reinterpret_cast<const void*>(&libraries_of), &own);
        return std::filesystem::path{own.dli_fname}.parent_path();
#else
        return folders.dotnet;
#endif
    }

    static Assembly map(const FilePart& part) {
        const int file = open(part.path.c_str(), O_RDONLY | O_CLOEXEC);
        if (file < 0)
            return {};
        std::error_code ec;
        const u64 size = part.size ? *part.size : std::filesystem::file_size(part.path, ec);
        const u64 before = part.offset % static_cast<u64>(sysconf(_SC_PAGESIZE));
        auto* start = mmap(nullptr, size + before, PROT_READ | PROT_WRITE, MAP_PRIVATE, file,
                           static_cast<off_t>(part.offset - before));
        close(file);
        return start != MAP_FAILED ? Assembly{static_cast<u8*>(start) + before, static_cast<i64>(size)} : Assembly{};
    }

    static std::map<std::string, Assembly, std::less<>>& assemblies() {
        static std::map<std::string, Assembly, std::less<>> all;
        return all;
    }

    static bool find_assembly(const char* path, void** data, i64* size) {
        const std::string_view text{path};
        const auto found = assemblies().find(text.substr(text.rfind('/') + 1));
        if (found == assemblies().end() || !found->second.data)
            return false;
        *data = found->second.data;
        *size = found->second.size;
        return true;
    }

    static std::string read_assemblies(const ScriptFolders& folders) {
        std::string list;
        for (const auto& folder : {folders.dotnet / PROCESSOR, folders.managed})
            for (const auto& [name, content] : platform::shipped_files(folder)) {
                if (!name.ends_with(".dll"))
                    continue;
                assemblies()[name] = map(content);
                list += (list.empty() ? "/" : ":/") + name;
            }
        return list;
    }

    static void add_settings(std::vector<RuntimeProperty>& properties, const nlohmann::json& config) {
        const auto settings = config.value("/runtimeOptions/configProperties"_json_pointer, nlohmann::json::object());
        for (const auto& [key, value] : settings.items())
            properties.push_back({key, value.is_string() ? value.get<std::string>() : value.dump()});
    }

    Result<DotnetRuntime, ScriptError> DotnetRuntime::start(const ScriptFolders& folders) {
        const auto settings = read_file(platform::shipped_file(folders.managed / CONFIG));
        const auto config = settings ? nlohmann::json::parse(*settings, nullptr, false) : nlohmann::json{};
        if (!config.is_object())
            return fail(ScriptError::EngineMissing, (folders.managed / CONFIG).string());
#ifdef STAR_PLATFORM_IOS
        setenv("DOTNET_ReadyToRun", "0", 0);
#endif
        const auto libraries = libraries_of(folders);
        const auto library = libraries / RUNTIME_LIBRARY;
        const auto runtime_library = platform::SharedLibrary::load(library);
        if (!runtime_library)
            return fail(ScriptError::RuntimeFailed, library.string(), "it could not be loaded");
        const auto initialize = reinterpret_cast<Initialize*>(runtime_library->find("coreclr_initialize"));
        DotnetRuntime runtime;
        runtime.m_folder = folders.managed;
        runtime.m_load = runtime_library->find("coreclr_create_delegate");
        if (!initialize || !runtime.m_load)
            return fail(ScriptError::RuntimeFailed, library.string(), "it is not a .NET runtime");

        static const HostContract contract{.find_assembly = &find_assembly};
        std::vector<RuntimeProperty> properties{
            {"TRUSTED_PLATFORM_ASSEMBLIES", read_assemblies(folders)},
            {"NATIVE_DLL_SEARCH_DIRECTORIES", libraries.string() + "/"},
            {"APP_CONTEXT_BASE_DIRECTORY", platform::base_path().string()},
            {"HOST_RUNTIME_CONTRACT", fmt::format("{}", fmt::ptr(&contract))},
        };
        add_settings(properties, config);
        std::vector<const char*> keys;
        std::vector<const char*> values;
        for (const auto& [key, value] : properties) {
            keys.push_back(key.c_str());
            values.push_back(value.c_str());
        }
        const i32 result =
            initialize(platform::executable_path().c_str(), "Star Engine", static_cast<i32>(properties.size()),
                       keys.data(), values.data(), &runtime.m_host, &runtime.m_domain);
        if (result < 0)
            return fail(ScriptError::RuntimeFailed, libraries.string(),
                        fmt::format("error {:#010x}", static_cast<u32>(result)));
        STAR_LOG_INFO(LogCategory::Scripting, ".NET is running from {}", libraries.string());
        return runtime;
    }

    void* DotnetRuntime::find(const std::string& assembly, const std::string& type, const std::string& method) const {
        void* function = nullptr;
        const i32 result = reinterpret_cast<CreateDelegate*>(m_load)(m_host, m_domain, assembly.c_str(), type.c_str(),
                                                                     method.c_str(), &function);
        if (result < 0)
            STAR_LOG_ERROR(LogCategory::Scripting, "{}.{} was not found in {} (error {:#010x})", type, method, assembly,
                           static_cast<u32>(result));
        return function;
    }
} // namespace star::scripting
