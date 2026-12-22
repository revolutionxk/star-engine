#include <cstring>
#include <filesystem>
#include <fstream>
#include <numeric>
#include <thread>

#include <catch2/catch_test_macros.hpp>

#include "star/core/file.hpp"
#include "star/resources/pack/asset_codec.hpp"
#include "star/resources/pack/asset_pack.hpp"
#include "star/resources/pack/asset_pack_writer.hpp"

using namespace star;
using namespace star::resources;

static std::filesystem::path pack_file(const std::string& name) {
    const auto dir = std::filesystem::temp_directory_path() / "star_asset_pack_tests";
    std::filesystem::create_directories(dir);
    std::filesystem::remove(dir / name);
    return dir / name;
}

static std::vector<u8> bytes_of(const std::size_t count, const u8 first) {
    std::vector<u8> bytes(count);
    std::iota(bytes.begin(), bytes.end(), first);
    return bytes;
}

static void write_bytes(const std::filesystem::path& file, const std::vector<u8>& bytes) {
    std::ofstream out{file, std::ios::binary};
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

static std::filesystem::path sample_pack(const std::string& name) {
    const auto file = pack_file(name);
    AssetPackWriter writer{file};
    writer.add(AssetKind::Mesh, {1, 2}, "Assets/a.glb#m0", bytes_of(5000, 3));
    writer.add(AssetKind::Scene, {}, "Assets/Main.starscene", bytes_of(100, 9));
    REQUIRE(writer.finish());
    return file;
}

TEST_CASE("A pack returns every asset that was written", "[resources][pack]") {
    const auto pack = AssetPack::open(sample_pack("round_trip.starpak"));
    REQUIRE(pack.has_value());
    REQUIRE(pack->entries().size() == 2);

    const auto* mesh = pack->find(AssetKind::Mesh, "Assets/a.glb#m0");
    REQUIRE(mesh);
    CHECK(mesh->uuid == UUID{1, 2});
    CHECK(pack->read(*mesh) == bytes_of(5000, 3));
    CHECK(pack->name_of({1, 2}) == "Assets/a.glb#m0");

    const auto* scene = pack->find(AssetKind::Scene, "Assets/Main.starscene");
    REQUIRE(scene);
    CHECK(pack->read(*scene) == bytes_of(100, 9));

    CHECK_FALSE(pack->find(AssetKind::Scene, "Assets/a.glb#m0"));
    CHECK_FALSE(pack->name_of({}).has_value());
    CHECK_FALSE(pack->name_of({7, 7}).has_value());
}

TEST_CASE("One name can hold one asset of each kind", "[resources][pack]") {
    const auto file = pack_file("kinds.starpak");
    AssetPackWriter writer{file};
    writer.add(AssetKind::ColorTexture, {1, 1}, "Assets/t.png", bytes_of(10, 0));
    writer.add(AssetKind::DataTexture, {1, 1}, "Assets/t.png", bytes_of(10, 50));
    CHECK(writer.contains(AssetKind::DataTexture, "Assets/t.png"));
    CHECK_FALSE(writer.contains(AssetKind::Mesh, "Assets/t.png"));
    REQUIRE(writer.finish());

    const auto pack = AssetPack::open(file);
    REQUIRE(pack.has_value());
    CHECK(pack->read(*pack->find(AssetKind::ColorTexture, "Assets/t.png")) == bytes_of(10, 0));
    CHECK(pack->read(*pack->find(AssetKind::DataTexture, "Assets/t.png")) == bytes_of(10, 50));
}

TEST_CASE("Empty assets and empty packs are valid", "[resources][pack]") {
    const auto file = pack_file("empty.starpak");
    REQUIRE(AssetPackWriter{file}.finish());
    REQUIRE(AssetPack::open(file).has_value());
    CHECK(AssetPack::open(file)->entries().empty());

    AssetPackWriter writer{file};
    writer.add(AssetKind::Material, {}, "nothing", {});
    REQUIRE(writer.finish());
    const auto pack = AssetPack::open(file);
    REQUIRE(pack.has_value());
    CHECK(pack->read(pack->entries().front()) == std::vector<u8>{});
}

static std::size_t table_offset(const std::vector<u8>& pack) {
    u64 offset = 0;
    std::memcpy(&offset, pack.data() + 16, sizeof(offset));
    return offset;
}

TEST_CASE("Opening something that is not a usable pack says why", "[resources][pack]") {
    const auto good = read_file(sample_pack("good.starpak")).value();
    const auto file = pack_file("bad.starpak");
    const auto error_for = [&](const std::vector<u8>& bytes) {
        write_bytes(file, bytes);
        const auto pack = AssetPack::open(file);
        REQUIRE_FALSE(pack.has_value());
        return pack.error().code;
    };

    const auto missing = AssetPack::open(pack_file("missing.starpak"));
    REQUIRE_FALSE(missing.has_value());
    CHECK(missing.error() == PackError::NotFound);

    CHECK(error_for({}) == PackError::NotAPack);
    CHECK(error_for(bytes_of(200, 1)) == PackError::NotAPack);

    auto newer = good;
    newer[8] = 200;
    CHECK(error_for(newer) == PackError::UnsupportedVersion);

    CHECK(error_for({good.begin(), good.end() - 1}) == PackError::Corrupt);
    CHECK(error_for({good.begin(), good.begin() + 40}) == PackError::Corrupt);

    auto wild_table = good;
    std::fill_n(wild_table.begin() + 16, 24, u8{0xff});
    CHECK(error_for(wild_table) == PackError::Corrupt);

    auto endless_table = good;
    std::fill_n(endless_table.begin() + 32, 8, u8{0xff});
    endless_table[32] = 0xfe;
    endless_table[table_offset(good)] ^= 0xff;
    CHECK(error_for(endless_table) == PackError::Corrupt);

    auto damaged_table = good;
    damaged_table[good.size() - 12] ^= 0x10;
    CHECK(error_for(damaged_table) == PackError::Corrupt);
}

TEST_CASE("A damaged asset is reported and does not spoil the others", "[resources][pack]") {
    const auto file = sample_pack("damaged.starpak");
    auto bytes = read_file(file).value();
    const auto offset = AssetPack::open(file)->find(AssetKind::Mesh, "Assets/a.glb#m0")->offset;
    bytes[offset + 60] ^= 0x01;
    write_bytes(file, bytes);

    const auto pack = AssetPack::open(file);
    REQUIRE(pack.has_value());
    const auto mesh = pack->read(*pack->find(AssetKind::Mesh, "Assets/a.glb#m0"));
    REQUIRE_FALSE(mesh.has_value());
    CHECK(mesh.error() == PackError::Corrupt);
    CHECK(pack->read(*pack->find(AssetKind::Scene, "Assets/Main.starscene")).has_value());
}

TEST_CASE("An abandoned write keeps the previous pack", "[resources][pack]") {
    const auto file = sample_pack("kept.starpak");
    {
        AssetPackWriter writer{file};
        writer.add(AssetKind::Mesh, {}, "half", bytes_of(9000, 0));
    }
    const auto pack = AssetPack::open(file);
    REQUIRE(pack.has_value());
    CHECK(pack->entries().size() == 2);

    std::size_t files = 0;
    for (const auto& entry : std::filesystem::directory_iterator(file.parent_path()))
        files += entry.path().filename().string().starts_with("kept");
    CHECK(files == 1);
}

TEST_CASE("A pack that cannot be written fails instead of pretending", "[resources][pack]") {
    AssetPackWriter writer{std::filesystem::temp_directory_path() / "star_no_such_dir" / "x.starpak"};
    writer.add(AssetKind::Mesh, {}, "m", bytes_of(10, 0));
    CHECK(writer.finish().error() == PackError::WriteFailed);
}

TEST_CASE("Several threads can read one pack", "[resources][pack]") {
    const auto file = pack_file("threads.starpak");
    AssetPackWriter writer{file};
    for (u8 i = 0; i < 32; ++i)
        writer.add(AssetKind::Mesh, {}, std::to_string(i), bytes_of(20000, i));
    REQUIRE(writer.finish());

    const auto pack = AssetPack::open(file);
    REQUIRE(pack.has_value());
    std::atomic<u32> matches{0};
    {
        std::vector<std::jthread> threads;
        for (u32 t = 0; t < 8; ++t)
            threads.emplace_back([&] {
                for (u8 i = 0; i < 32; ++i)
                    matches += pack->read(*pack->find(AssetKind::Mesh, std::to_string(i))) == bytes_of(20000, i);
            });
    }
    CHECK(matches == 8 * 32);
}

TEST_CASE("Meshes, textures and documents survive the pack encoding", "[resources][pack]") {
    RawMesh mesh;
    mesh.name = "ignored";
    mesh.vertices = {{.position = {1, 2, 3}, .normal = {0, 1, 0}, .tex_coords = {0.5f, 0.25f}, .tangent = {1, 0, 0, 1}},
                     {.position = {4, 5, 6}, .tangent = {0, 0, 1, -1}}};
    mesh.indices = {0, 1, 0};
    const auto decoded_mesh = decode_mesh(encode_mesh(mesh));
    REQUIRE(decoded_mesh.has_value());
    CHECK(decoded_mesh->indices == mesh.indices);
    REQUIRE(decoded_mesh->vertices.size() == 2);
    CHECK(decoded_mesh->vertices[0].tex_coords == mesh.vertices[0].tex_coords);
    CHECK(decoded_mesh->vertices[1].position == mesh.vertices[1].position);
    CHECK(decoded_mesh->vertices[1].tangent == mesh.vertices[1].tangent);

    const RawTexture texture{
        .width = 2, .height = 1, .format = graphics::TextureFormat::RGBA32F, .pixels = bytes_of(48, 0)};
    const auto decoded_texture = decode_texture(encode_texture(texture));
    REQUIRE(decoded_texture.has_value());
    CHECK(decoded_texture->width == 2);
    CHECK(decoded_texture->height == 1);
    CHECK(decoded_texture->format == graphics::TextureFormat::RGBA32F);
    CHECK(decoded_texture->pixels == texture.pixels);

    const nlohmann::json document{{"name", "Cenário"}, {"value", 0.1f}, {"list", {1, 2, 3}}};
    CHECK(decode_document(encode_document(document)) == document);
}

TEST_CASE("Decoding rejects bytes that do not fit the asset", "[resources][pack]") {
    RawMesh mesh;
    mesh.vertices.resize(3);
    mesh.indices = {0, 1, 2};
    auto bytes = encode_mesh(mesh);
    bytes.pop_back();
    CHECK_FALSE(decode_mesh(bytes).has_value());
    CHECK_FALSE(decode_mesh({}).has_value());

    mesh.indices = {0, 1, 3};
    CHECK_FALSE(decode_mesh(encode_mesh(mesh)).has_value());

    auto texture = encode_texture({.width = 2, .height = 2, .pixels = bytes_of(20, 0)});
    texture.pop_back();
    CHECK_FALSE(decode_texture(texture).has_value());
    CHECK_FALSE(decode_texture({}).has_value());
    CHECK_FALSE(decode_document(bytes_of(20, 200)).has_value());
}
