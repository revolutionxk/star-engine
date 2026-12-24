#pragma once

#include <array>
#include <filesystem>
#include <string>
#include <string_view>

#include "star/core/platform.hpp"
#include "star/publish/asset_cooker.hpp"

namespace star::publish {
    enum class System : u8 {
        MacOS,
        Windows,
        Linux,
        Android,
        IPhoneSimulator
    };

#ifdef STAR_PLATFORM_MACOS
    inline constexpr std::array SYSTEMS{System::MacOS, System::Windows, System::Linux, System::Android,
                                        System::IPhoneSimulator};
#else
    inline constexpr std::array SYSTEMS{System::MacOS, System::Windows, System::Linux, System::Android};
#endif

    [[nodiscard]] std::string_view label(System system);
    [[nodiscard]] System host_system();
    [[nodiscard]] std::filesystem::path player_folder(const std::filesystem::path& players, System system);
    [[nodiscard]] std::filesystem::path player_file(const std::filesystem::path& players, System system);
    [[nodiscard]] std::string file_name_for(const std::string& title);

    enum class ExportError : u8 {
        PlayerMissing,
        SceneMissing,
        ScriptsUnsupported,
        CodeRejected,
        WriteFailed,
        AndroidToolsMissing,
        ToolFailed
    };

    [[nodiscard]] std::string_view describe(ExportError error);

    struct ExportedGame {
        std::filesystem::path location;
        std::string id;
        CookReport cook;
        bool is_signed{true};
    };

    [[nodiscard]] Result<ExportedGame, ExportError> export_game(const project::Project& project, System system,
                                                                const std::filesystem::path& players,
                                                                const scripting::CompiledCode& code = {},
                                                                const CookProgress& progress = {});
} // namespace star::publish
