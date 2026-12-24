#include "star/publish/android_tools.hpp"

#include <cstdlib>
#include <ranges>
#include <vector>

#include "star/core/platform.hpp"
#include "star/core/types.hpp"

namespace star::publish {
#ifdef STAR_PLATFORM_WINDOWS
    constexpr std::string_view PROGRAM_EXTENSION = ".exe";
#else
    constexpr std::string_view PROGRAM_EXTENSION = "";
#endif

    static std::filesystem::path from_environment(const char* name) {
        const char* value = std::getenv(name);
        return value ? std::filesystem::path{value} : std::filesystem::path{};
    }

    static std::vector<u64> version_in(const std::string& name) {
        std::vector<u64> numbers;
        for (std::size_t i = 0; i < name.size();) {
            if (name[i] < '0' || name[i] > '9') {
                ++i;
                continue;
            }
            std::size_t used = 0;
            numbers.push_back(std::stoull(name.substr(i), &used));
            i += used;
        }
        return numbers;
    }

    static std::filesystem::path newest_with(const std::filesystem::path& folder, const std::string& file) {
        std::filesystem::path newest;
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator{folder, ec})
            if (std::filesystem::exists(entry.path() / file, ec) &&
                (newest.empty() ||
                 version_in(newest.filename().string()) < version_in(entry.path().filename().string())))
                newest = entry.path();
        return newest;
    }

    static std::string java_program(const std::string& name) {
        const auto file = name + std::string{PROGRAM_EXTENSION};
        const std::filesystem::path studio =
#if defined(STAR_PLATFORM_WINDOWS)
            from_environment("ProgramFiles") / "Android" / "Android Studio" / "jbr";
#elif defined(STAR_PLATFORM_MACOS)
            "/Applications/Android Studio.app/Contents/jbr/Contents/Home";
#else
            "/opt/android-studio/jbr";
#endif
        std::error_code ec;
        for (const auto& home : {from_environment("JAVA_HOME"), studio})
            if (const auto program = home / "bin" / file; !home.empty() && std::filesystem::exists(program, ec))
                return program.string();
        return name;
    }

    std::optional<AndroidTools> AndroidTools::find() {
        for (const auto& sdk :
             {from_environment("ANDROID_HOME"), from_environment("ANDROID_SDK_ROOT"),
              from_environment("HOME") / "Library" / "Android" / "sdk", from_environment("HOME") / "Android" / "Sdk",
              from_environment("LOCALAPPDATA") / "Android" / "Sdk"}) {
            const auto build_tools = newest_with(sdk / "build-tools", "lib/apksigner.jar");
            const auto platform = newest_with(sdk / "platforms", "android.jar");
            if (!build_tools.empty() && !platform.empty())
                return AndroidTools{sdk, build_tools, platform / "android.jar", java_program("java"),
                                    java_program("keytool")};
        }
        return std::nullopt;
    }

    std::string AndroidTools::program(const std::filesystem::path& folder, const std::string& name) const {
        return (sdk / folder / (name + std::string{PROGRAM_EXTENSION})).string();
    }
} // namespace star::publish
