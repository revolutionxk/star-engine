#include "star/publish/game_exporter.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>

#include <spdlog/fmt/fmt.h>

#include "star/core/platform.hpp"
#include "star/platform/system.hpp"
#include "star/runtime/game_manifest.hpp"

namespace star::publish {
    namespace detail {
        struct GameLayout {
            std::filesystem::path location;
            std::filesystem::path executable;
            std::filesystem::path pack;
        };

        std::string_view folder_name(const System system) {
            switch (system) {
                case System::MacOS:
                    return "macos";
                case System::Windows:
                    return "windows";
                case System::Linux:
                default:
                    return "linux";
            }
        }

        std::string_view executable_extension(const System system) {
            return system == System::Windows ? ".exe" : "";
        }

        GameLayout layout_for(const project::Project& project, const System system) {
            const auto builds = project.root() / project::layout::BUILDS / folder_name(system);
            const auto name = file_name_for(project.name());
            if (system == System::MacOS) {
                const auto app = builds / (name + ".app");
                return {app, app / "Contents" / "MacOS" / name, app / "Contents" / "Resources" / runtime::PACK_FILE};
            }

            const auto folder = builds / name;
            return {folder, folder / (name + std::string{executable_extension(system)}), folder / runtime::PACK_FILE};
        }

        bool install_player(const std::filesystem::path& player, const std::filesystem::path& target) {
            auto partial = target;
            partial += ".partial";

            using std::filesystem::perms;
            std::error_code ec;
            std::filesystem::copy_file(player, partial, std::filesystem::copy_options::overwrite_existing, ec);
            if (!ec)
                std::filesystem::permissions(partial,
                                             perms::owner_all | perms::group_read | perms::group_exec |
                                                 perms::others_read | perms::others_exec,
                                             ec);
            if (!ec)
                std::filesystem::rename(partial, target, ec);
            return !ec;
        }

        bool is_forbidden_in_file_names(const char c) {
            return static_cast<unsigned char>(c) < 32 || std::string_view{"<>:\"/\\|?*"}.contains(c);
        }

        bool is_reserved_on_windows(const std::string& name) {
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
                else
                    escaped += c;
            }
            return escaped;
        }

        std::string bundle_id(const std::string& title) {
            std::string id = "com.starengine.";
            for (const char c : title) {
                const auto byte = static_cast<unsigned char>(c);
                id += byte < 128 && std::isalnum(byte) ? static_cast<char>(std::tolower(byte)) : '-';
            }
            return id;
        }

        bool write_bundle_info(const std::filesystem::path& app, const std::string& title) {
            std::ofstream file{app / "Contents" / "Info.plist", std::ios::binary};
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
    <key>LSMinimumSystemVersion</key>
    <string>13.3</string>
    <key>NSHighResolutionCapable</key>
    <true/>
</dict>
</plist>
)",
                                escape_xml(title), escape_xml(file_name_for(title)), bundle_id(title));
            file.flush();
            return file.good();
        }

        bool sign_bundle(const std::filesystem::path& app) {
#ifdef STAR_PLATFORM_MACOS
            return platform::run_process({"/usr/bin/codesign", "--force", "--sign", "-", app.string()});
#else
            (void)app;
            return false;
#endif
        }
    } // namespace detail

    std::string_view label(const System system) {
        switch (system) {
            case System::MacOS:
                return "macOS";
            case System::Windows:
                return "Windows";
            case System::Linux:
            default:
                return "Linux";
        }
    }

    std::filesystem::path player_file(const std::filesystem::path& players, const System system) {
        return players / detail::folder_name(system) / ("player" + std::string{detail::executable_extension(system)});
    }

    std::string file_name_for(const std::string& title) {
        std::string name = title;
        std::ranges::replace_if(name, detail::is_forbidden_in_file_names, '_');
        name.erase(name.find_last_not_of(". ") + 1);
        if (detail::is_reserved_on_windows(name))
            name.insert(0, 1, '_');
        return name.empty() ? "Game" : name;
    }

    std::string_view describe(const ExportError error) {
        switch (error) {
            case ExportError::PlayerMissing:
                return "the player for this system is not installed";
            case ExportError::SceneMissing:
                return "the first scene is missing or damaged";
            case ExportError::WriteFailed:
            default:
                return "the game files could not be written";
        }
    }

    std::expected<ExportedGame, ExportError> export_game(const project::Project& project, const System system,
                                                         const std::filesystem::path& players,
                                                         const CookProgress& progress) {
        const auto player = player_file(players, system);
        std::error_code ec;
        if (!std::filesystem::is_regular_file(player, ec))
            return std::unexpected(ExportError::PlayerMissing);

        const auto [location, executable, pack] = detail::layout_for(project, system);
        for (const auto& file : {executable, pack}) {
            std::filesystem::create_directories(file.parent_path(), ec);
            if (ec)
                return std::unexpected(ExportError::WriteFailed);
        }

        auto cook = cook_project(project, pack, progress);
        if (!cook)
            return std::unexpected(cook.error() == CookError::SceneMissing ? ExportError::SceneMissing
                                                                           : ExportError::WriteFailed);

        const bool is_bundle = system == System::MacOS;
        if (!detail::install_player(player, executable) ||
            (is_bundle && !detail::write_bundle_info(location, project.name())))
            return std::unexpected(ExportError::WriteFailed);

        return ExportedGame{location, std::move(*cook), !is_bundle || detail::sign_bundle(location)};
    }
} // namespace star::publish
