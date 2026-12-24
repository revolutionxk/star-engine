#include "android_package.hpp"

#include <cctype>
#include <cstdlib>

#include <spdlog/fmt/fmt.h>

#include "star/core/file.hpp"
#include "star/platform/system.hpp"
#include "star/publish/android_tools.hpp"
#include "star/runtime/game_manifest.hpp"
#include "xml.hpp"
#include "zip_writer.hpp"

namespace star::publish {
    constexpr u32 LIBRARY_ALIGNMENT = 16384;
    constexpr const char* OLDEST_ANDROID = "29";
    constexpr const char* TARGET_ANDROID = "36";
    constexpr const char* KEY_NAME = "androiddebugkey";
    constexpr const char* KEY_PASSWORD = "android";

    constexpr std::string_view MANIFEST = R"(<?xml version="1.0" encoding="utf-8"?>
<manifest xmlns:android="http://schemas.android.com/apk/res/android" package="{1}">
    <uses-feature android:name="android.hardware.vulkan.version" android:version="0x401000" android:required="true"/>
    <uses-feature android:name="android.hardware.touchscreen" android:required="false"/>
    <uses-feature android:name="android.hardware.gamepad" android:required="false"/>
    <uses-permission android:name="android.permission.INTERNET"/>
    <uses-permission android:name="android.permission.VIBRATE"/>
    <application android:label="{0}" android:appCategory="game" android:isGame="true" android:allowBackup="true"
        android:extractNativeLibs="false" android:theme="@android:style/Theme.NoTitleBar.Fullscreen">
        <activity android:name="{2}" android:exported="true" android:launchMode="singleInstance"
            android:alwaysRetainTaskState="true" android:screenOrientation="sensorLandscape"
            android:configChanges="layoutDirection|locale|grammaticalGender|fontScale|fontWeightAdjustment|orientation|uiMode|screenLayout|screenSize|smallestScreenSize|keyboard|keyboardHidden|navigation">
            <intent-filter>
                <action android:name="android.intent.action.MAIN"/>
                <category android:name="android.intent.category.LAUNCHER"/>
            </intent-filter>
        </activity>
    </application>
</manifest>
)";

    static Result<void, ExportError> run(const std::vector<std::string>& arguments) {
        const auto result = platform::run_and_read(arguments);
        if (result.exit_code != 0)
            return fail(ExportError::ToolFailed, arguments.front(), result.output);
        return {};
    }

    static bool add_folder(ZipWriter& zip, const std::string& prefix, const std::filesystem::path& folder,
                           const std::string_view extension, const u32 alignment = 4) {
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator{folder, ec})
            if (entry.is_regular_file(ec) && (extension.empty() || entry.path().extension() == extension) &&
                !zip.add(prefix + entry.path().filename().string(), entry.path(), alignment))
                return false;
        return !ec;
    }

    static bool write_parts(const AndroidPackage& package, const std::filesystem::path& linked,
                            const std::filesystem::path& target) {
        ZipWriter zip{target};
        bool is_written = add_folder(zip, "", linked, "") && zip.add("classes.dex", package.players / "classes.dex") &&
                          zip.add(std::string{"assets/"} + runtime::PACK_FILE, package.pack);
        bool has_managed = false;
        for (const auto& player : android_players(package.players)) {
            const auto processor = player.filename().string();
            const auto libraries = "lib/" + processor + "/";
            is_written = is_written && zip.add(libraries + "libmain.so", player / "player.so", LIBRARY_ALIGNMENT) &&
                         add_folder(zip, libraries, player / "dotnet", ".so", LIBRARY_ALIGNMENT);
            if (!package.has_scripts)
                continue;
            is_written =
                is_written && add_folder(zip, "assets/dotnet/" + processor + "/", player / "dotnet", ".dll") &&
                (std::exchange(has_managed, true) || (add_folder(zip, "assets/managed/", player / "managed", ".dll") &&
                                                      add_folder(zip, "assets/managed/", player / "managed", ".json")));
        }
        return is_written && zip.finish();
    }

    static Result<std::filesystem::path, ExportError> debug_key(const AndroidTools& tools) {
        const char* home = std::getenv("ANDROID_USER_HOME");
        const char* user = std::getenv("HOME") ? std::getenv("HOME") : std::getenv("USERPROFILE");
        const auto folder = home ? std::filesystem::path{home} : std::filesystem::path{user ? user : "."} / ".android";
        const auto file = folder / "debug.keystore";
        std::error_code ec;
        if (std::filesystem::exists(file, ec))
            return file;
        std::filesystem::create_directories(folder, ec);
        return run({tools.keytool, "-genkeypair", "-keystore", file.string(), "-storepass", KEY_PASSWORD, "-alias",
                    KEY_NAME, "-keypass", KEY_PASSWORD, "-keyalg", "RSA", "-keysize", "2048", "-validity", "10000",
                    "-dname", "CN=Android Debug,O=Android,C=US"})
            .transform([&file] { return file; });
    }

    std::string android_id(const std::string& id) {
        std::string clean;
        for (const char c : id) {
            const auto byte = static_cast<unsigned char>(c);
            if ((clean.empty() || clean.back() == '.') && !std::isalpha(byte))
                clean += "g";
            clean += c == '.' || std::isalnum(byte) ? c : '_';
        }
        return clean;
    }

    std::vector<std::filesystem::path> android_players(const std::filesystem::path& folder) {
        std::vector<std::filesystem::path> players;
        std::error_code ec;
        for (const auto* processor : {"arm64-v8a", "x86_64"})
            if (std::filesystem::is_regular_file(folder / processor / "player.so", ec))
                players.push_back(folder / processor);
        return players;
    }

    Result<void, ExportError> write_android_package(const AndroidPackage& package) {
        const auto tools = AndroidTools::find();
        if (!tools)
            return fail(ExportError::AndroidToolsMissing);

        const auto manifest = package.parts / "AndroidManifest.xml";
        const auto linked = package.parts / "linked";
        std::error_code ec;
        std::filesystem::remove_all(linked, ec);
        std::filesystem::create_directories(linked, ec);
        if (const auto error =
                write_file(manifest, fmt::format(MANIFEST, escape_xml(package.title), package.id, ANDROID_ACTIVITY)))
            return fail(ExportError::WriteFailed, manifest.string(), error.message());

        auto partial = package.target;
        partial += ".partial";
        return run({tools->program(tools->build_tools, "aapt2"), "link", "--output-to-dir", "-o", linked.string(), "-I",
                    tools->platform.string(), "--manifest", manifest.string(), "--min-sdk-version", OLDEST_ANDROID,
                    "--target-sdk-version", TARGET_ANDROID, "--version-code", "1", "--version-name", "1.0"})
            .and_then([&]() -> Result<void, ExportError> {
                if (!write_parts(package, linked, partial))
                    return fail(ExportError::WriteFailed, partial.string());
                return {};
            })
            .and_then([&] { return debug_key(*tools); })
            .and_then([&](const std::filesystem::path& key) {
                return run({tools->java, "-jar", (tools->build_tools / "lib" / "apksigner.jar").string(), "sign",
                            "--ks", key.string(), "--ks-pass", std::string{"pass:"} + KEY_PASSWORD, "--min-sdk-version",
                            OLDEST_ANDROID, "--v4-signing-enabled", "false", partial.string()});
            })
            .and_then([&]() -> Result<void, ExportError> {
                std::filesystem::rename(partial, package.target, ec);
                if (ec)
                    return fail(ExportError::WriteFailed, package.target.string(), ec.message());
                return {};
            });
    }
} // namespace star::publish
