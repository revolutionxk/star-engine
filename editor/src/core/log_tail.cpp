#include "log_tail.hpp"

#include <fstream>
#include <string_view>

#include "star/core/logger.hpp"

namespace star::editor {
    static std::string_view take_field(std::string_view& line) {
        const auto start = line.find('[');
        const auto end = line.find(']', start);
        if (start != 0 || end == std::string_view::npos)
            return {};
        const auto field = line.substr(1, end - 1);
        line.remove_prefix(std::min(end + 2, line.size()));
        return field;
    }

    void LogTail::read() {
        std::ifstream file{m_file, std::ios::binary};
        file.seekg(0, std::ios::end);
        if (!file || file.tellg() <= m_position)
            return;
        std::string news(static_cast<std::size_t>(file.tellg() - m_position), '\0');
        file.seekg(m_position);
        file.read(news.data(), static_cast<std::streamsize>(news.size()));

        std::size_t start = 0;
        for (auto end = news.find('\n'); end != std::string::npos; end = news.find('\n', start)) {
            tell(news.substr(start, end - start));
            start = end + 1;
        }
        m_position += static_cast<std::streamoff>(start);
    }

    void LogTail::tell(const std::string& line) const {
        std::string_view text = line;
        take_field(text);
        const auto category = take_field(text);
        const auto level = spdlog::level::from_str(std::string{take_field(text)});
        take_field(text);
        const bool is_from_game = category == to_string(LogCategory::Game);
        if (!text.empty() && (is_from_game || (level >= spdlog::level::warn && level < spdlog::level::off)))
            STAR_LOG(LogCategory::Game, level, "{}: {}", m_name, text);
    }
} // namespace star::editor
