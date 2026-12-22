#include "asset_importer.hpp"

#include <algorithm>

#include "star/core/logger.hpp"
#include "star/utils/file_utils.hpp"

namespace star::editor {
    namespace detail {
        struct FileCopy {
            std::filesystem::path from;
            std::filesystem::path to;
        };

        bool same_content(const std::filesystem::path& a, const std::filesystem::path& b) {
            std::error_code ec;
            return std::filesystem::file_size(a, ec) == std::filesystem::file_size(b, ec) &&
                   utils::read_binary_file(a) == utils::read_binary_file(b);
        }

        bool accepts(const std::filesystem::path& folder, const std::vector<FileCopy>& copies) {
            return std::ranges::all_of(copies, [&folder](const FileCopy& copy) {
                const auto target = folder / copy.to;
                return !std::filesystem::exists(target) || same_content(copy.from, target);
            });
        }

        bool stays_inside(const std::filesystem::path& relative) {
            return !relative.empty() && !relative.has_root_path() && *relative.begin() != "..";
        }

        bool copy_into(const std::filesystem::path& folder, const std::vector<FileCopy>& copies) {
            for (const auto& [from, to] : copies) {
                const auto target = folder / to;
                std::error_code ec;
                std::filesystem::create_directories(target.parent_path(), ec);
                if (!ec)
                    std::filesystem::copy_file(from, target, std::filesystem::copy_options::skip_existing, ec);
                if (ec) {
                    STAR_LOG_ERROR(LogCategory::Editor, "Failed to copy '{}' into the project: {}", from.string(),
                                   ec.message());
                    return false;
                }
            }
            return true;
        }
    } // namespace detail

    std::optional<std::string> import_asset(const project::Project& project, const std::filesystem::path& source,
                                            const std::string_view folder,
                                            const std::vector<std::filesystem::path>& dependencies) {
        std::error_code ec;
        if (!std::filesystem::is_regular_file(source, ec)) {
            STAR_LOG_ERROR(LogCategory::Editor, "Cannot import '{}': file not found", source.string());
            return std::nullopt;
        }

        const auto existing = project.to_relative(source).generic_string();
        if (existing.starts_with(std::string{project::layout::ASSETS} + '/') && !existing.contains('#'))
            return existing;

        std::string name = source.stem().string();
        std::ranges::replace(name, '#', '_');
        const std::string file_name = name + source.extension().string();

        std::vector<detail::FileCopy> copies{{source, file_name}};
        for (const auto& dependency : dependencies) {
            const auto relative = dependency.lexically_normal();
            if (!detail::stays_inside(relative)) {
                STAR_LOG_ERROR(LogCategory::Editor, "Cannot import '{}': it uses '{}', outside its folder",
                               source.string(), dependency.string());
                return std::nullopt;
            }

            const auto from = source.parent_path() / relative;
            if (std::filesystem::is_regular_file(from, ec))
                copies.push_back({from, relative});
            else
                STAR_LOG_WARN(LogCategory::Editor, "'{}' uses '{}', which does not exist", source.string(),
                              from.string());
        }

        std::filesystem::path target = std::filesystem::path{folder} / name;
        for (u32 number = 2; !detail::accepts(project.root() / target, copies); ++number)
            target = std::filesystem::path{folder} / (name + "_" + std::to_string(number));

        if (!detail::copy_into(project.root() / target, copies))
            return std::nullopt;
        return (target / file_name).generic_string();
    }
} // namespace star::editor
