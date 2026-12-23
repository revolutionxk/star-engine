#include "star/physics/collision_layers.hpp"

#include <algorithm>

#include <nlohmann/json.hpp>

namespace star::physics {
    CollisionLayers::CollisionLayers() {
        m_masks.fill(ALL_LAYERS);
    }

    CollisionLayers CollisionLayers::read(const nlohmann::json& document) {
        CollisionLayers layers;
        if (!document.is_object())
            return layers;
        if (const auto names = document.find("names"); names != document.end() && names->is_array())
            for (std::size_t i = 0; i < std::min(names->size(), MOST_LAYERS); ++i) {
                layers.m_names.resize(std::max(layers.m_names.size(), i + 1));
                if (const auto& name = (*names)[i]; name.is_string())
                    layers.rename(i, name.get<std::string>());
            }
        if (const auto apart = document.find("apart"); apart != document.end() && apart->is_array())
            for (const auto& pair : *apart)
                if (pair.is_array() && pair.size() == 2 && pair[0].is_number_unsigned() && pair[1].is_number_unsigned())
                    layers.set_colliding(pair[0].get<std::size_t>(), pair[1].get<std::size_t>(), false);
        return layers;
    }

    nlohmann::json CollisionLayers::write() const {
        auto apart = nlohmann::json::array();
        for (std::size_t first = 0; first < m_names.size(); ++first)
            for (std::size_t second = first; second < m_names.size(); ++second)
                if (!are_colliding(first, second))
                    apart.push_back({first, second});
        return {{"names", m_names}, {"apart", std::move(apart)}};
    }

    bool CollisionLayers::is_used(const std::size_t layer) const noexcept {
        return layer < m_names.size() && !m_names[layer].empty();
    }

    int CollisionLayers::find(const std::string_view name) const noexcept {
        const auto it = std::ranges::find(m_names, name);
        return it != m_names.end() && !name.empty() ? static_cast<int>(it - m_names.begin()) : -1;
    }

    bool CollisionLayers::add(std::string name) {
        if (name.empty() || find(name) >= 0)
            return false;
        if (const auto free = std::ranges::find(m_names, std::string{}); free != m_names.end())
            *free = std::move(name);
        else if (m_names.size() < MOST_LAYERS)
            m_names.push_back(std::move(name));
        else
            return false;
        return true;
    }

    void CollisionLayers::rename(const std::size_t layer, std::string name) {
        if (layer < m_names.size() && !name.empty() && find(name) < 0)
            m_names[layer] = std::move(name);
    }

    void CollisionLayers::remove(const std::size_t layer) {
        if (layer == DEFAULT_LAYER || layer >= m_names.size())
            return;
        for (std::size_t other = 0; other < MOST_LAYERS; ++other)
            set_colliding(layer, other, true);
        m_names[layer].clear();
        while (m_names.back().empty())
            m_names.pop_back();
    }

    void CollisionLayers::set_colliding(const std::size_t first, const std::size_t second,
                                        const bool is_colliding) noexcept {
        if (first >= MOST_LAYERS || second >= MOST_LAYERS)
            return;
        const auto change = [is_colliding](LayerMask& mask, const std::size_t layer) {
            const LayerMask bit = LayerMask{1} << layer;
            mask = is_colliding ? mask | bit : mask & ~bit;
        };
        change(m_masks[first], second);
        change(m_masks[second], first);
    }
} // namespace star::physics
