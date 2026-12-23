#pragma once

#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "command.hpp"
#include "star/core/types.hpp"

namespace star::editor {
    class CommandStack {
      public:
        explicit CommandStack(const std::size_t max_depth = 100) : m_max_depth(max_depth) {}

        void push(std::unique_ptr<Command> command) {
            if (!command)
                return;

            command->execute();
            record(std::move(command));
        }

        void group(std::string label, const std::function<void()>& pushes) {
            std::vector<std::unique_ptr<Command>> steps;
            auto* const outer = std::exchange(m_group, &steps);
            pushes();
            m_group = outer;
            if (!steps.empty())
                record(std::make_unique<GroupCommand>(std::move(steps), std::move(label)));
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
            std::unique_ptr<Command> command;
            u64 id{0};
        };

        struct History {
            std::vector<Entry> done;
            std::vector<Entry> undone;
            u64 base{0};
        };

        static constexpr u64 NEVER_SAVED = std::numeric_limits<u64>::max();

        void record(std::unique_ptr<Command> command) {
            if (m_group) {
                m_group->push_back(std::move(command));
                return;
            }
            m_undone.clear();
            m_done.push_back({std::move(command), m_next_id++});

            if (m_max_depth > 0 && m_done.size() > m_max_depth) {
                m_base = m_done.front().id;
                m_done.erase(m_done.begin());
            }
        }

        [[nodiscard]] static u64 state_of(const std::vector<Entry>& done, const u64 base) noexcept {
            return done.empty() ? base : done.back().id;
        }

        [[nodiscard]] u64 state() const noexcept {
            return state_of(m_done, m_base);
        }

        std::vector<Entry> m_done;
        std::vector<Entry> m_undone;
        std::optional<History> m_suspended;
        std::vector<std::unique_ptr<Command>>* m_group{nullptr};
        std::size_t m_max_depth;
        u64 m_next_id{1};
        u64 m_base{0};
        u64 m_saved{0};
    };
} // namespace star::editor
