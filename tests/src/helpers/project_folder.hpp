#pragma once

#include <filesystem>
#include <fstream>
#include <random>
#include <string>

#include <nlohmann/json.hpp>

namespace test {
    class ProjectFolder {
      public:
        explicit ProjectFolder(const std::string& name)
            : m_home(std::filesystem::temp_directory_path() / "star_projects" / std::to_string(std::random_device{}())),
              m_root(m_home / name) {
            std::filesystem::create_directories(m_root / "Assets");
        }

        ~ProjectFolder() {
            std::error_code ec;
            std::filesystem::remove_all(m_home, ec);
        }

        ProjectFolder(const ProjectFolder&) = delete;
        ProjectFolder& operator=(const ProjectFolder&) = delete;

        [[nodiscard]] const std::filesystem::path& root() const {
            return m_root;
        }

        std::filesystem::path add_model(const std::string& model, const std::string& name) const {
            const auto target = prepare(name);
            std::filesystem::copy_file(std::filesystem::path{STAR_TEST_ASSET_DIR} / "models" / model, target);
            return target;
        }

        std::filesystem::path add_text(const std::string& name, const std::string& text) const {
            const auto target = prepare(name);
            std::ofstream{target, std::ios::binary} << text;
            return target;
        }

        std::filesystem::path add_material(const std::string& name, const nlohmann::json& body) const {
            return add_text(name, nlohmann::json{{"star_material", body}}.dump());
        }

        std::filesystem::path add_image(const std::string& name) const {
            std::string tga{"\0\0\2\0\0\0\0\0\0\0\0\0\4\0\4\0\x20\x8", 18};
            for (int i = 0; i < 16; ++i)
                tga.append(4, (i % 4 + i / 4) % 2 == 0 ? '\0' : '\xff');
            return add_text(name, tga);
        }

        std::filesystem::path add_environment(const std::string& name) const {
            std::string hdr = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 2 +X 4\n";
            for (int i = 0; i < 8; ++i)
                hdr.append({'\x80', '\x40', '\x20', static_cast<char>(0x81)});
            return add_text(name, hdr);
        }

        void move(const std::string& from, const std::string& to) const {
            const auto target = prepare(to);
            std::filesystem::rename(m_root / from, target);
            std::filesystem::rename(m_root / (from + ".meta"), target.string() + ".meta");
        }

      private:
        [[nodiscard]] std::filesystem::path prepare(const std::string& name) const {
            const auto target = m_root / name;
            std::filesystem::create_directories(target.parent_path());
            return target;
        }

        std::filesystem::path m_home;
        std::filesystem::path m_root;
    };
} // namespace test
