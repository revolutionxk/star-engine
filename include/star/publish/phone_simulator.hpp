#pragma once

#include "star/publish/game_exporter.hpp"

namespace star::publish {
    [[nodiscard]] bool open_in_simulator(const ExportedGame& game);
} // namespace star::publish
