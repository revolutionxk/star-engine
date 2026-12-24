#pragma once

#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <vector>

#include "star/core/common.hpp"
#include "star/core/file.hpp"

namespace star::platform {
    class Window;

    enum class Appearance : u8 {
        System,
        Light,
        Dark
    };

    using Main = int(int count, char** arguments);
    [[nodiscard]] int run_app(int count, char** arguments, Main* main);

    [[nodiscard]] std::filesystem::path base_path();

    struct ShippedFile {
        std::string name;
        FilePart content;
    };

    [[nodiscard]] FilePart shipped_file(const std::filesystem::path& path);
    [[nodiscard]] std::vector<ShippedFile> shipped_files(const std::filesystem::path& folder);
    [[nodiscard]] std::filesystem::path executable_path();
    [[nodiscard]] std::filesystem::path user_data_path(const std::string& application);

    void show_file(const std::filesystem::path& file);
    void edit_code(const std::filesystem::path& solution, const std::filesystem::path& file = {});
    void edit_text_file(const std::filesystem::path& file);
    void remember_recent_file(const std::filesystem::path& file);
    [[nodiscard]] bool move_to_trash(const std::filesystem::path& file);

    void show_error(const std::string& title, const std::string& message);
    [[nodiscard]] std::size_t ask(const Window& owner, const std::string& title, const std::string& message,
                                  std::span<const char* const> answers);

    void set_appearance(Appearance appearance);
    [[nodiscard]] bool prefers_light_colors();
    [[nodiscard]] bool prefers_reduced_motion();

    [[nodiscard]] bool can_pick_screen_color();
    void pick_screen_color(std::function<void(const Vector3&)> picked);

    void go_without_display();

    [[nodiscard]] std::string clipboard_text();
    void set_clipboard_text(const std::string& text);

    struct ProcessResult {
        int exit_code{-1};
        std::string output;
    };

    [[nodiscard]] bool start_process(const std::vector<std::string>& arguments);
    [[nodiscard]] bool run_process(const std::vector<std::string>& arguments);
    [[nodiscard]] ProcessResult run_and_read(const std::vector<std::string>& arguments);
} // namespace star::platform
