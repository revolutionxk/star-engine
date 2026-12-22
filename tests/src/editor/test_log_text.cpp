#include <catch2/catch_test_macros.hpp>

#include "core/log_text.hpp"

using star::editor::colored;

TEST_CASE("A log message marks its names and numbers", "[editor][log]") {
    CHECK(colored("Loaded 'B612' in 16.7ms, twice") ==
          R"(Loaded<span class="name"> 'B612'</span> in<span class="number"> 16.7ms</span>, twice)");
    CHECK(colored("Viewport resized to 1764x1160") == R"(Viewport resized to<span class="number"> 1764x1160</span>)");
    CHECK(colored("'a' 'b'") == R"(<span class="name">'a'</span><span class="name"> 'b'</span>)");
}

TEST_CASE("A log message leaves words that only look like names or numbers", "[editor][log]") {
    CHECK(colored("Can't open B612 or Mesh_2") == "Can't open B612 or Mesh_2");
    CHECK(colored("It's the player's turn") == "It's the player's turn");
    CHECK(colored("") == "");
}

TEST_CASE("A log message can hold markup without becoming markup", "[editor][log]") {
    CHECK(colored("<b>&{{x}}") == "&lt;b&gt;&amp;&#123;&#123;x&#125;&#125;");
}
