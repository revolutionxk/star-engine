#include "star/resources/import/async_model_loader.hpp"

#include "star/core/job_system.hpp"
#include "star/core/logger.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/texture/texture_store.hpp"

namespace star::resources {
    AsyncModelLoader::AsyncModelLoader(JobSystem& jobs, ResourceManager& resources)
        : m_jobs(jobs), m_resources(resources) {}

    AsyncModelLoader::~AsyncModelLoader() {
        m_jobs.wait_idle();
    }

    u64 AsyncModelLoader::enqueue(std::filesystem::path path, std::string asset_name) {
        auto request = std::make_shared<Request>();
        request->path = std::move(path);
        request->asset_name = std::move(asset_name);
        request->display_name = request->path.filename().string();

        {
            std::lock_guard lock(m_mutex);
            request->id = m_next_id++;
            m_requests.push_back(request);
        }

        STAR_LOG_INFO(LogCategory::Resources, "Queued model import: {}", request->display_name);

        m_jobs.dispatch_aside([request, textures = m_resources.texture_store()] {
            request->raw = parse_gltf(request->path, request->asset_name, &textures);
            request->parsed.store(true, std::memory_order_release);
        });

        return request->id;
    }

    void AsyncModelLoader::discard() {
        std::lock_guard lock(m_mutex);
        m_requests.clear();
    }

    std::vector<AsyncModelLoader::Completed> AsyncModelLoader::poll() {
        std::vector<std::shared_ptr<Request>> ready;

        {
            std::lock_guard lock(m_mutex);
            std::erase_if(m_requests, [&ready](const std::shared_ptr<Request>& request) {
                if (!request->parsed.load(std::memory_order_acquire)) {
                    return false;
                }
                ready.push_back(request);
                return true;
            });
        }

        std::vector<Completed> completed;
        completed.reserve(ready.size());

        for (const auto& request : ready) {
            auto model = request->raw.transform([this](const RawModel& raw) { return upload_gltf(m_resources, raw); });
            completed.push_back({request->id, request->path, std::move(model)});
        }

        return completed;
    }

    u32 AsyncModelLoader::in_flight() const {
        std::lock_guard lock(m_mutex);
        return static_cast<u32>(m_requests.size());
    }

    std::vector<std::string> AsyncModelLoader::in_flight_names() const {
        std::lock_guard lock(m_mutex);

        std::vector<std::string> names;
        names.reserve(m_requests.size());
        for (const auto& request : m_requests) {
            names.push_back(request->display_name);
        }
        return names;
    }
} // namespace star::resources
