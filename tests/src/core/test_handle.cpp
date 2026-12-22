#include <unordered_set>

#include <catch2/catch_test_macros.hpp>

#include "star/core/handle.hpp"

using namespace star;

struct MockBuffer {};

struct MockTexture {};

struct MockShader {};

TEST_CASE("Handle - default constructed handle is invalid", "[core][handle]") {
    constexpr Handle<MockBuffer> h;
    REQUIRE_FALSE(h.is_valid());
    REQUIRE(h.id == Handle<MockBuffer>::INVALID_ID);
    REQUIRE(h.generation == 0u);
}

TEST_CASE("Handle - handle with valid id is valid", "[core][handle]") {
    Handle<MockBuffer> h{42u, 1u};
    REQUIRE(h.is_valid());
    REQUIRE(h.id == 42u);
    REQUIRE(h.generation == 1u);
}

TEST_CASE("Handle - INVALID_ID equals u32 max", "[core][handle]") {
    REQUIRE(Handle<MockBuffer>::INVALID_ID == std::numeric_limits<u32>::max());
}

TEST_CASE("Handle - reset makes handle invalid", "[core][handle]") {
    Handle<MockBuffer> h{1u, 3u};
    h.reset();
    REQUIRE_FALSE(h.is_valid());
    REQUIRE(h.id == Handle<MockBuffer>::INVALID_ID);
    REQUIRE(h.generation == 0u);
}

TEST_CASE("Handle - same id and generation are equal", "[core][handle]") {
    Handle<MockBuffer> a{10u, 1u};
    Handle<MockBuffer> b{10u, 1u};
    REQUIRE(a == b);
    REQUIRE_FALSE(a != b);
}

TEST_CASE("Handle - different generation means not equal", "[core][handle]") {
    Handle<MockBuffer> a{10u, 1u};
    Handle<MockBuffer> b{10u, 2u};
    REQUIRE(a != b);
}

TEST_CASE("Handle - different id means not equal", "[core][handle]") {
    Handle<MockBuffer> a{1u, 0u};
    Handle<MockBuffer> b{2u, 0u};
    REQUIRE(a != b);
}

TEST_CASE("Handle - two default handles are equal", "[core][handle]") {
    Handle<MockBuffer> a;
    Handle<MockBuffer> b;
    REQUIRE(a == b);
}

TEST_CASE("Handle - same id in different types does not compare", "[core][handle]") {
    constexpr Handle<MockBuffer> buf{5u, 0u};
    constexpr Handle<MockTexture> tex{5u, 0u};
    REQUIRE(buf.id == tex.id);
    REQUIRE(buf.is_valid());
    REQUIRE(tex.is_valid());
}

TEST_CASE("Handle - can be stored in unordered_set", "[core][handle]") {
    std::unordered_set<Handle<MockBuffer>> set;
    Handle<MockBuffer> a{1u, 0u};
    Handle<MockBuffer> b{2u, 0u};
    set.insert(a);
    set.insert(b);
    REQUIRE(set.size() == 2u);
    REQUIRE(set.contains(a));
    REQUIRE(set.contains(b));
}

TEST_CASE("Handle - distinct handles produce distinct hashes", "[core][handle]") {
    constexpr std::hash<Handle<MockBuffer>> hasher;
    constexpr Handle<MockBuffer> a{1u, 0u};
    constexpr Handle<MockBuffer> b{2u, 0u};
    REQUIRE(hasher(a) != hasher(b));
}

TEST_CASE("Handle - same handle always produces same hash", "[core][handle]") {
    constexpr std::hash<Handle<MockBuffer>> hasher;
    constexpr Handle<MockBuffer> h{7u, 3u};
    REQUIRE(hasher(h) == hasher(h));
}
