#ifndef UTILS_HPP
#define UTILS_HPP

/*****************************************************************************/
/*** HEADER INCLUDES *********************************************************/

#include <chrono>
#include <functional>

#include <fmt/format.h>

/*****************************************************************************/
/*** MACRO DEFINITIONS *******************************************************/

#define panic(...) annotate_and_terminate(__FILE__, __LINE__, __VA_ARGS__)

/*****************************************************************************/
/*** CLASSES *****************************************************************/

namespace utils
{
    struct nothing_t
    {};

    struct something_t
    {};

    inline constexpr nothing_t nothing{};
    inline constexpr something_t something{};
}  // namespace utils

/*****************************************************************************/
/*** FUNCTION DEFINITIONS ****************************************************/

template <typename Rep, typename Period, typename F, typename... Args>
    requires std::invocable<F&, Args&...> && std::is_void_v<std::invoke_result_t<F&, Args&...>>
void repeat_for(std::chrono::duration<Rep, Period> duration, F&& fn, Args&&... args)  // NOLINT(cppcoreguidelines-missing-std-forward)
{
    auto start = std::chrono::steady_clock::now();

    while (std::chrono::steady_clock::now() - start < duration)
    {
        std::invoke(fn, args...);
    }
}

[[noreturn]] inline void annotate_and_terminate(const char* file, int line, const std::string& message) noexcept
{
    fmt::print(stderr,
               "Program panicked with\n"
               " {}\n"
               "On File: {}\n"
               "At Line: {}\n",
               message,
               file,
               line);

    std::abort();
}

[[noreturn]] inline void annotate_and_terminate(const char* file, int line, const char* message) noexcept
{
    annotate_and_terminate(file, line, std::string(message ? message : "unspecified reason"));
}

template <typename... Args>
    requires(sizeof...(Args) > 0)
[[noreturn]] void annotate_and_terminate(const char* file, int line, fmt::format_string<Args...> fmt, Args&&... args) noexcept
{
    annotate_and_terminate(file, line, fmt::format(fmt, std::forward<Args>(args)...));
}

#endif  // UTILS_HPP
