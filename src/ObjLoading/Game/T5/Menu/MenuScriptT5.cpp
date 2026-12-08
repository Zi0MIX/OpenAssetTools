#include "MenuScriptT5.h"

#include "Utils/Logging/Log.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <limits>

using namespace menu::t5;

namespace
{
    struct Punctuation
    {
        const char* m_value;
        int m_subtype;
    };

    // The game's default punctuation table, longest entries first
    constexpr Punctuation PUNCTUATIONS[]{
        {">>=", 1 },
        {"<<=", 2 },
        {"...", 3 },
        {"##",  4 },
        {"&&",  5 },
        {"||",  6 },
        {">=",  7 },
        {"<=",  8 },
        {"==",  9 },
        {"!=",  10},
        {"*=",  11},
        {"/=",  12},
        {"%=",  13},
        {"+=",  14},
        {"-=",  15},
        {"++",  16},
        {"--",  17},
        {"&=",  18},
        {"|=",  19},
        {"^=",  20},
        {">>",  21},
        {"<<",  22},
        {"->",  23},
        {"::",  24},
        {".*",  25},
        {"*",   26},
        {"/",   27},
        {"%",   28},
        {"+",   29},
        {"-",   30},
        {"=",   31},
        {"&",   32},
        {"|",   33},
        {"^",   34},
        {"~",   35},
        {"!",   36},
        {">",   37},
        {"<",   38},
        {".",   39},
        {",",   40},
        {";",   41},
        {":",   42},
        {"?",   43},
        {"(",   44},
        {")",   45},
        {"{",   46},
        {"}",   47},
        {"[",   48},
        {"]",   49},
        {"\\",  50},
        {"#",   51},
        {"$",   52},
    };

    constexpr bool IsDigit(const char c)
    {
        return c >= '0' && c <= '9';
    }

    constexpr bool IsNameStart(const char c)
    {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
    }

    constexpr bool IsNameChar(const char c)
    {
        return IsNameStart(c) || IsDigit(c);
    }

    // The game reads chars as signed, so bytes outside of ASCII count as white space as well
    constexpr bool IsWhiteSpace(const char c)
    {
        return static_cast<signed char>(c) <= ' ';
    }

    // Evaluates numbers digit by digit like the game's NumberValue does. Floats end up rounded the same way.
    void EvaluateNumber(const std::string& str, const int subtype, std::uint32_t& intValue, double& floatValue)
    {
        intValue = 0u;
        floatValue = 0.0;

        if (subtype & number::FLOAT)
        {
            auto divisor = 0u;
            for (auto i = 0uz; i < str.size(); i++)
            {
                if (str[i] == '.')
                {
                    // The game returns at a second dot, before it sets the integer value
                    if (divisor)
                        return;

                    divisor = 10u;
                    if (++i >= str.size())
                        break;
                }

                if (divisor)
                {
                    floatValue += static_cast<double>(str[i] - '0') / static_cast<double>(divisor);
                    divisor *= 10u;
                }
                else
                    floatValue = floatValue * 10.0 + static_cast<double>(str[i] - '0');
            }

            // Values too large for a 64 bit integer convert to 0x8000000000000000 on x86, of which the low 32 bits are 0
            intValue = floatValue < 9223372036854775808.0 ? static_cast<std::uint32_t>(static_cast<long long>(floatValue)) : 0u;
            return;
        }

        if (subtype & number::DECIMAL)
        {
            for (const auto c : str)
                intValue = intValue * 10u + static_cast<std::uint32_t>(c - '0');
        }
        else if (subtype & number::HEX)
        {
            for (auto i = 2uz; i < str.size(); i++)
            {
                const auto c = str[i];
                intValue *= 16u;
                if (c >= 'a' && c <= 'f')
                    intValue += static_cast<std::uint32_t>(c - 'a' + 10);
                else if (c >= 'A' && c <= 'F')
                    intValue += static_cast<std::uint32_t>(c - 'A' + 10);
                else
                    intValue += static_cast<std::uint32_t>(c - '0');
            }
        }
        else if (subtype & number::OCTAL)
        {
            for (auto i = 1uz; i < str.size(); i++)
                intValue = intValue * 8u + static_cast<std::uint32_t>(str[i] - '0');
        }
        else if (subtype & number::BINARY)
        {
            for (auto i = 2uz; i < str.size(); i++)
                intValue = intValue * 2u + static_cast<std::uint32_t>(str[i] - '0');
        }

        floatValue = static_cast<double>(intValue);
    }

