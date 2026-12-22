#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <thread>
#include <vector>

namespace star {
    inline std::atomic<int> busy_helpers{0};

    template<typename Work>
    void parallel_for(const std::size_t count, const Work& work) {
        std::atomic<std::size_t> next{0};
        const auto run = [&] {
            for (std::size_t i = next++; i < count; i = next++)
                work(i);
        };

        const int cores = static_cast<int>(std::thread::hardware_concurrency());
        const int wanted = std::clamp(static_cast<int>(std::min<std::size_t>(count, 1024)) - 1, 0, cores);
        const int granted = std::clamp(cores - 1 - busy_helpers.fetch_add(wanted), 0, wanted);
        busy_helpers.fetch_sub(wanted - granted);

        std::vector<std::thread> helpers;
        for (int i = 0; i < granted; ++i)
            helpers.emplace_back(run);
        run();
        for (auto& helper : helpers)
            helper.join();
        busy_helpers.fetch_sub(granted);
    }
} // namespace star
