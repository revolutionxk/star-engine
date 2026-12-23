#include "star/scene/scene_loading.hpp"

#include <atomic>
#include <deque>
#include <map>
#include <mutex>
#include <set>

#include "star/core/job_system.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/source/asset_references.hpp"

namespace star::scene {
    using resources::AssetKind;
    using resources::AssetReference;

    struct SceneLoading::Work : std::enable_shared_from_this<Work> {
        struct Ready {
            AssetReference reference;
            resources::RawAsset asset;
        };

        std::shared_ptr<resources::AssetSource> source;
        const graphics::Device* device{nullptr};
        JobSystem* jobs{nullptr};
        std::set<std::pair<AssetKind, std::string>> loaded;
        std::atomic<bool> is_cancelled{false};

        mutable std::mutex mutex;
        std::map<std::string, std::deque<AssetReference>> files;
        std::deque<Ready> ready;
        Document document{fail(SceneError::NotFound)};
        std::string name;
        u32 total{0};
        u32 given{0};
        bool is_followed{false};

        void follow(const Read& read) {
            Document scene;
            resources::AssetReferences references{*source, [this](const AssetReference& reference) { want(reference); },
                                                  [](const std::string&) {}};
            try {
                scene = read();
                if (scene)
                    references.follow(*scene);
            } catch (const nlohmann::json::exception& error) {
                scene = fail(SceneError::Malformed, {}, error.what());
            }
            const std::lock_guard lock{mutex};
            document = std::move(scene);
            is_followed = true;
        }

        void want(const AssetReference& reference) {
            if (is_cancelled || !resources::is_raw(reference.kind) || loaded.contains(reference.key()))
                return;
            const auto file = reference.asset.name.substr(0, reference.asset.name.find('#'));
            {
                const std::lock_guard lock{mutex};
                ++total;
                auto& waiting = files[file];
                waiting.push_back(reference);
                if (waiting.size() > 1)
                    return;
            }
            run([work = shared_from_this(), file] { work->read_file(file); });
        }

        void run(JobSystem::Job job) const {
            if (jobs)
                jobs->dispatch_aside(std::move(job));
            else
                job();
        }

        void read_file(const std::string& file) {
            while (!is_cancelled) {
                AssetReference reference;
                {
                    const std::lock_guard lock{mutex};
                    reference = files[file].front();
                    name = file;
                }
                auto asset = resources::read_raw(*source, *device, reference);
                const std::lock_guard lock{mutex};
                if (asset)
                    ready.push_back({reference, std::move(*asset)});
                else
                    ++given;
                files[file].pop_front();
                if (files[file].empty())
                    return;
            }
        }

        [[nodiscard]] bool is_all_given() const {
            return is_followed && given == total;
        }
    };

    SceneLoading::SceneLoading(resources::ResourceManager& resources, Read read)
        : m_resources(resources), m_work(std::make_shared<Work>()) {
        m_work->source = resources.asset_source();
        m_work->device = &resources.device();
        m_work->jobs = resources.jobs();
        m_work->loaded = resources.loaded_raw();
        m_work->run([work = m_work, read = std::move(read)] { work->follow(read); });
    }

    SceneLoading::~SceneLoading() {
        m_work->is_cancelled = true;
    }

    void SceneLoading::update(const std::chrono::microseconds budget) {
        const auto end = std::chrono::steady_clock::now() + budget;
        do {
            std::unique_lock lock{m_work->mutex};
            if (m_work->ready.empty())
                return;
            auto [reference, asset] = std::move(m_work->ready.front());
            m_work->ready.pop_front();
            lock.unlock();
            m_resources.take_in(reference, std::move(asset));
            lock.lock();
            ++m_work->given;
        } while (std::chrono::steady_clock::now() < end);
    }

    bool SceneLoading::is_ready() const {
        const std::lock_guard lock{m_work->mutex};
        return m_work->is_all_given();
    }

    SceneLoading::Progress SceneLoading::progress() const {
        const std::lock_guard lock{m_work->mutex};
        return {m_work->given, m_work->total, m_work->name};
    }

    SceneLoading::Document SceneLoading::take_document() {
        const std::lock_guard lock{m_work->mutex};
        return std::move(m_work->document);
    }

    SceneLoading::Read asset_reader(const resources::ResourceManager& resources, std::string name) {
        return [source = resources.asset_source(), name = std::move(name)] {
            return source->load_document(AssetKind::Scene, name)
                .transform_error([](const Error<resources::AssetError>& error) {
                    const bool is_missing = error == resources::AssetError::NotFound;
                    return Error<SceneError>{is_missing ? SceneError::NotFound : SceneError::Malformed, error.subject,
                                             error.detail};
                })
                .and_then(upgrade_scene);
        };
    }
} // namespace star::scene
