#pragma once

#include <algorithm>
#include <memory>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace star::editor {
    class ICommand {
      public:
        virtual ~ICommand() = default;

        ICommand() = default;
        ICommand(const ICommand&) = delete;
        ICommand& operator=(const ICommand&) = delete;

        virtual void execute() = 0;
        virtual void undo() = 0;

        [[nodiscard]] virtual std::string_view label() const = 0;
        [[nodiscard]] virtual bool is_valid() const = 0;
    };

    class GroupCommand final : public ICommand {
      public:
        GroupCommand(std::vector<std::unique_ptr<ICommand>> steps, std::string label)
            : m_steps(std::move(steps)), m_label(std::move(label)) {}

        void execute() override {
            for (const auto& step : m_steps)
                step->execute();
        }

        void undo() override {
            for (const auto& step : m_steps | std::views::reverse)
                step->undo();
        }

        [[nodiscard]] std::string_view label() const override {
            return m_label;
        }

        [[nodiscard]] bool is_valid() const override {
            return std::ranges::all_of(m_steps, [](const auto& step) { return step->is_valid(); });
        }

      private:
        std::vector<std::unique_ptr<ICommand>> m_steps;
        std::string m_label;
    };
} // namespace star::editor
