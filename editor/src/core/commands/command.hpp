#pragma once

#include <algorithm>
#include <memory>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

namespace star::editor {
    class Command {
      public:
        virtual ~Command() = default;

        Command(const Command&) = delete;
        Command& operator=(const Command&) = delete;

        virtual void execute() = 0;
        virtual void undo() = 0;

        [[nodiscard]] virtual bool is_valid() const = 0;

        [[nodiscard]] const std::string& label() const noexcept {
            return m_label;
        }

      protected:
        explicit Command(std::string label) : m_label(std::move(label)) {}

      private:
        std::string m_label;
    };

    class GroupCommand final : public Command {
      public:
        GroupCommand(std::vector<std::unique_ptr<Command>> steps, std::string label)
            : Command(std::move(label)), m_steps(std::move(steps)) {}

        void execute() override {
            for (const auto& step : m_steps)
                step->execute();
        }

        void undo() override {
            for (const auto& step : m_steps | std::views::reverse)
                step->undo();
        }

        [[nodiscard]] bool is_valid() const override {
            return std::ranges::all_of(m_steps, [](const auto& step) { return step->is_valid(); });
        }

      private:
        std::vector<std::unique_ptr<Command>> m_steps;
    };
} // namespace star::editor
