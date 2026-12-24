#include <cstdlib>
#include <string>
#include <vector>

#include <spdlog/fmt/fmt.h>

#include <nlohmann/json.hpp>

#include "dotnet_runtime.hpp"
#include "star/core/json_file.hpp"
#include "star/core/logger.hpp"
#include "star/platform/shared_library.hpp"
#include "star/platform/system.hpp"

namespace star::scripting {
    using Initialize = i32(const char* executable, const char* name, i32 count, const char** keys, const char** values,
                           void** host, u32* domain);
    using CreateDelegate = i32(void* host, u32 domain, const char* assembly, const char* type, const char* method,
                               void** function);

    constexpr const char* CONFIG = "Star.Engine.runtimeconfig.json";
    constexpr const char* RUNTIME_LIBRARY = "libcoreclr.dylib";

    struct RuntimeProperty {
        std::string key;
        std::string value;
    };

    static std::string assemblies_in(const std::vector<std::filesystem::path>& folders) {
        std::string list;
        std::error_code ec;
        for (const auto& folder : folders)
            for (const auto& entry : std::filesystem::directory_iterator{folder, ec})
                if (entry.path().extension() == ".dll")
                    list += (list.empty() ? "" : ":") + entry.path().string();
        return list;
    }

    static void add_settings(std::vector<RuntimeProperty>& properties, const nlohmann::json& config) {
        const auto settings = config.value("/runtimeOptions/configProperties"_json_pointer, nlohmann::json::object());
        for (const auto& [key, value] : settings.items())
            properties.push_back({key, value.is_string() ? value.get<std::string>() : value.dump()});
    }

    Result<DotnetRuntime, ScriptError> DotnetRuntime::start(const ScriptFolders& folders) {
        const auto config = read_json(folders.managed / CONFIG);
        if (!config)
            return fail(ScriptError::EngineMissing, (folders.managed / CONFIG).string());
        setenv("DOTNET_ReadyToRun", "0", 0);
        const auto library = folders.dotnet / RUNTIME_LIBRARY;
        std::error_code ec;
        if (!std::filesystem::exists(library, ec))
            return fail(ScriptError::RuntimeMissing);

        const auto runtime_library = platform::SharedLibrary::load(library);
        if (!runtime_library)
            return fail(ScriptError::RuntimeFailed, library.string(), "it could not be loaded");
        const auto initialize = reinterpret_cast<Initialize*>(runtime_library->find("coreclr_initialize"));
        DotnetRuntime runtime;
        runtime.m_folder = folders.managed;
        runtime.m_load = runtime_library->find("coreclr_create_delegate");
        if (!initialize || !runtime.m_load)
            return fail(ScriptError::RuntimeFailed, library.string(), "it is not a .NET runtime");

        std::vector<RuntimeProperty> properties{
            {"TRUSTED_PLATFORM_ASSEMBLIES", assemblies_in({folders.dotnet, folders.managed})},
            {"NATIVE_DLL_SEARCH_DIRECTORIES", folders.dotnet.string() + "/"},
            {"APP_CONTEXT_BASE_DIRECTORY", folders.managed.string() + "/"},
        };
        add_settings(properties, *config);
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
            return fail(ScriptError::RuntimeFailed, folders.dotnet.string(),
                        fmt::format("error {:#010x}", static_cast<u32>(result)));
        STAR_LOG_INFO(LogCategory::Scripting, ".NET is running from {}", folders.dotnet.string());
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
