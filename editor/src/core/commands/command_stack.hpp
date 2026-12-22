#pragma once

#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "command.hpp"
#include "star/core/types.hpp"

namespace star::editor {
    class CommandStack {
      public:
        explicit CommandStack(const std::size_t max_depth = 100) : m_max_depth(max_depth) {}

        void push(std::unique_ptr<ICommand> command) {
            if (!command)
                return;

            command->execute();
            m_undone.clear();
            m_done.push_back({std::move(command), m_next_id++});

            if (m_max_depth > 0 && m_done.size() > m_max_depth) {
                m_base = m_done.front().id;
                m_done.erase(m_done.begin());
            }
        }

        void undo() {
            if (m_done.empty())
                return;

            if (!m_done.back().command->is_valid()) {
                clear();
                return;
            }

            m_done.back().command->undo();
            m_undone.push_back(std::move(m_done.back()));
            m_done.pop_back();
        }

        void redo() {
            if (m_undone.empty())
                return;

            if (!m_undone.back().command->is_valid()) {
                clear();
                return;
            }

            m_undone.back().command->execute();
            m_done.push_back(std::move(m_undone.back()));
            m_undone.pop_back();
        }

        void clear() {
            m_base = state();
            m_done.clear();
            m_undone.clear();
        }

        void suspend() {
            const u64 current = state();
            m_suspended = History{std::move(m_done), std::move(m_undone), m_base};
            m_base = current;
            m_done.clear();
            m_undone.clear();
        }

        void resume() {
            if (!m_suspended)
                return;

            m_done = std::move(m_suspended->done);
            m_undone = std::move(m_suspended->undone);
            m_base = m_suspended->base;
            m_suspended.reset();
        }

        void mark_saved() noexcept {
            m_saved = state();
        }

        void mark_changed() noexcept {
            if (!m_suspended)
                m_saved = NEVER_SAVED;
        }

        [[nodiscard]] bool has_unsaved_changes() const noexcept {
            return m_saved != (m_suspended ? state_of(m_suspended->done, m_suspended->base) : state());
        }

        [[nodiscard]] bool can_undo() const noexcept {
            return !m_done.empty();
        }

        [[nodiscard]] bool can_redo() const noexcept {
            return !m_undone.empty();
        }

        [[nodiscard]] std::string_view undo_label() const {
            return m_done.empty() ? std::string_view{} : m_done.back().command->label();
        }

        [[nodiscard]] std::string_view redo_label() const {
            return m_undone.empty() ? std::string_view{} : m_undone.back().command->label();
        }

        [[nodiscard]] std::size_t depth() const noexcept {
            return m_done.size();
        }

      private:
        struct Entry {
            std::unique_ptr<ICommand> command;
            u64 id{0};
        };

        struct History {
            std::vector<Entry> done;
            std::vector<Entry> undone;
            u64 base{0};
        };

        static constexpr u64 NEVER_SAVED = std::numeric_limits<u64>::max();

        [[nodiscard]] static u64 state_of(const std::vector<Entry>& done, const u64 base) noexcept {
            return done.empty() ? base : done.back().id;
        }

        [[nodiscard]] u64 state() const noexcept {
            return state_of(m_done, m_base);
        }

        std::vector<Entry> m_done;
        std::vector<Entry> m_undone;
        std::optional<History> m_suspended;
        std::size_t m_max_depth;
        u64 m_next_id{1};
        u64 m_base{0};
        u64 m_saved{0};
    };
} // namespace star::editor
