#pragma once

#include <array>
#include <filesystem>
#include <string>
#include <string_view>

#include "star/publish/asset_cooker.hpp"

namespace star::publish {
    enum class System : u8 {
        MacOS,
        Windows,
        Linux
    };

    inline constexpr std::array SYSTEMS{System::MacOS, System::Windows, System::Linux};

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
        WriteFailed
    };

    [[nodiscard]] std::string_view describe(ExportError error);

    struct ExportedGame {
        std::filesystem::path location;
        CookReport cook;
        bool is_signed{true};
    };

    [[nodiscard]] Result<ExportedGame, ExportError> export_game(const project::Project& project, System system,
                                                                const std::filesystem::path& players,
                                                                const scripting::CompiledCode& code = {},
                                                                const CookProgress& progress = {});
} // namespace star::publish
