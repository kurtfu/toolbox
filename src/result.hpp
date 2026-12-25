#ifndef RESULT_HPP
#define RESULT_HPP

/*****************************************************************************/
/*** HEADER INCLUDES *********************************************************/

#include "either.hpp"

#include <type_traits>
#include <utility>

/*****************************************************************************/
/*** CLASSES *****************************************************************/

template <typename T>
class success_t
{
public:
    using value_type = T;
    using reference = value_type&;
    using const_reference = const value_type&;

    template <typename... Args>
        requires(!(sizeof...(Args) == 1 && (std::is_same_v<std::remove_cvref_t<Args>, success_t> && ...)))
    explicit constexpr success_t(Args&&... args)
        : m_storage(std::forward<Args>(args)...)
    {}

    constexpr reference value()
    {
        return m_storage;
    }

    [[nodiscard]] constexpr const_reference value() const
    {
        return m_storage;
    }

    constexpr reference operator*()
    {
        return m_storage;
    }

    [[nodiscard]] constexpr const_reference operator*() const
    {
        return m_storage;
    }

private:
    value_type m_storage;
};

template <>
class success_t<void>
{};

template <typename T>
class fail_t
{
public:
    using value_type = T;
    using reference = value_type&;
    using const_reference = const value_type&;

    template <typename... Args>
        requires(!(sizeof...(Args) == 1 && (std::is_same_v<std::remove_cvref_t<Args>, fail_t> && ...)))
    explicit constexpr fail_t(Args&&... args)
        : m_storage(std::forward<Args>(args)...)
    {}

    constexpr reference value()
    {
        return m_storage;
    }

    [[nodiscard]] constexpr const_reference value() const
    {
        return m_storage;
    }

    constexpr reference operator*()
    {
        return m_storage;
    }

    [[nodiscard]] constexpr const_reference operator*() const
    {
        return m_storage;
    }

private:
    value_type m_storage;
};

template <typename Value, typename Error, typename = void>
class result_t;

template <typename Value, typename Error>
class result_t<Value, Error, std::enable_if_t<!std::is_void_v<Value>>>
{
    using storage_type = either_t<Value, Error>;

    static constexpr auto value_tag = storage_type::left;
    static constexpr auto error_tag = storage_type::right;

public:
    using value_type = Value;
    using error_type = Error;

    // NOLINTNEXTLINE(google-explicit-constructor, cppcoreguidelines-rvalue-reference-param-not-moved)
    constexpr result_t(success_t<value_type>&& item)
        : m_storage(value_tag, std::move(*item))
        , m_has_value(true)
    {}

    // NOLINTNEXTLINE(google-explicit-constructor, cppcoreguidelines-rvalue-reference-param-not-moved)
    constexpr result_t(fail_t<error_type>&& item)
        : m_storage(error_tag, std::move(*item))
        , m_has_value(false)
    {}

    constexpr result_t(const result_t&) = delete;
    constexpr result_t(result_t&&) = delete;

    constexpr result_t(result_t&&)
        requires(std::is_trivially_move_constructible_v<Value> && std::is_trivially_move_constructible_v<Error>)
    = default;

    constexpr ~result_t()
    {
        if (m_has_value)
        {
            m_storage.destruct(value_tag);
        }
        else
        {
            m_storage.destruct(error_tag);
        }
    }

    constexpr ~result_t()
        requires(std::is_trivially_destructible_v<Value> && std::is_trivially_destructible_v<Error>)
    = default;

    result_t& operator=(const result_t&) = delete;
    result_t& operator=(result_t&&) = delete;

    constexpr value_type& value() & noexcept
    {
        return m_storage.get(value_tag);
    }

    constexpr const value_type& value() const& noexcept
    {
        return m_storage.get(value_tag);
    }

    constexpr value_type&& value() && noexcept
    {
        return std::move(m_storage.get(value_tag));
    }

    constexpr error_type& error() & noexcept
    {
        return m_storage.get(error_tag);
    }

    constexpr const error_type& error() const& noexcept
    {
        return m_storage.get(error_tag);
    }

    constexpr error_type&& error() && noexcept
    {
        return std::move(m_storage.get(error_tag));
    }

    [[nodiscard]] constexpr bool has_value() const noexcept
    {
        return m_has_value;
    }

    explicit constexpr operator bool() const noexcept
    {
        return m_has_value;
    }

private:
    storage_type m_storage;
    bool m_has_value;
};

template <typename Value, typename Error>
class result_t<Value, Error, std::enable_if_t<std::is_void_v<Value>>>
{
    using storage_type = either_t<Error>;

    static constexpr auto error_tag = storage_type::left;

public:
    using value_type = Value;
    using error_type = Error;

    // NOLINTNEXTLINE(google-explicit-constructor)
    constexpr result_t()
        : m_has_value(true)
    {}

    // NOLINTNEXTLINE(google-explicit-constructor)
    constexpr result_t(success_t<value_type> /* item */)
        : m_has_value(true)
    {}

    // NOLINTNEXTLINE(google-explicit-constructor, cppcoreguidelines-rvalue-reference-param-not-moved)
    constexpr result_t(fail_t<error_type>&& item)
        : m_storage(error_tag, std::move(*item))
        , m_has_value(false)
    {}

    constexpr result_t(const result_t&) = delete;
    constexpr result_t(result_t&&) = delete;

    constexpr result_t(result_t&&)
        requires(std::is_trivially_move_constructible_v<Error>)
    = default;

    constexpr ~result_t()
    {
        if (!m_has_value)
        {
            m_storage.destruct(error_tag);
        }
    }

    constexpr ~result_t()
        requires(std::is_trivially_destructible_v<Error>)
    = default;

    result_t& operator=(const result_t&) = delete;
    result_t& operator=(result_t&&) = delete;

    constexpr error_type& error() noexcept
    {
        return m_storage.get(error_tag);
    }

    constexpr const error_type& error() const noexcept
    {
        return m_storage.get(error_tag);
    }

    [[nodiscard]] constexpr bool has_value() const
    {
        return m_has_value;
    }

    explicit constexpr operator bool() const noexcept
    {
        return m_has_value;
    }

private:
    storage_type m_storage;
    bool m_has_value;
};

template <typename T>
success_t(T) -> success_t<T>;

template <typename T>
fail_t(T) -> fail_t<T>;

#endif  // RESULT_HPP
