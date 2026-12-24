#ifndef THREAD_HPP
#define THREAD_HPP

/*****************************************************************************/
/*** HEADER INCLUDES *********************************************************/

#include "result.hpp"

#if defined(__linux__)
    #include <pthread.h>
    #include <sched.h>
#endif  // __linux__

#include <cerrno>
#include <memory>
#include <string>
#include <thread>
#include <utility>

/*****************************************************************************/
/*** CLASSES *****************************************************************/

class thread_t
{
public:
    thread_t() = default;

    template <typename F, typename... Args>
    explicit thread_t(F&& fn, Args&&... args)
        : m_thread(std::forward<F>(fn), std::forward<Args>(args)...)
    {}

    thread_t(const thread_t& /* that */) = delete;
    thread_t(thread_t&& /* that */) = default;

    ~thread_t()
    {
        if (m_thread.joinable())
        {
            m_thread.join();
        }
    }

    thread_t& operator=(const thread_t& /* that */) = delete;

    thread_t& operator=(thread_t&& that) noexcept
    {
        if (this != std::addressof(that))
        {
            if (m_thread.joinable())
            {
                m_thread.join();
            }

            m_thread = std::move(that.m_thread);
        }

        return *this;
    }

    [[nodiscard]] bool joinable() const noexcept
    {
        return m_thread.joinable();
    }

    void join()
    {
        m_thread.join();
    }

    [[nodiscard]] result_t<void, int> set_name(const std::string& name)
    {
        if (m_thread.get_id() == std::thread::id())
        {
            return fail_t<int>(ESRCH);
        }

#if defined(__linux__)
        return check(pthread_setname_np(m_thread.native_handle(), name.c_str()));
#else
        (void)name;
        return fail_t<int>(ENOTSUP);
#endif
    }

    [[nodiscard]] result_t<void, int> set_affinity(int core)
    {
        if (core == -1)
        {
            return {};
        }

        if (m_thread.get_id() == std::thread::id())
        {
            return fail_t<int>(ESRCH);
        }

#if defined(__linux__)
        pin(core);
#else
        return fail_t<int>(ENOTSUP);
#endif

        return {};
    }

    [[nodiscard]] static result_t<void, int> pin_this_thread_to_core(int index)
    {
        if (index == -1)
        {
            return {};
        }

#if defined(__linux__)
        return pin(pthread_self(), index);
#else
        return fail_t<int>(ENOTSUP);

#endif
    }

private:
#if defined(__linux__)
    static result_t<void, int> pin(pthread_t thread, int core)
    {
        cpu_set_t cpuset{};

        CPU_ZERO(&cpuset);
        CPU_SET(index, &cpuset);
        CPU_SET(static_cast<std::size_t>(core), &cpuset);

        return check(pthread_setaffinity_np(pthread_self(), sizeof(cpuset), &cpuset));
    }

    static result_t<void, int> check(int status)
    {
        if (status != 0)
        {
            return fail_t<int>(status);
        }

        return {};
    }
#endif

    std::thread m_thread;
};

#endif  // THREAD_HPP
