#ifndef CLI_HPP
#define CLI_HPP

/*****************************************************************************/
/*** HEADER INCLUDES *********************************************************/

#include <fmt/format.h>
#include <replxx.hxx>

#include <optional>
#include <string>
#include <string_view>

/*****************************************************************************/
/*** CLASSES *****************************************************************/

class cli
{
public:
    static void println(std::string_view message)
    {
        auto& self = instance();

        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg)
        self.m_terminal.print("%.*s\n", static_cast<int>(message.size()), message.data());
    }

    template <typename... T>
    static void println(fmt::format_string<T...> fmt, T&&... args)
    {
        println(fmt::format(fmt, std::forward<T>(args)...));
    }

    static std::optional<std::string> input()
    {
        auto& self = instance();
        const auto* prompt = self.m_terminal.input("> ");

        if (!prompt)
        {
            return std::nullopt;
        }

        self.m_terminal.history_add(prompt);
        return prompt;
    }

    static void save(const std::string& file)
    {
        auto& self = instance();
        self.m_terminal.history_save(file);
    }

    static void load(const std::string& file)
    {
        auto& self = instance();
        self.m_terminal.history_load(file);
    }

private:
    cli() = default;

    static cli& instance()
    {
        static cli instance{};
        return instance;
    }

    replxx::Replxx m_terminal;
};

#endif  // CLI_HPP
