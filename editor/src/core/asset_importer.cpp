#include "asset_importer.hpp"

#include <algorithm>

#include "star/core/file.hpp"
#include "star/core/logger.hpp"

namespace star::editor {
    namespace detail {
        struct FileCopy {
            std::filesystem::path from;
            std::filesystem::path to;
        };

        bool same_content(const std::filesystem::path& a, const std::filesystem::path& b) {
            std::error_code ec;
            return std::filesystem::file_size(a, ec) == std::filesystem::file_size(b, ec) &&
                   read_file(a) == read_file(b);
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

        Result<void, ImportError> copy_into(const std::filesystem::path& folder, const std::vector<FileCopy>& copies) {
            for (const auto& [from, to] : copies) {
                const auto target = folder / to;
                std::error_code ec;
                std::filesystem::create_directories(target.parent_path(), ec);
                if (!ec)
                    std::filesystem::copy_file(from, target, std::filesystem::copy_options::skip_existing, ec);
                if (ec)
                    return fail(ImportError::CopyFailed, from.string(), ec.message());
            }
            return {};
        }
    } // namespace detail

    std::string_view describe(const ImportError error) {
        switch (error) {
            case ImportError::SourceMissing:
                return "the file does not exist";
            case ImportError::OutsideItsFolder:
                return "it uses a file outside its own folder";
            case ImportError::CopyFailed:
                return "it could not be copied into the project";
        }
        return "unknown error";
    }

    Result<std::string, ImportError> import_asset(const project::Project& project, const std::filesystem::path& source,
                                                  const std::string_view folder,
                                                  const std::vector<std::filesystem::path>& dependencies) {
        std::error_code ec;
        if (!std::filesystem::is_regular_file(source, ec))
            return fail(ImportError::SourceMissing, source.string());

        const auto existing = project.to_relative(source).generic_string();
        if (existing.starts_with(std::string{project::layout::ASSETS} + '/') && !existing.contains('#'))
            return existing;

        std::string name = source.stem().string();
        std::ranges::replace(name, '#', '_');
        const std::string file_name = name + source.extension().string();

        std::vector<detail::FileCopy> copies{{source, file_name}};
        for (const auto& dependency : dependencies) {
            const auto relative = dependency.lexically_normal();
            if (!detail::stays_inside(relative))
                return fail(ImportError::OutsideItsFolder, source.string(), dependency.string());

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

        return detail::copy_into(project.root() / target, copies).transform([&] {
            return (target / file_name).generic_string();
        });
    }
} // namespace star::editor
