#pragma once

#include <filesystem>
#include <string>

#include "star/application/command_line_args.hpp"
#include "star/application/graphics_settings.hpp"
#include "star/core/types.hpp"
#include "star/platform/window_config.hpp"
#include "star/scripting/script_host.hpp"

namespace star::player {
    struct Guest {
        i32 number{0};
        scripting::NetworkPart part{scripting::NetworkPart::Own};
        bool is_from_editor{false};
        std::filesystem::path folder;

        [[nodiscard]] static Guest from(const application::CommandLineArgs& args) {
            using scripting::NetworkPart;
            const i32 number = args.value("player", 0);
            const auto name = number > 0 ? "Player " + std::to_string(number) : std::string{"Server"};
            return {.number = number,
                    .part = args.has_flag("server")  ? NetworkPart::Server
                            : args.has_flag("joins") ? NetworkPart::Guest
                                                     : NetworkPart::Own,
                    .is_from_editor = !args.value("project", "").empty(),
                    .folder = std::filesystem::path{args.value("changes", "")} / name};
        }

        [[nodiscard]] bool is_server() const noexcept {
            return part == scripting::NetworkPart::Server;
        }

        [[nodiscard]] std::filesystem::path files_of(const std::string& title) const;
        [[nodiscard]] application::GraphicsSettings graphics(const std::filesystem::path& file) const;
        [[nodiscard]] platform::WindowConfiguration window(const std::string& title) const;
    };
} // namespace star::player
