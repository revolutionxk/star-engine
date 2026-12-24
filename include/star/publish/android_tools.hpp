#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace star::publish {
    inline constexpr std::string_view ANDROID_ACTIVITY = "com.starengine.player.GameActivity";

    struct AndroidTools {
        std::filesystem::path sdk;
        std::filesystem::path build_tools;
        std::filesystem::path platform;
        std::string java;
        std::string keytool;

        [[nodiscard]] static std::optional<AndroidTools> find();

        [[nodiscard]] std::string program(const std::filesystem::path& folder, const std::string& name) const;
    };
} // namespace star::publish
