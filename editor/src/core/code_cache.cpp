#include "code_cache.hpp"

#include <algorithm>
#include <span>
#include <system_error>

#include "star/core/file.hpp"
#include "star/core/logger.hpp"

namespace star::editor {
    constexpr const char* KEY = "Last.key";
    constexpr const char* CODE = "Last.dll";
    constexpr const char* SYMBOLS = "Last.pdb";

    static std::string_view text_of(const std::span<const u8> bytes) {
        return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
    }

    std::optional<scripting::CompiledCode> read_kept_code(const std::filesystem::path& folder,
                                                          const std::string_view key) {
        const auto known = read_file(folder / KEY);
        if (!known || text_of(*known) != key)
            return std::nullopt;
        auto code = read_file(folder / CODE);
        auto symbols = read_file(folder / SYMBOLS);
        if (!code || !symbols)
            return std::nullopt;
        return scripting::CompiledCode{.code = std::move(*code), .symbols = std::move(*symbols)};
    }

    void keep_code(const std::filesystem::path& folder, const std::string_view key,
                   const scripting::CompiledCode& game) {
        std::error_code ec;
        std::filesystem::create_directories(folder, ec);
        std::filesystem::remove(folder / KEY, ec);
        for (const auto& [name, contents] :
             {std::pair{CODE, text_of(game.code)}, std::pair{SYMBOLS, text_of(game.symbols)}, std::pair{KEY, key}})
            if (const auto error = write_file(folder / name, contents)) {
                STAR_LOG_WARN(LogCategory::Scripting, "The compiled code was not kept. {}", error.message());
                return;
            }
    }
} // namespace star::editor
