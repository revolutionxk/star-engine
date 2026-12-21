#include <algorithm>
#include <array>
#include <bit>
#include <filesystem>
#include <fstream>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "helpers/headless_device.hpp"
#include "star/resources/import/gltf_importer.hpp"
#include "star/resources/material/material.hpp"
#include "star/resources/material_asset.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/texture/mipmaps.hpp"

using namespace star;

static std::vector<u8> checkerboard(const u32 width, const u32 height) {
    std::vector<u8> pixels;
    for (u32 i = 0; i < width * height; ++i) {
        const u8 value = (i % width + i / width) % 2 == 0 ? 0 : 255;
        pixels.insert(pixels.end(), {value, value, value, value});
    }
    return pixels;
}

static u8 last_level_red(const std::vector<u8>& chain) {
    return chain[chain.size() - 4];
}

TEST_CASE("A mip chain halves the image down to a single texel", "[resources][mipmaps]") {
    const auto chain = resources::build_mip_chain(checkerboard(8, 2), 8, 2, false);
    CHECK(chain.size() == (8 * 2 + 4 * 1 + 2 * 1 + 1 * 1) * 4);
}

TEST_CASE("Mip levels average data directly and colour in linear light", "[resources][mipmaps]") {
    const auto data = resources::build_mip_chain(checkerboard(2, 2), 2, 2, false);
    const auto colour = resources::build_mip_chain(checkerboard(2, 2), 2, 2, true);

    CHECK(last_level_red(data) == 128);
    CHECK(last_level_red(colour) == 188);
    CHECK(colour.back() == 128);
}

TEST_CASE("Flat colours survive every mip level", "[resources][mipmaps]") {
    for (const u8 value : {u8{0}, u8{1}, u8{37}, u8{128}, u8{254}, u8{255}}) {
        const std::vector<u8> flat(4 * 4 * 4, value);
        CHECK(last_level_red(resources::build_mip_chain(flat, 4, 4, true)) == value);
        CHECK(last_level_red(resources::build_mip_chain(flat, 4, 4, false)) == value);
    }
}

TEST_CASE("Imported models upload every mip level of their textures", "[resources][mipmaps]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    resources::ResourceManager resources{device};

    auto model = resources::parse_gltf(std::filesystem::path{STAR_TEST_ASSET_DIR} / "models/test_textured.glb");
    model.source_path.clear();
    REQUIRE(model.ok);
    REQUIRE(model.textures.size() == 1);
    const auto& checker = model.textures.front();
    const std::size_t base_size = static_cast<std::size_t>(checker.width) * checker.height * 4;
    REQUIRE(checker.pixels.size() > base_size);

    resources::upload_gltf(resources, model);

    CHECK(device.last_texture().mip_levels == std::bit_width(checker.width));
    const auto expected =
        resources::build_mip_chain(std::span{checker.pixels}.first(base_size), checker.width, checker.height, true);
    CHECK(std::ranges::equal(device.last_texture().bytes, expected));
}

TEST_CASE("Material textures loaded from disk get mipmaps", "[resources][mipmaps]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    resources::ResourceManager resources{device};

    const auto file = std::filesystem::temp_directory_path() / "star_mipmap_checker.tga";
    {
        const auto pixels = checkerboard(4, 4);
        const std::array<u8, 18> header{0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 4, 0, 32, 8};
        std::ofstream out{file, std::ios::binary};
        out.write(reinterpret_cast<const char*>(header.data()), header.size());
        out.write(reinterpret_cast<const char*>(pixels.data()), static_cast<std::streamsize>(pixels.size()));
    }

    const auto [slot, expected] =
        GENERATE(std::pair{"albedo_texture", 188}, std::pair{"emissive_texture", 188}, std::pair{"normal_texture", 128},
                 std::pair{"metallic_roughness_texture", 128});
    resources::Material material;
    resources::material_from_json({{slot, file.string()}}, material, resources);

    CHECK(device.last_texture().mip_levels == 3);
    CHECK(last_level_red(device.last_texture().bytes) == expected);

    std::filesystem::remove(file);
}
