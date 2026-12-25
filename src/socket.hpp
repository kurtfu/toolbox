#ifndef SOCKET_HPP
#define SOCKET_HPP

/*****************************************************************************/
/*** HEADER INCLUDES *********************************************************/

#include "result.hpp"

#if defined(_WIN32)
    #include <winsock2.h>
    #include <ws2tcpip.h>
#else
    #include <arpa/inet.h>
    #include <netinet/in.h>
    #include <netinet/tcp.h>
    #include <sys/socket.h>

    #include <poll.h>
    #include <unistd.h>
#endif

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string_view>

#if defined(_WIN32)
inline const bool winsock_initialized = [] {
    WSADATA data{};

    if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
    {
        return false;
    }

    std::atexit([] { WSACleanup(); });
    return true;
}();
#endif

/*****************************************************************************/
/*** MACRO DEFINITIONS *******************************************************/

#if defined(_WIN32)
    #define SOCKET_ERROR_CODE WSAGetLastError()
#else
    #define SOCKET_ERROR_CODE errno
#endif

/*****************************************************************************/
/*** CLASSES *****************************************************************/

class socket_t
{
    friend success_t<socket_t>;

#if defined(_WIN32)
    using descriptor_t = SOCKET;

    static constexpr descriptor_t invalid_descriptor = INVALID_SOCKET;
    static constexpr int invalid_argument = WSAEINVAL;
    static constexpr int socket_error = SOCKET_ERROR;
#else
    using descriptor_t = int;

    static constexpr descriptor_t invalid_descriptor = -1;
    static constexpr int invalid_argument = EINVAL;
    static constexpr int socket_error = -1;
#endif

public:
    static constexpr int default_backlog_length = 128;

    [[nodiscard]] static result_t<socket_t, int> create()
    {
#if defined(__linux__)
        auto descriptor = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
#else
        auto descriptor = ::socket(AF_INET, SOCK_STREAM, 0);
#endif

        if (descriptor == invalid_descriptor)
        {
            return fail_t<int>(SOCKET_ERROR_CODE);
        }

        return success_t<socket_t>(descriptor);
    }

    socket_t()
#if defined(__linux__)
        : m_descriptor(::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0))

#else
        : m_descriptor(::socket(AF_INET, SOCK_STREAM, 0))
