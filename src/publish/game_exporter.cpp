#include "star/publish/game_exporter.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>

#include <spdlog/fmt/fmt.h>

#include "android_package.hpp"
#include "star/core/platform.hpp"
#include "star/platform/system.hpp"
#include "star/runtime/game_manifest.hpp"
#include "xml.hpp"

namespace star::publish {
    struct GameLayout {
        std::filesystem::path location;
        std::filesystem::path executable;
        std::filesystem::path pack;
    };

    static std::string_view folder_name(const System system) {
        switch (system) {
            case System::MacOS:
                return "macos";
            case System::Windows:
                return "windows";
            case System::IPhoneSimulator:
                return "ios-simulator";
            case System::Android:
                return "android";
            case System::Linux:
            default:
                return "linux";
        }
    }

    static std::string_view executable_extension(const System system) {
        return system == System::Windows ? ".exe" : "";
    }

    static GameLayout layout_for(const project::Project& project, const System system) {
        const auto builds = project.root() / project::layout::BUILDS / folder_name(system);
        const auto name = file_name_for(project.name());
        const auto app = builds / (name + ".app");
        if (system == System::MacOS)
            return {app, app / "Contents" / "MacOS" / name, app / "Contents" / "Resources" / runtime::PACK_FILE};
        if (system == System::IPhoneSimulator)
            return {app, app / name, app / runtime::PACK_FILE};
        if (system == System::Android)
            return {builds / (name + ".apk"), {}, builds / "Parts" / runtime::PACK_FILE};

        const auto folder = builds / name;
        return {folder, folder / (name + std::string{executable_extension(system)}), folder / runtime::PACK_FILE};
    }

    static bool install_player(const std::filesystem::path& player, const std::filesystem::path& target) {
        auto partial = target;
        partial += ".partial";

        using std::filesystem::perms;
        std::error_code ec;
        std::filesystem::copy_file(player, partial, std::filesystem::copy_options::overwrite_existing, ec);
        if (!ec)
            std::filesystem::permissions(
                partial,
                perms::owner_all | perms::group_read | perms::group_exec | perms::others_read | perms::others_exec, ec);
        if (!ec)
            std::filesystem::rename(partial, target, ec);
        return !ec;
    }

    static bool is_forbidden_in_file_names(const char c) {
        return static_cast<unsigned char>(c) < 32 || std::string_view{"<>:\"/\\|?*"}.contains(c);
    }

    static bool is_reserved_on_windows(const std::string& name) {
        std::string device = name.substr(0, name.find('.'));
        std::ranges::transform(device, device.begin(), [](const unsigned char c) { return std::toupper(c); });
        if (device.size() == 4 && std::isdigit(static_cast<unsigned char>(device.back())))
            return device.starts_with("COM") || device.starts_with("LPT");
        return device == "CON" || device == "PRN" || device == "AUX" || device == "NUL";
    }

    std::string escape_xml(const std::string& text) {
        std::string escaped;
        for (const char c : text) {
            if (c == '&')
                escaped += "&amp;";
            else if (c == '<')
                escaped += "&lt;";
            else if (c == '>')
                escaped += "&gt;";
            else if (c == '"')
                escaped += "&quot;";
            else
                escaped += c;
        }
        return escaped;
    }

    static std::string bundle_id(const std::string& title) {
        std::string id = "com.starengine.";
        for (const char c : title) {
            const auto byte = static_cast<unsigned char>(c);
            id += byte < 128 && std::isalnum(byte) ? static_cast<char>(std::tolower(byte)) : '-';
        }
        return id;
    }

