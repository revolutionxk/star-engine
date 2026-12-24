#pragma once

#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/core/uuid.hpp"
#include "star/resources/source/asset_id.hpp"

namespace star::resources {
    template<typename T>
    class Assets {
      public:
        Handle<T> add(AssetId id, T asset, const std::string_view variant = {}) {
            if (const auto existing = find(id.name, variant); existing.is_valid())
                return existing;

            const u32 index = take_slot();
            Slot& slot = m_slots[index];
            slot.name_key = key(id.name, variant);
            slot.uuid_key = key(id.uuid, variant);
            slot.id = std::move(id);
            slot.asset.emplace(std::move(asset));

            m_by_name[slot.name_key] = index;
            if (slot.uuid_key.is_valid())
                m_by_uuid[slot.uuid_key] = index;
            return {index, slot.generation};
        }

        std::optional<T> remove(const Handle<T> handle) {
            Slot* slot = slot_of(handle);
            if (!slot)
                return std::nullopt;

            if (const auto it = m_by_name.find(slot->name_key); it != m_by_name.end() && it->second == handle.id)
                m_by_name.erase(it);
            if (const auto it = m_by_uuid.find(slot->uuid_key); it != m_by_uuid.end() && it->second == handle.id)
                m_by_uuid.erase(it);
            m_free.push_back(handle.id);
            ++slot->generation;
            slot->id = {};
            return std::exchange(slot->asset, std::nullopt);
        }

        void follow_moved_file(const std::string& from, const std::string& to) {
            for (u32 index = 0; index < m_slots.size(); ++index) {
                Slot& slot = m_slots[index];
                auto name = slot.asset ? moved_name(slot.id.name, from, to) : std::nullopt;
                if (!name)
                    continue;
                if (const auto it = m_by_name.find(slot.name_key); it != m_by_name.end() && it->second == index)
                    m_by_name.erase(it);
                slot.name_key.replace(0, slot.id.name.size(), *name);
                slot.id.name = std::move(*name);
                m_by_name[slot.name_key] = index;
            }
        }

        [[nodiscard]] T* get(const Handle<T> handle) noexcept {
            Slot* slot = slot_of(handle);
            return slot ? &*slot->asset : nullptr;
        }

        [[nodiscard]] const T* get(const Handle<T> handle) const noexcept {
            const Slot* slot = slot_of(handle);
            return slot ? &*slot->asset : nullptr;
        }

        [[nodiscard]] AssetId id_of(const Handle<T> handle) const {
            const Slot* slot = slot_of(handle);
            return slot ? slot->id : AssetId{};
        }

        [[nodiscard]] Handle<T> find(const std::string& name, const std::string_view variant = {}) const {
            return handle_at(m_by_name, key(name, variant));
        }

        [[nodiscard]] Handle<T> find(const UUID& uuid, const std::string_view variant = {}) const {
            return handle_at(m_by_uuid, key(uuid, variant));
        }

        [[nodiscard]] std::vector<Handle<T>> all() const {
            std::vector<Handle<T>> handles;
            for (u32 i = 0; i < m_slots.size(); ++i)
                if (m_slots[i].asset)
                    handles.push_back({i, m_slots[i].generation});
            return handles;
        }

      private:
        struct Slot {
            std::optional<T> asset;
            AssetId id;
            std::string name_key;
            UUID uuid_key;
            u32 generation{1};
        };

        [[nodiscard]] static std::string key(const std::string& name, const std::string_view variant) {
            return variant.empty() ? name : name + '?' + std::string{variant};
        }

        [[nodiscard]] static UUID key(const UUID& uuid, const std::string_view variant) {
            return variant.empty() || !uuid.is_valid() ? uuid : UUID::derive(uuid, variant);
        }

        template<typename Map, typename Key>
        [[nodiscard]] Handle<T> handle_at(const Map& map, const Key& key) const {
            const auto it = map.find(key);
            return it != map.end() ? Handle<T>{it->second, m_slots[it->second].generation} : Handle<T>{};
        }

        template<typename Self>
        [[nodiscard]] auto* slot_of(this Self& self, const Handle<T> handle) noexcept {
            const bool alive = handle.id < self.m_slots.size() &&
                               self.m_slots[handle.id].generation == handle.generation &&
                               self.m_slots[handle.id].asset.has_value();
            return alive ? &self.m_slots[handle.id] : nullptr;
        }

        u32 take_slot() {
            if (m_free.empty()) {
                m_slots.emplace_back();
                return static_cast<u32>(m_slots.size() - 1);
            }
            const u32 index = m_free.back();
            m_free.pop_back();
            return index;
        }

        std::deque<Slot> m_slots;
        std::vector<u32> m_free;
        std::unordered_map<std::string, u32> m_by_name;
        std::unordered_map<UUID, u32> m_by_uuid;
    };
} // namespace star::resources
