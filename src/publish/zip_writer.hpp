#pragma once

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "star/core/types.hpp"

namespace star::publish {
    class ZipWriter {
      public:
        explicit ZipWriter(const std::filesystem::path& file);

        [[nodiscard]] bool add(const std::string& name, const std::filesystem::path& file, u32 alignment = 4);
        [[nodiscard]] bool finish();

      private:
        struct Entry {
            std::string name;
            u32 checksum{0};
            u32 size{0};
            u32 place{0};
        };

        void write_header(const Entry& entry, u16 padding);

        std::ofstream m_stream;
        std::vector<Entry> m_entries;
    };
} // namespace star::publish
