#pragma once

#include <catch2/catch_test_macros.hpp>

#include "helpers/headless_device.hpp"
#include "star/resources/resource_manager.hpp"

namespace test {
    class ResourcesFixture {
      public:
        ResourcesFixture() {
            REQUIRE(m_ready);
        }

      private:
        bool m_ready{HeadlessBgfx::ready()};

      protected:
        HeadlessDevice device;
        resources::ResourceManager resources{device};
    };
} // namespace test
