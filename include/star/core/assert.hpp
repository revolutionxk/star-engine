#pragma once

#include "logger.hpp"

#if defined(_MSC_VER)
    #define STAR_DEBUGBREAK() __debugbreak()
#elif defined(__clang__)
    #define STAR_DEBUGBREAK() __builtin_debugtrap()
#elif defined(__GNUC__)
    #define STAR_DEBUGBREAK() __builtin_trap()
#else
    #define STAR_DEBUGBREAK() std::abort()
#endif

#ifndef NDEBUG
    #define STAR_ASSERT(condition, ...)                                                                                \
        do {                                                                                                           \
            if (!(condition)) {                                                                                        \
                STAR_LOG_CRITICAL(::star::LogCategory::Core, "Assertion failed at {}:{}: {}", __FILE__, __LINE__,      \
                                  fmt::format(__VA_ARGS__));                                                           \
                STAR_DEBUGBREAK();                                                                                     \
            }                                                                                                          \
        } while (0)
#else
    #define STAR_ASSERT(condition, ...) ((void)0)
#endif