    // The game limits escape values above 255 to 255, values that wrapped around to negative numbers are kept
    char ClampEscapeValue(const std::uint32_t value)
    {
        const auto signedValue = static_cast<int>(value);
        return static_cast<char>(signedValue > 255 ? 255 : signedValue);
    }
} // namespace

namespace menu::t5
{
    float NarrowToFloat(const double value)
    {
        // Values up to half a float step above the largest float still round down to it
        if (std::abs(value) >= static_cast<double>(std::numeric_limits<float>::max()) + std::ldexp(1.0, 103))
            return value > 0.0 ? std::numeric_limits<float>::infinity() : -std::numeric_limits<float>::infinity();

        return static_cast<float>(value);
    }

    std::string RemoveComments(const std::string& text, bool& unclosedBlockComment)
    {
        std::string result;
        result.reserve(text.size());
        unclosedBlockComment = false;

        for (auto pos = 0uz; pos < text.size();)
        {
            const auto c = text[pos];
            if (c == '/' && pos + 1 < text.size() && text[pos + 1] == '/')
            {
                pos = std::min(text.find('\n', pos), text.size());
                continue;
            }

            if (c == '/' && pos + 1 < text.size() && text[pos + 1] == '*')
            {
                while (pos < text.size() && (text[pos] != '*' || pos + 1 >= text.size() || text[pos + 1] != '/'))
                {
                    if (text[pos] == '\n')
                        result += '\n';
                    pos++;
                }

                if (pos < text.size())
                    pos += 2;
                else
                    unclosedBlockComment = true;
                continue;
            }

            result += c;
            pos++;
        }

        return result;
    }
} // namespace menu::t5

MenuScript::MenuScript(std::string fileName, const std::string& text)
    : m_file_name(std::move(fileName)),
      m_original_length(text.size()),
      m_pos(0u),
      m_line(1),
      m_nul_line(0),
      m_error(false)
{
    // The game reads the file as a C string, so it ends at a NUL character
    auto unclosedBlockComment = false;
    const auto nulPos = text.find('\0');
    if (nulPos != std::string::npos)
    {
        m_nul_line = 1 + static_cast<int>(std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(nulPos), '\n'));
        m_buffer = RemoveComments(text.substr(0, nulPos), unclosedBlockComment);
    }
    else
        m_buffer = RemoveComments(text, unclosedBlockComment);
}

char MenuScript::At(const size_t offset) const
{
    return m_pos + offset < m_buffer.size() ? m_buffer[m_pos + offset] : '\0';
}

void MenuScript::Error(const std::string& message)
{
    m_error = true;
    con::error("{}:{}: {}", m_file_name, m_line, message);
}

void MenuScript::Warning(const std::string& message) const
{
    con::warn("{}:{}: {}", m_file_name, m_line, message);
}

bool MenuScript::ReadWhiteSpace()
{
    // Like PS_ReadWhiteSpace. The comments were already removed, but removing them could form new ones.
    while (true)
    {
        while (IsWhiteSpace(At()))
        {
            if (At() == '\0')
                return false;
            if (At() == '\n')
                m_line++;
            m_pos++;
        }

        if (At() != '/')
            return true;

        if (At(1) == '/')
        {
            m_pos++;
            do
            {
                m_pos++;
                if (At() == '\0')
                    return false;
            } while (At() != '\n');

            m_line++;
            m_pos++;
            if (At() == '\0')
                return false;
        }
        else if (At(1) == '*')
        {
            m_pos++;
            do
            {
                m_pos++;
                if (At() == '\0')
                    return false;
                if (At() == '\n')
                    m_line++;
            } while (At() != '*' || At(1) != '/');

            m_pos++;
            if (At() == '\0')
                return false;
            m_pos++;
            if (At() == '\0')
                return false;
        }
        else
            return true;
    }
}

