#pragma once

#include <expected>
#include <string>
#include <string_view>
#include <utility>

namespace star {
    template<typename Code>
    struct Error {
        Code code{};
        std::string subject;
        std::string detail;

        [[nodiscard]] friend bool operator==(const Error& error, const Code code) noexcept {
            return error.code == code;
        }
    };

    template<typename T, typename Code>
    using Result = std::expected<T, Error<Code>>;

    template<typename Code>
    [[nodiscard]] std::unexpected<Error<Code>> fail(const Code code, std::string subject = {},
                                                    std::string detail = {}) {
        return std::unexpected(Error<Code>{code, std::move(subject), std::move(detail)});
    }

    template<typename Code>
    [[nodiscard]] std::string describe(const Error<Code>& error) {
        std::string text = error.subject.empty() ? std::string{} : error.subject + ": ";
        text += describe(error.code);
        if (!error.detail.empty())
            text += " (" + error.detail + ")";
        return text;
    }
} // namespace star