    constexpr std::string_view MAC_INFO = R"(    <key>LSMinimumSystemVersion</key>
    <string>13.3</string>
    <key>NSHighResolutionCapable</key>
    <true/>
)";

    constexpr std::string_view PHONE_INFO = R"(    <key>CFBundleSupportedPlatforms</key>
    <array>
        <string>iPhoneSimulator</string>
    </array>
    <key>MinimumOSVersion</key>
    <string>17.0</string>
    <key>LSRequiresIPhoneOS</key>
    <true/>
    <key>UIDeviceFamily</key>
    <array>
        <integer>1</integer>
        <integer>2</integer>
    </array>
    <key>UILaunchScreen</key>
    <dict/>
    <key>UIStatusBarHidden</key>
    <true/>
    <key>UIRequiresFullScreen</key>
    <true/>
    <key>UISupportedInterfaceOrientations</key>
    <array>
        <string>UIInterfaceOrientationLandscapeLeft</string>
        <string>UIInterfaceOrientationLandscapeRight</string>
    </array>
    <key>CADisableMinimumFrameDurationOnPhone</key>
    <true/>
    <key>NSLocalNetworkUsageDescription</key>
    <string>To play with people near you.</string>
)";

    static bool write_bundle_info(const std::filesystem::path& file_name, const std::string& title,
                                  const System system) {
        std::ofstream file{file_name, std::ios::binary};
        file << fmt::format(R"(<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key>
    <string>{0}</string>
    <key>CFBundleDisplayName</key>
    <string>{0}</string>
    <key>CFBundleExecutable</key>
    <string>{1}</string>
    <key>CFBundleIdentifier</key>
    <string>{2}</string>
    <key>CFBundlePackageType</key>
    <string>APPL</string>
    <key>CFBundleInfoDictionaryVersion</key>
    <string>6.0</string>
    <key>CFBundleShortVersionString</key>
    <string>1.0</string>
    <key>CFBundleVersion</key>
    <string>1</string>
{3}</dict>
</plist>
)",
                            escape_xml(title), escape_xml(file_name_for(title)), bundle_id(title),
                            system == System::MacOS ? MAC_INFO : PHONE_INFO);
        file.flush();
        return file.good();
    }

    static bool sign_bundle(const std::filesystem::path& app) {
#ifdef STAR_PLATFORM_MACOS
        return platform::run_process({"/usr/bin/codesign", "--force", "--sign", "-", app.string()});
#else
        (void)app;
        return false;
#endif
    }

    std::string_view label(const System system) {
        switch (system) {
            case System::MacOS:
                return "macOS";
            case System::Windows:
                return "Windows";
            case System::IPhoneSimulator:
                return "iPhone Simulator";
            case System::Android:
                return "Android";
            case System::Linux:
            default:
                return "Linux";
        }
    }

    System host_system() {
#if defined(STAR_PLATFORM_WINDOWS)
        return System::Windows;
#elif defined(STAR_PLATFORM_MACOS)
        return System::MacOS;
#else
        return System::Linux;
#endif
    }

    std::filesystem::path player_folder(const std::filesystem::path& players, const System system) {
        return players / folder_name(system);
    }

    std::filesystem::path player_file(const std::filesystem::path& players, const System system) {
        const auto folder = player_folder(players, system);
        if (system == System::Android) {
            const auto found = android_players(folder);
            return (found.empty() ? folder / "arm64-v8a" : found.front()) / "player.so";
        }
        return folder / ("player" + std::string{executable_extension(system)});
    }

    std::string file_name_for(const std::string& title) {
        std::string name = title;
        std::ranges::replace_if(name, is_forbidden_in_file_names, '_');
        name.erase(name.find_last_not_of(". ") + 1);
        if (is_reserved_on_windows(name))
            name.insert(0, 1, '_');
        return name.empty() ? "Game" : name;
    }

    std::string_view describe(const ExportError error) {
        switch (error) {
            case ExportError::PlayerMissing:
                return "the player for this system is not installed";
            case ExportError::SceneMissing:
                return "the first scene is missing or damaged";
            case ExportError::ScriptsUnsupported:
                return "the player for this system can't run C# scripts";
            case ExportError::CodeRejected:
                return "the code has errors";
            case ExportError::WriteFailed:
                return "the game files could not be written";
            case ExportError::AndroidToolsMissing:
                return "the Android SDK was not found. It comes with Android Studio";
            case ExportError::ToolFailed:
                return "a tool of the Android SDK failed";
        }
        return "unknown error";
    }

    static std::error_code install_scripts(const scripting::ScriptFolders& from, const scripting::ScriptFolders& to) {
        using std::filesystem::copy_options;
        std::error_code ec;
        std::filesystem::copy(from.managed, to.managed, copy_options::recursive | copy_options::overwrite_existing, ec);
        if (!ec && !std::filesystem::exists(to.dotnet / "LICENSE.TXT", ec))
            std::filesystem::copy(from.dotnet, to.dotnet, copy_options::recursive | copy_options::overwrite_existing,
                                  ec);
        return ec;
    }

    Result<ExportedGame, ExportError> export_game(const project::Project& project, const System system,
                                                  const std::filesystem::path& players,
                                                  const scripting::CompiledCode& code, const CookProgress& progress) {
        const auto player = player_file(players, system);
        const auto support = scripting::ScriptFolders::in(player.parent_path());
        std::error_code ec;
        if (!std::filesystem::is_regular_file(player, ec))
            return fail(ExportError::PlayerMissing, player.string());
        for (const auto& folder : {support.managed, support.dotnet})
            if (code.is_usable() && !std::filesystem::is_directory(folder, ec))
                return fail(ExportError::ScriptsUnsupported, folder.string());

        const auto [location, executable, pack] = layout_for(project, system);
        for (const auto& file : {executable, pack}) {
            if (!file.empty())
                std::filesystem::create_directories(file.parent_path(), ec);
            if (ec)
                return fail(ExportError::WriteFailed, file.parent_path().string(), ec.message());
        }

        const bool is_phone = system == System::IPhoneSimulator || system == System::Android;
        auto cook = cook_project(project, pack, code, progress,
                                 is_phone ? graphics::BlockFamily::Mobile : graphics::BlockFamily::Desktop);
        if (!cook)
            return fail(cook.error() == CookError::SceneMissing ? ExportError::SceneMissing : ExportError::WriteFailed,
                        cook.error().subject, cook.error().detail);

        if (system == System::Android) {
            const auto id = android_id(bundle_id(project.name()));
            return write_android_package({.title = project.name(),
                                          .id = id,
                                          .players = player_folder(players, system),
                                          .pack = pack,
                                          .parts = pack.parent_path(),
                                          .target = location,
                                          .has_scripts = code.is_usable()})
                .transform([&] { return ExportedGame{location, id, std::move(*cook), true}; });
        }

        if (code.is_usable())
            if (const auto error = install_scripts(support, scripting::ScriptFolders::in(pack.parent_path())))
                return fail(ExportError::WriteFailed, pack.parent_path().string(), error.message());

        const bool is_bundle = is_phone || system == System::MacOS;
        const auto info = (is_phone ? location : location / "Contents") / "Info.plist";
        if (!install_player(player, executable) || (is_bundle && !write_bundle_info(info, project.name(), system)))
            return fail(ExportError::WriteFailed, location.string());

        return ExportedGame{location, bundle_id(project.name()), std::move(*cook), !is_bundle || sign_bundle(location)};
    }

} // namespace star::publish
