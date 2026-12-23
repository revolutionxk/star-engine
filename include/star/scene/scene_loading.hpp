#pragma once

#include <chrono>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

#include <nlohmann/json.hpp>

#include "star/core/result.hpp"
#include "star/core/types.hpp"
#include "star/scene/scene_serializer.hpp"

namespace star::scene {
    class SceneLoading {
      public:
        using Document = Result<nlohmann::json, SceneError>;
        using Read = std::function<Document()>;

        struct Progress {
            u32 ready{0};
            u32 total{0};
            std::string name;

            [[nodiscard]] f32 fraction() const noexcept {
                return total > 0 ? static_cast<f32>(ready) / static_cast<f32>(total) : 0.0f;
            }
        };

        SceneLoading(resources::ResourceManager& resources, Read read);
        ~SceneLoading();

        SceneLoading(const SceneLoading&) = delete;
        SceneLoading& operator=(const SceneLoading&) = delete;

        void update(std::chrono::microseconds budget);

        [[nodiscard]] bool is_ready() const;
        [[nodiscard]] Progress progress() const;
        [[nodiscard]] Document take_document();

      private:
        struct Work;

        resources::ResourceManager& m_resources;
        std::shared_ptr<Work> m_work;
    };

    [[nodiscard]] SceneLoading::Read asset_reader(const resources::ResourceManager& resources, std::string name);
} // namespace star::scene
