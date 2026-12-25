#ifndef INI_PARSER_HPP
#define INI_PARSER_HPP

/*****************************************************************************/
/*** HEADER INCLUDES *********************************************************/

#include "utils.hpp"

#include <charconv>
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>

#if defined(__GNUC__) || defined(__clang__)
    #include <cxxabi.h>
    #include <memory>
#endif

/*****************************************************************************/
/*** CLASSES *****************************************************************/

namespace ini_parser
{
    namespace detail
    {
        [[nodiscard]] inline std::string_view trim(std::string_view text) noexcept
        {
            constexpr std::string_view whitespace = " \t\r\n\f\v";

            const auto begin = text.find_first_not_of(whitespace);
            const auto end = text.find_last_not_of(whitespace);

            if (begin == std::string_view::npos)
            {
                return {};
            }

            return text.substr(begin, end - begin + 1);
        }

        [[nodiscard]] inline std::string_view strip_comment(std::string_view text) noexcept
        {
            for (std::size_t i = 0; i < text.size(); i++)
            {
                auto is_marker = text[i] == '#' || text[i] == ';';

                if (is_marker && (i == 0 || text[i - 1] == ' ' || text[i - 1] == '\t'))
                {
                    return text.substr(0, i);
                }
            }

            return text;
        }

        inline std::string demangle(const char* name)
        {
#if defined(__GNUC__) || defined(__clang__)
            int status = 0;

            auto deleter = [](char* pointer) {
                std::free(pointer);  // NOLINT(cppcoreguidelines-no-malloc, cppcoreguidelines-owning-memory)
            };

            std::unique_ptr<char, decltype(deleter)> result{abi::__cxa_demangle(name, nullptr, nullptr, &status)};
            return (status == 0) ? result.get() : name;
#else
            return name;
#endif
        }

        template <typename T>
        T convert(const std::string& input)
        {
            T value{};
            bool converted = false;

            if constexpr (std::is_integral_v<T> && !std::is_same_v<T, bool> && std::is_same_v<T, char>)
            {
                auto text = trim(input);

                const auto* end = text.data() + text.size();  // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
                auto [last, error] = std::from_chars(text.data(), end, value);

                converted = (error == std::errc{} && last == end);
            }
            else
            {
                std::istringstream iss(input);
                iss.imbue(std::locale::classic());

                converted = ((iss >> std::boolalpha >> value) && (iss >> std::ws).eof());
            }

            if (!converted)
            {
                panic("error: invalid conversion from '{}' to '{}'", input, demangle(typeid(T).name()));
            }

            return value;
        }

        template <>
        inline std::string convert<std::string>(const std::string& input)
        {
            return input;
        }
    }  // namespace detail

    template <typename T>
    struct converter_t
    {
        static T from(const std::vector<std::string>& input)
        {
            return detail::convert<T>(input.back());
        }
    };

    template <typename T>
    struct converter_t<std::vector<T>>
    {
        static std::vector<T> from(const std::vector<std::string>& input)
        {
            std::vector<T> result;

            for (const auto& entry : input)
            {
                std::istringstream iss(entry);
                std::string item;

                while (std::getline(iss, item, ','))
                {
                    result.emplace_back(detail::convert<T>(std::string(detail::trim(item))));
                }
            }

            return result;
        }
    };

    class result_t
    {
    public:
        static result_t from_string(const std::string& content)
        {
            std::istringstream iss(content);
            return from_stream(iss);
        }

        static result_t from_stream(std::istream& stream)
        {
            std::size_t line = 0;
            std::string section;

            result_t result{};

            for (std::string input; std::getline(stream, input);)
            {
                line += 1;
                std::string_view text = input;

                if (line == 1 && text.starts_with("\xEF\xBB\xBF"))
                {
                    text.remove_prefix(3);
                }

                if (text = detail::trim(detail::strip_comment(text)); text.empty())
                {
                    continue;
                }

                if (text.front() == '[')
                {
                    if (text.back() != ']')
                    {
                        panic("error: invalid section form at line {}", line);
                    }

                    section = std::string(detail::trim(text.substr(1, text.size() - 2)));
                    result.m_data.try_emplace(section);

                    continue;
                }

                auto equals = text.find('=');

                if (equals == std::string_view::npos)
                {
                    panic("error: invalid key-value form at line {}", line);
                }

                auto key = std::string(detail::trim(text.substr(0, equals)));
                auto value = std::string(detail::trim(text.substr(equals + 1)));

                if (key.empty())
                {
                    panic("error: empty key at line {}", line);
                }

                result.m_data[section][key].emplace_back(std::move(value));
            }

            if (stream.bad())
            {
                panic("error: read failure after line {}", line);
            }

            return result;
        }

        static result_t from_file(const char* path)
        {
            std::ifstream file(path);

            if (!file.is_open())
            {
                panic("error: file '{}' cannot be opened", path);
            }

            return from_stream(file);
        }

        static result_t from_file(const std::string& path)
        {
            return from_file(path.data());
        }

        static result_t from_file(std::string_view path)
        {
            return from_file(path.data());
        }

        [[nodiscard]] bool has(const std::string& section) const
        {
            return m_data.contains(section);
        }

        [[nodiscard]] bool has(const std::string& section, const std::string& key) const
        {
            return find(section, key) != nullptr;
        }

        template <typename T>
        [[nodiscard]] T get(const std::string& section, const std::string& key) const
        {
            return converter_t<T>::from(raw(section, key));
        }

        template <typename T>
        [[nodiscard]] T get(const std::string& section, const std::string& key, const T& fallback) const
        {
            const auto* values = find(section, key);
            return values ? converter_t<T>::from(*values) : fallback;
        }

    private:
        [[nodiscard]] const std::vector<std::string>* find(const std::string& section, const std::string& key) const
        {
            const auto keys = m_data.find(section);

            if (keys == m_data.end())
            {
                return nullptr;
            }

            const auto values = keys->second.find(key);
            return values != keys->second.end() ? &values->second : nullptr;
        }

        [[nodiscard]] const std::vector<std::string>& raw(const std::string& section, const std::string& key) const
        {
            const auto* values = find(section, key);

            if (values)
            {
                panic("error: missing key '{}' in section '{}'", key, section);
            }

            return *values;
        }

        std::map<std::string, std::map<std::string, std::vector<std::string>>> m_data;
    };
}  // namespace ini_parser

#endif  // INI_PARSER_HPP