bool MenuScript::ReadEscapeCharacter(char& out)
{
    // Skip the backslash
    m_pos++;
    const auto c = At();
    switch (c)
    {
    case '"':
    case '\'':
    case '?':
    case '\\':
        out = c;
        m_pos++;
        return true;
    case 'a':
        out = '\a';
        m_pos++;
        return true;
    case 'b':
        out = '\b';
        m_pos++;
        return true;
    case 'f':
        out = '\f';
        m_pos++;
        return true;
    case 'n':
        out = '\n';
        m_pos++;
        return true;
    case 'r':
        out = '\r';
        m_pos++;
        return true;
    case 't':
        out = '\t';
        m_pos++;
        return true;
    case 'v':
        out = '\v';
        m_pos++;
        return true;
    case 'x':
    {
        m_pos++;

        // Like the game's int, the value wraps around on overflow. Every letter counts as a digit.
        auto value = 0u;
        while (true)
        {
            const auto h = At();
            if (IsDigit(h))
                value = value * 16u + static_cast<std::uint32_t>(h - '0');
            else if (h >= 'A' && h <= 'Z')
                value = value * 16u + static_cast<std::uint32_t>(h - 'A' + 10);
            else if (h >= 'a' && h <= 'z')
                value = value * 16u + static_cast<std::uint32_t>(h - 'a' + 10);
            else
                break;

            m_pos++;
        }

        if (static_cast<int>(value) > 255)
            Warning("too large value in escape character");
        out = ClampEscapeValue(value);
        return true;
    }
    default:
    {
        // The game reports the error, puts a NUL character into the string and continues with the unknown character
        if (!IsDigit(c))
        {
            Error("unknown escape char");
            return false;
        }

        auto value = 0u;
        while (IsDigit(At()))
        {
            value = value * 10u + static_cast<std::uint32_t>(At() - '0');
            m_pos++;
        }

        if (static_cast<int>(value) > 255)
            Warning("too large value in escape character");
        out = ClampEscapeValue(value);
        return true;
    }
    }
}

bool MenuScript::ReadString(ScriptToken& token, char quote)
{
    if (quote == '"')
        token.m_type = MenuTokenType::STRING;
    else if (quote == '\'')
        token.m_type = MenuTokenType::LITERAL;
    else
    {
        // Hash strings are written as #"..."
        token.m_type = MenuTokenType::HASH;
        m_pos++;
        quote = '"';
    }

    // Hash strings are delimited by 0xFF so the expression parser can tell them apart
    const auto delimiter = token.m_type == MenuTokenType::HASH ? '\xFF' : quote;
    token.m_string.push_back(delimiter);
    m_pos++;

    while (true)
    {
        while (true)
        {
            if (token.m_string.size() >= MAX_TOKEN - 2u)
            {
                Error(std::format("string longer than MAX_TOKEN = {}", MAX_TOKEN));
                return false;
            }

            const auto c = At();
            if (c == '\\')
            {
                char escaped;
                if (!ReadEscapeCharacter(escaped))
                    return false;
                token.m_string.push_back(escaped);
                continue;
            }

            if (c == quote)
                break;

            if (c == '\0')
            {
                Error("missing trailing quote");
                return false;
            }

            if (c == '\n')
            {
                Error(std::format("newline inside string {}", token.m_string));
                return false;
            }

            token.m_string.push_back(c);
            m_pos++;
        }

        // Skip the closing quote
        m_pos++;

        // Strings that only white space separates from the next one with the same quote are concatenated
        const auto posAfterString = m_pos;
        const auto lineAfterString = m_line;
        if (!ReadWhiteSpace() || At() != quote)
        {
            m_pos = posAfterString;
            m_line = lineAfterString;
            break;
        }

        m_pos++;
    }

    token.m_string.push_back(delimiter);
    token.m_subtype = static_cast<int>(token.m_string.size());

    // The game's tokens are C strings: an escaped NUL character ends the string there, without its closing quote
    if (const auto nul = token.m_string.find('\0'); nul != std::string::npos)
    {
        // Only the opening quote would be left. Removing the quotes or joining such a string accesses the character
        // before the string in the game (StripDoubleQuotes, PC_ReadToken, PC_MergeTokens).
        if (nul == 1u && token.m_type == MenuTokenType::STRING)
        {
            Error("string starts with an escaped NUL character, the game accesses memory before the string then");
            return false;
        }

        token.m_string.resize(nul);
    }

    return true;
}

