#include "player_app.hpp"
#include "star/platform/system.hpp"

namespace star::player {
    static std::expected<runtime::Game, std::string> open_game(const application::CommandLineArgs& args) {
        if (const std::string project = args.value("project", ""); !project.empty()) {
            auto game = runtime::Game::open_project(project, args.value("changes", ""));
            return game ? std::expected<runtime::Game, std::string>{std::move(*game)}
                        : std::unexpected("The editor did not leave this project ready to play");
        }
        const auto pack_file = platform::shipped_file(platform::base_path() / runtime::PACK_FILE);
        return runtime::Game::open(pack_file).transform_error([](const auto& error) { return describe(error); });
    }

    static i32 play(const application::CommandLineArgs& args) {
        auto game = open_game(args);
        if (!game) {
            platform::show_error("The game cannot start", game.error());
            return EXIT_FAILURE;
        }

        const std::string title = game->title();
        const auto guest = Guest::from(args);
        const auto log_file = (guest.files_of(title) / "player.log").string();
        const application::ApplicationConfig config{
            .log_file = log_file, .log_file_level = LogLevel::Info, .has_no_screen = guest.is_server()};
        if (guest.is_server())
            platform::go_without_display();
        const i32 code = PlayerApp{args, config, std::move(*game), guest}.run();
        if (code != EXIT_SUCCESS)
            platform::show_error(title, fmt::format("The game had to close because of an error.\n{}", log_file));
        return code;
    }
} // namespace star::player

STAR_MAIN(star::player::play)
