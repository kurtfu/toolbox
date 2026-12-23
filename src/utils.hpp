#ifndef UTILS_HPP
#define UTILS_HPP

/*****************************************************************************/
/*** HEADER INCLUDES *********************************************************/

#include <chrono>
#include <functional>
#include <string_view>
#include <utility>
#include <exception>
#include <iostream>

/*****************************************************************************/
/*** MACRO DEFINITIONS *******************************************************/

#define panic(message) annotate_and_terminate(message, __FILE__, __LINE__)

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
    requires std::invocable<F, Args...> && std::is_void_v<std::invoke_result_t<F, Args...>>
void repeat_for(std::chrono::duration<Rep, Period> duration, F&& fn, Args&&... args)
{
    auto start = std::chrono::steady_clock::now();

    while (std::chrono::steady_clock::now() - start < duration)
    {
        std::invoke(std::forward<F>(fn), std::forward<Args>(args)...);
    }
}

inline void annotate_and_terminate(const char* message, const char* file, int line)
{
    std::cerr << "Program panicked with\n"
              << "  " << message << '\n'
              << "On File: " << file << '\n'
              << "At Line: " << line << '\n';

    std::terminate();
}

inline void annotate_and_terminate(std::string_view message, const char* file, int line)
{
    annotate_and_terminate(message.data(), file, line);
}

#endif  // UTILS_HPP
