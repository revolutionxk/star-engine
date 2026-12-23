#pragma once

#include <optional>
#include <span>
#include <vector>

#include <nlohmann/json.hpp>

#include "star/resources/raw_assets.hpp"

namespace star::resources {
    [[nodiscard]] std::vector<u8> encode_mesh(const RawMesh& mesh);
    [[nodiscard]] std::optional<RawMesh> decode_mesh(std::span<const u8> bytes);

    [[nodiscard]] std::vector<u8> encode_rig(const Rig& rig);
    [[nodiscard]] std::optional<Rig> decode_rig(std::span<const u8> bytes);

    [[nodiscard]] std::vector<u8> encode_texture(const RawTexture& texture);
    [[nodiscard]] std::optional<RawTexture> decode_texture(std::span<const u8> bytes);

    [[nodiscard]] std::vector<u8> encode_shader(const RawShader& shader);
    [[nodiscard]] std::optional<RawShader> decode_shader(std::span<const u8> bytes);

    [[nodiscard]] std::vector<u8> encode_document(const nlohmann::json& document);
    [[nodiscard]] std::optional<nlohmann::json> decode_document(std::span<const u8> bytes);
} // namespace star::resources
