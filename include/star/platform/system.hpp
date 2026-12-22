#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace star::platform {
    [[nodiscard]] std::filesystem::path base_path();
    [[nodiscard]] std::filesystem::path user_data_path(const std::string& application);

    void show_folder(const std::filesystem::path& folder);
    void show_error(const std::string& title, const std::string& message);

    [[nodiscard]] std::string clipboard_text();
    void set_clipboard_text(const std::string& text);

    [[nodiscard]] bool run_process(const std::vector<std::string>& arguments);
} // namespace star::platform
