#include <algorithm>
#include <array>
#include <bit>
#include <filesystem>
#include <fstream>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "helpers/headless_device.hpp"
#include "star/resources/import/gltf_importer.hpp"
#include "star/resources/material/material.hpp"
#include "star/resources/material_asset.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/texture/mipmaps.hpp"

using namespace star;
using star::resources::TextureUse;

static std::vector<u8> checkerboard(const u32 width, const u32 height) {
    std::vector<u8> pixels;
    for (u32 i = 0; i < width * height; ++i) {
        const u8 value = (i % width + i / width) % 2 == 0 ? 0 : 255;
        pixels.insert(pixels.end(), {value, value, value, value});
    }
    return pixels;
}

static std::filesystem::path write_checker_tga(const std::filesystem::path& file) {
    const auto pixels = checkerboard(4, 4);
    const std::array<u8, 18> header{0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 4, 0, 32, 8};
    std::filesystem::create_directories(file.parent_path());
    std::ofstream out{file, std::ios::binary};
    out.write(reinterpret_cast<const char*>(header.data()), header.size());
    out.write(reinterpret_cast<const char*>(pixels.data()), static_cast<std::streamsize>(pixels.size()));
    return file;
}

static const auto HALF_LIT = Catch::Approx(0.5).margin(0.005);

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

TEST_CASE("Odd-sized levels weigh every source texel", "[resources][mipmaps]") {
    const std::vector<u8> last_is_white{0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 255, 255};
    CHECK(last_level_red(resources::build_mip_chain(last_is_white, 3, 1, false)) == 85);
    CHECK(last_level_red(resources::build_mip_chain(last_is_white, 1, 3, false)) == 85);
    CHECK(last_level_red(resources::build_mip_chain(last_is_white, 3, 1, true)) == 156);

    std::vector<u8> corner(5 * 3 * 4, 0);
    std::fill(corner.end() - 4, corner.end(), u8{255});
    const auto chain = resources::build_mip_chain(corner, 5, 3, false);
    CHECK(chain[corner.size()] == 0);
    CHECK(chain[corner.size() + 4] == 34);
}

TEST_CASE("Imported models upload every mip level of their textures", "[resources][mipmaps]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    resources::ResourceManager resources{device};

    auto model = resources::parse_gltf(std::filesystem::path{STAR_TEST_ASSET_DIR} / "models/test_textured.glb").value();
    model.source_path.clear();
    REQUIRE(model.textures.size() == 1);
    const auto& checker = model.textures.front();
    const std::size_t base_size = static_cast<std::size_t>(checker.width) * checker.height * 4;
    REQUIRE(checker.pixels.size() > base_size);

    (void)resources::upload_gltf(resources, model);

    CHECK(device.last_texture().mip_levels == std::bit_width(checker.width));
    const auto expected =
        resources::build_mip_chain(std::span{checker.pixels}.first(base_size), checker.width, checker.height, true);
    CHECK(std::ranges::equal(device.last_texture().bytes, expected));
}

TEST_CASE("Material textures loaded from disk get mipmaps", "[resources][mipmaps]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    resources::ResourceManager resources{device};

    const auto file = write_checker_tga(std::filesystem::temp_directory_path() / "star_mipmap_checker.tga");

    const auto [slot, use] = GENERATE(
        std::pair{"albedo_texture", TextureUse::Color}, std::pair{"emissive_texture", TextureUse::Color},
        std::pair{"normal_texture", TextureUse::Normal}, std::pair{"metallic_roughness_texture", TextureUse::Data});
    const auto material = resources::material_from_json({{slot, file.string()}}, resources);

    CHECK(device.last_texture().mip_levels == 3);
    const auto* texture = resources.get(resources.find_texture(file.string(), use));
    REQUIRE(texture);
    CHECK(texture->average.x == HALF_LIT);

    std::filesystem::remove(file);
}

TEST_CASE("One image used as colour and as data gets a mip chain for each", "[resources][mipmaps]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    resources::ResourceManager resources{device};

    const auto dir = std::filesystem::temp_directory_path() / "star_shared_image";
    const auto file = write_checker_tga(dir / "shared.tga");

    SECTION("in a material asset") {
        const auto material = resources::material_from_json(
            {{"albedo_texture", file.string()}, {"normal_texture", file.string()}}, resources);

        REQUIRE(material.albedo_texture.is_valid());
        REQUIRE(material.normal_texture.is_valid());
        CHECK(material.albedo_texture != material.normal_texture);
        const auto& uploads = device.uploaded_textures();
        REQUIRE(uploads.size() >= 2);
        CHECK(resources.get(material.albedo_texture)->average.x == HALF_LIT);
        CHECK(resources.get(material.normal_texture)->average.x == HALF_LIT);
        CHECK(resources.id_of(material.albedo_texture).name == file.string());
        CHECK(resources.id_of(material.normal_texture).name == file.string());
    }

    SECTION("in a glTF material") {
        const auto model_file = dir / "shared.gltf";
        std::ofstream{model_file} << R"({
            "asset": {"version": "2.0"},
            "images": [{"uri": "shared.tga"}],
            "textures": [{"source": 0}],
            "materials": [{"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}},
                           "normalTexture": {"index": 0}}]
        })";

        const auto model = resources::parse_gltf(model_file).value();
        const auto& material = model.materials.front();
        REQUIRE(material.albedo_texture >= 0);
        REQUIRE(material.normal_texture >= 0);
        CHECK(last_level_red(model.textures[material.albedo_texture].pixels) == 188);
        CHECK(last_level_red(model.textures[material.normal_texture].pixels) == 128);
    }

    std::filesystem::remove_all(dir);
}

TEST_CASE("Built-in textures are found for any use", "[resources][mipmaps]") {
    REQUIRE(test::HeadlessBgfx::ready());
    test::HeadlessDevice device;
    resources::ResourceManager resources{device};
    const auto white = resources.white_texture();

    const auto material = resources::material_from_json({{"normal_texture", resources.id_of(white).name}}, resources);
    CHECK(material.normal_texture == white);
}
