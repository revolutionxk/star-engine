#pragma once

#include "star/publish/game_exporter.hpp"

namespace star::publish {
    [[nodiscard]] bool is_for_phones(System system);
    [[nodiscard]] bool open_on_phone(System system, const ExportedGame& game);
} // namespace star::publish