#endif
    {
        int enable = 1;

        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        const auto* value = reinterpret_cast<const char*>(&enable);

        ::setsockopt(m_descriptor, IPPROTO_TCP, TCP_NODELAY, value, sizeof(enable));

#if defined(SO_NOSIGPIPE)
        ::setsockopt(m_descriptor, SOL_SOCKET, SO_NOSIGPIPE, value, sizeof(enable));
#endif
    }

    socket_t(socket_t&& that) noexcept
        : m_descriptor(that.m_descriptor)
    {
        that.m_descriptor = invalid_descriptor;
    }

    socket_t& operator=(socket_t&& that) noexcept
    {
        if (this != std::addressof(that))
        {
            close();

            this->m_descriptor = that.m_descriptor;
            that.m_descriptor = invalid_descriptor;
        }

        return *this;
    }

    ~socket_t()
    {
        close();
    }

    socket_t(const socket_t& /* that */) = delete;
    socket_t& operator=(const socket_t& /* that */) = delete;

    [[nodiscard]] result_t<void, int> bind(std::string_view addr, uint16_t port) const
    {
        sockaddr_in socket{};

        socket.sin_family = AF_INET;
        socket.sin_port = htons(port);

        // NOLINTNEXTLINE(bugprone-suspicious-stringview-data-usage)
        if (::inet_pton(AF_INET, addr.data(), &socket.sin_addr) != 1)
        {
            return fail_t<int>(invalid_argument);
        }

        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        auto* sock_addr = reinterpret_cast<sockaddr*>(&socket);

        int enable = 1;

        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        const auto* value = reinterpret_cast<const char*>(&enable);

        ::setsockopt(m_descriptor, SOL_SOCKET, SO_REUSEADDR, value, sizeof(enable));

#if defined(__linux__) || defined(__APPLE__)
        ::setsockopt(m_descriptor, SOL_SOCKET, SO_REUSEPORT, &enable, sizeof(enable));
#endif

        auto result = ::bind(m_descriptor, sock_addr, sizeof(socket));

        if (result == socket_error)
        {
            return fail_t<int>(SOCKET_ERROR_CODE);
        }

        return {};
    }

    [[nodiscard]] result_t<void, int> listen(int backlog = default_backlog_length) const
    {
        auto result = ::listen(m_descriptor, backlog);

        if (result == socket_error)
        {
            return fail_t<int>(SOCKET_ERROR_CODE);
        }

        return {};
    }

    [[nodiscard]] result_t<socket_t, int> accept() const
    {
#if defined(__linux__)
        auto client_fd = ::accept4(m_descriptor, nullptr, nullptr, SOCK_CLOEXEC);
#else
        auto client_fd = ::accept(m_descriptor, nullptr, nullptr);
#endif

        if (client_fd == invalid_descriptor)
        {
            return fail_t<int>(SOCKET_ERROR_CODE);
        }

        return success_t<socket_t>{client_fd};
    }

    [[nodiscard]] result_t<void, int> connect(std::string_view addr, uint16_t port) const
    {
        sockaddr_in socket{};

        socket.sin_family = AF_INET;
        socket.sin_port = htons(port);

        // NOLINTNEXTLINE(bugprone-suspicious-stringview-data-usage)
        if (::inet_pton(AF_INET, addr.data(), &socket.sin_addr) != 1)
        {
            return fail_t<int>(invalid_argument);
        }

        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        auto* socket_addr = reinterpret_cast<sockaddr*>(&socket);

        auto result = ::connect(m_descriptor, socket_addr, sizeof(socket));

        if (result == socket_error)
        {
            return fail_t<int>(SOCKET_ERROR_CODE);
        }

        return {};
    }

    void close()
    {
        if (m_descriptor != invalid_descriptor)
        {
#if defined(_WIN32)
            ::shutdown(m_descriptor, SD_BOTH);
            ::closesocket(m_descriptor);
#else
            ::shutdown(m_descriptor, SHUT_RDWR);
            ::close(m_descriptor);
#endif

            m_descriptor = invalid_descriptor;
        }
    }

    [[nodiscard]] result_t<std::size_t, int> send(std::string_view message) const
    {
        return send(message.data(), message.length());
    }

    [[nodiscard]] result_t<std::size_t, int> send(const void* data, std::size_t length) const
    {
#if defined(_WIN32)
        const auto* buffer = static_cast<const char*>(data);
        auto size = static_cast<int>(length);
#else
        const auto* buffer = data;
        auto size = length;
#endif

#if defined(MSG_NOSIGNAL)
        constexpr int flags = MSG_NOSIGNAL;
#else
        constexpr int flags = 0;
#endif

        auto result = ::send(m_descriptor, buffer, size, flags);

        if (result == socket_error)
        {
            return fail_t<int>(SOCKET_ERROR_CODE);
        }

        return success_t<std::size_t>(static_cast<std::size_t>(result));
    }

    [[nodiscard]] result_t<std::size_t, int> recv(void* data, std::size_t length) const
    {
#if defined(_WIN32)
        auto* buffer = static_cast<char*>(data);
        auto size = static_cast<int>(length);
#else
        auto* buffer = data;
        auto size = static_cast<size_t>(length);
#endif

        auto result = ::recv(m_descriptor, buffer, size, 0);

        if (result == socket_error)
        {
            return fail_t<int>(SOCKET_ERROR_CODE);
        }

        auto received = static_cast<std::size_t>(result);

        if (received > length)
        {
            return fail_t<int>(EMSGSIZE);
        }

        return success_t<std::size_t>(received);
    }

    [[nodiscard]] result_t<std::size_t, int> poll(int timeout) const
    {
        pollfd pfd{};

        pfd.fd = m_descriptor;
        pfd.events = POLLIN;
        pfd.revents = 0;

#if defined(_WIN32)
        auto result = WSAPoll(std::addressof(pfd), 1, timeout);
#else
        auto result = ::poll(std::addressof(pfd), 1, timeout);
#endif

        if (result == socket_error)
        {
            return fail_t<int>(SOCKET_ERROR_CODE);
        }

        if (result > 0 && (pfd.revents & (POLLIN | POLLERR)) == 0)
        {
            return fail_t<int>((pfd.revents & POLLNVAL) != 0 ? EBADF : ENOTCONN);
        }

        return success_t<std::size_t>(static_cast<std::size_t>(result));
    }

    [[nodiscard]] descriptor_t native_handle() const
    {
        return m_descriptor;
    }

private:
    explicit socket_t(descriptor_t descriptor)
        : m_descriptor(descriptor)
    {
        int enable = 1;

        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        const auto* value = reinterpret_cast<const char*>(&enable);

        ::setsockopt(m_descriptor, IPPROTO_TCP, TCP_NODELAY, value, sizeof(enable));

#if defined(SO_NOSIGPIPE)
        ::setsockopt(m_descriptor, SOL_SOCKET, SO_NOSIGPIPE, value, sizeof(enable));
#endif
    }

    descriptor_t m_descriptor;
};

#endif  // SOCKET_HPP
