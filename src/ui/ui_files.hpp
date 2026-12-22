#pragma once

#include <filesystem>
#include <map>
#include <string>

#include <RmlUi/Core/FileInterface.h>

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::ui {
    class UiFiles final : public Rml::FileInterface {
      public:
        explicit UiFiles(const resources::ResourceManager& resources) : m_resources(resources) {}

        void mount(const std::string& prefix, std::filesystem::path folder) {
            m_mounts[prefix + "/"] = std::move(folder);
        }

        Rml::FileHandle Open(const Rml::String& path) override;
        void Close(Rml::FileHandle file) override;
        size_t Read(void* buffer, size_t size, Rml::FileHandle file) override;
        bool Seek(Rml::FileHandle file, long offset, int origin) override;
        size_t Tell(Rml::FileHandle file) override;
        size_t Length(Rml::FileHandle file) override;
        bool LoadFile(const Rml::String& path, Rml::String& contents) override;

      private:
        struct OpenFile;

        [[nodiscard]] static OpenFile& open_file(Rml::FileHandle handle);

        const resources::ResourceManager& m_resources;
        std::map<std::string, std::filesystem::path> m_mounts;
    };
} // namespace star::ui
