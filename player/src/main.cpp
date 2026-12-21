#include "player_app.hpp"
#include "star/platform/system.hpp"

namespace star::player {
    i32 play(const application::CommandLineArgs& args) {
        const auto pack_file = platform::base_path() / runtime::PACK_FILE;
        auto game = runtime::Game::open(pack_file);
        if (!game) {
            platform::show_error("The game cannot start",
                                 fmt::format("{}\n{}", pack_file.string(), resources::describe(game.error())));
            return EXIT_FAILURE;
        }

        const std::string title = game->title();
        const auto log_file = (platform::user_data_path(title) / "player.log").string();
        const application::ApplicationConfig config{.log_file = log_file, .log_file_level = LogLevel::Info};
        const i32 code = PlayerApp{args, config, std::move(*game)}.run();
        if (code != EXIT_SUCCESS)
            platform::show_error(title, fmt::format("The game had to close because of an error.\n{}", log_file));
        return code;
    }
} // namespace star::player

STAR_MAIN(star::player::play)