bool MenuScript::ReadNumber(ScriptToken& token)
{
    token.m_type = MenuTokenType::NUMBER;

    const auto first = At();
    const auto second = At(1);
    if (first == '0' && (second == 'x' || second == 'X'))
    {
        token.m_string.push_back(first);
        token.m_string.push_back(second);
        m_pos += 2;

        // The game only accepts upper case "A" as hex digit
        for (auto c = At(); IsDigit(c) || (c >= 'a' && c <= 'f') || c == 'A'; c = At())
        {
            token.m_string.push_back(c);
            m_pos++;
        }
        token.m_subtype |= number::HEX;
    }
    else if (first == '0' && (second == 'b' || second == 'B'))
    {
        token.m_string.push_back(first);
        token.m_string.push_back(second);
        m_pos += 2;

        for (auto c = At(); c == '0' || c == '1'; c = At())
        {
            token.m_string.push_back(c);
            m_pos++;
        }
        token.m_subtype |= number::BINARY;
    }
    else
    {
        auto octal = first == '0';
        auto dot = false;
        while (true)
        {
            const auto c = At();
            if (c == '.')
                dot = true;
            else if (c == '8' || c == '9')
                octal = false;
            else if (!IsDigit(c))
                break;

            token.m_string.push_back(c);
            m_pos++;
        }

        token.m_subtype |= octal ? number::OCTAL : number::DECIMAL;
        if (dot)
        {
            token.m_subtype |= number::FLOAT;

            // NumberValue skips the dot and reads the NUL character after it as a digit, so "1." becomes 1 - 4.8 = -3.8
            if (token.m_string.find('.') == token.m_string.size() - 1u)
            {
                Error(std::format("number {} ends with a dot, which the game reads as {} - 4.8. Write {}0 instead",
                                  token.m_string,
                                  token.m_string.substr(0, token.m_string.size() - 1u),
                                  token.m_string));
                return false;
            }
        }
    }

    // Like PS_ReadNumber, which fails when a decimal number reaches MAX_TOKEN - 1 characters and other numbers MAX_TOKEN
    if (token.m_string.size() >= ((token.m_subtype & (number::HEX | number::BINARY)) ? MAX_TOKEN : MAX_TOKEN - 1u))
    {
        Error(std::format("number longer than MAX_TOKEN = {}", MAX_TOKEN));
        return false;
    }

    // Integer suffixes are consumed but not part of the token
    for (auto i = 0; i < 2; i++)
    {
        const auto c = At();
        if ((c == 'l' || c == 'L') && !(token.m_subtype & number::LONG))
        {
            m_pos++;
            token.m_subtype |= number::LONG;
        }
        else if ((c == 'u' || c == 'U') && !(token.m_subtype & (number::UNSIGNED | number::FLOAT)))
        {
            m_pos++;
            token.m_subtype |= number::UNSIGNED;
        }
    }

    EvaluateNumber(token.m_string, token.m_subtype, token.m_int_value, token.m_float_value);
    if (!(token.m_subtype & number::FLOAT))
        token.m_subtype |= number::INTEGER;

    return true;
}

bool MenuScript::ReadName(ScriptToken& token)
{
    token.m_type = MenuTokenType::NAME;
    do
    {
        token.m_string.push_back(At());
        m_pos++;
    } while (IsNameChar(At()));

    if (token.m_string.size() >= MAX_TOKEN)
    {
        Error(std::format("name longer than MAX_TOKEN = {}", MAX_TOKEN));
        return false;
    }

    token.m_subtype = static_cast<int>(token.m_string.size());
    return true;
}

bool MenuScript::ReadPunctuation(ScriptToken& token)
{
    for (const auto& punctuation : PUNCTUATIONS)
    {
        const auto len = std::strlen(punctuation.m_value);
        if (m_buffer.compare(m_pos, len, punctuation.m_value) == 0)
        {
            token.m_type = MenuTokenType::PUNCTUATION;
            token.m_subtype = punctuation.m_subtype;
            token.m_string = punctuation.m_value;
            m_pos += len;
            return true;
        }
    }

    return false;
}

bool MenuScript::ReadToken(ScriptToken& token)
{
    token = ScriptToken();
    if (m_error)
        return false;

    const auto lastLine = m_line;
    const auto whiteSpaceStart = m_pos;
    if (!ReadWhiteSpace())
    {
        if (m_nul_line > 0)
        {
            m_line = m_nul_line;
            Error("unexpected NUL character, the game stops reading the file here");
        }
        return false;
    }

    token.m_white_space_before = m_pos > whiteSpaceStart;
    token.m_line = m_line;
    token.m_lines_crossed = m_line - lastLine;

    const auto c = At();
    const auto next = At(1);
    if (c == '"' || c == '\'' || (c == '#' && next == '"'))
        return ReadString(token, c);

    if (IsDigit(c) || (c == '.' && IsDigit(next)))
        return ReadNumber(token);

    if (IsNameStart(c))
        return ReadName(token);

    if (ReadPunctuation(token))
        return true;

    Error("can't read token");
    return false;
}

bool MenuScript::EndOfScript() const
{
    return m_pos >= m_original_length;
}

bool MenuScript::HasError() const
{
    return m_error;
}

const std::string& MenuScript::GetFileName() const
{
    return m_file_name;
}

int MenuScript::GetLine() const
{
    return m_line;
}
