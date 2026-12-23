#include "star/resources/shader/shader_store.hpp"

#include <spdlog/fmt/fmt.h>

#include "star/core/file.hpp"
#include "star/core/hash.hpp"
#include "star/core/logger.hpp"
#include "star/project/project.hpp"
#include "star/resources/pack/asset_codec.hpp"

namespace star::resources {
    constexpr u32 STORE_VERSION = 1;
    constexpr std::string_view KEPT_EXTENSION = ".shader";

    static void add_text(Hasher& hasher, const std::string_view text) {
        hasher.add(text.size());
        hasher.add(text.data(), text.size());
    }

    ShaderStore::ShaderStore(std::filesystem::path folder, ShaderCompiler compiler)
        : m_folder(std::move(folder)), m_compiler(std::move(compiler)), m_library(m_compiler.fingerprint()) {}

    ShaderStore ShaderStore::of_project(const std::filesystem::path& root) {
        return {root.empty() ? root : root / project::layout::CACHE / "Shaders", ShaderCompiler::beside_the_program()};
    }

    std::filesystem::path ShaderStore::file_for(const std::string& name, const std::string& source,
                                                const std::vector<graphics::ShaderLanguage>& languages) const {
        Hasher owner;
        add_text(owner, name);
        for (const auto language : languages)
            owner.add(language);
        Hasher content;
        content.add(STORE_VERSION);
        content.add(m_library);
        add_text(content, source);
        return m_folder / fmt::format("{:016x}-{:016x}{}", owner.value(), content.value(), KEPT_EXTENSION);
    }

    bool ShaderStore::has(const std::string& name, const std::string& source,
                          const std::vector<graphics::ShaderLanguage>& languages) const {
        std::error_code ec;
        return !m_folder.empty() && std::filesystem::exists(file_for(name, source, languages), ec);
    }

    Result<RawShader, AssetError> ShaderStore::load(const std::string& name, const std::string& source,
                                                    const std::vector<graphics::ShaderLanguage>& languages) const {
        const auto file = file_for(name, source, languages);
        if (!m_folder.empty())
            if (const auto bytes = read_file(file))
                if (auto kept = decode_shader(*bytes)) {
                    kept->name = name;
                    return std::move(*kept);
                }
        auto shader = m_compiler.compile(name, source, languages);
        if (shader && !m_folder.empty())
            keep(file, *shader);
        return shader;
    }

    void ShaderStore::keep(const std::filesystem::path& file, const RawShader& shader) const {
        std::error_code ec;
        const auto owner = file.filename().string().substr(0, 17);
        for (std::filesystem::directory_iterator it{m_folder, ec}, end; !ec && it != end; it.increment(ec))
            if (std::error_code ignored; it->path().filename().string().starts_with(owner))
                std::filesystem::remove(it->path(), ignored);
        std::filesystem::create_directories(m_folder, ec);
        const auto bytes = encode_shader(shader);
        if (const auto error = write_file(file, {reinterpret_cast<const char*>(bytes.data()), bytes.size()}))
            STAR_LOG_WARN(LogCategory::Resources, "A shader was not kept in the cache. {}", error.message());
    }
} // namespace star::resources
