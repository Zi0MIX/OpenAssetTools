#include "MenuTokenizerT5.h"

#include "Utils/Logging/Log.h"
#include "Utils/StringUtils.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <format>

using namespace menu::t5;

namespace
{
    struct Punctuation
    {
        const char* m_value;
        int m_subtype;
    };

    // The precompiler's default punctuation table, longest entries first.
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

    // Number subtype flags of the precompiler
    constexpr int NUMBER_DECIMAL = 0x8;
    constexpr int NUMBER_HEX = 0x100;
    constexpr int NUMBER_OCTAL = 0x200;
    constexpr int NUMBER_BINARY = 0x400;
    constexpr int NUMBER_FLOAT = 0x800;
    constexpr int NUMBER_INTEGER = 0x1000;
    constexpr int NUMBER_LONG = 0x2000;
    constexpr int NUMBER_UNSIGNED = 0x4000;

    // The size of the token buffer of the games' script parser, including the terminating NUL
    constexpr size_t MAX_TOKEN = 1024u;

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

    // The engine reads chars as signed, so bytes outside of ASCII count as white space as well
    constexpr bool IsWhiteSpace(const char c)
    {
        return static_cast<signed char>(c) <= ' ';
    }

    // Evaluates numbers digit by digit like the precompiler does. Floats end up rounded the same way.
    void EvaluateNumber(const std::string& str, const int subtype, int& intValue, float& floatValue)
    {
        unsigned value = 0u;
        double floatingValue = 0.0;

        if (subtype & NUMBER_FLOAT)
        {
            unsigned divisor = 0u;
            for (auto i = 0uz; i < str.size(); i++)
            {
                if (str[i] == '.')
                {
                    if (divisor)
                        break;

                    divisor = 10u;
                    if (++i >= str.size())
                        break;
                }

                if (divisor)
                {
                    floatingValue += static_cast<double>(str[i] - '0') / static_cast<double>(divisor);
                    divisor *= 10u;
                }
                else
                    floatingValue = floatingValue * 10.0 + static_cast<double>(str[i] - '0');
            }

            // Values too large for a 64 bit integer convert to 0x8000000000000000 on x86, of which the low 32 bits are 0
            value = floatingValue < 9223372036854775808.0 ? static_cast<unsigned>(static_cast<long long>(floatingValue)) : 0u;
        }
        else
        {
            if (subtype & NUMBER_DECIMAL)
            {
                for (const auto c : str)
                    value = value * 10u + static_cast<unsigned>(c - '0');
            }
            else if (subtype & NUMBER_HEX)
            {
                for (auto i = 2uz; i < str.size(); i++)
                {
                    const auto c = str[i];
                    value *= 16u;
                    if (c >= 'a' && c <= 'f')
                        value += static_cast<unsigned>(c - 'a' + 10);
                    else if (c >= 'A' && c <= 'F')
                        value += static_cast<unsigned>(c - 'A' + 10);
                    else
                        value += static_cast<unsigned>(c - '0');
                }
            }
            else if (subtype & NUMBER_OCTAL)
            {
                for (auto i = 1uz; i < str.size(); i++)
                    value = value * 8u + static_cast<unsigned>(str[i] - '0');
            }
            else if (subtype & NUMBER_BINARY)
            {
                for (auto i = 2uz; i < str.size(); i++)
                    value = value * 2u + static_cast<unsigned>(str[i] - '0');
            }

            floatingValue = static_cast<double>(value);
        }

        intValue = static_cast<int>(value);
        floatValue = static_cast<float>(floatingValue);
    }
} // namespace

bool MenuToken::Is(const char* str) const
{
    return m_string == str;
}

bool MenuToken::IsCaseInsensitive(const char* str) const
{
    return utils::StringEqualsIgnoreCase(m_string, str);
}

MenuTokenizer::MenuTokenizer(IParserLineStream& stream)
    : m_position{.m_line_index = 0, .m_column = 0},
      m_token_available(false),
      m_has_last_token(false),
      m_error(false)
{
    while (!stream.Eof())
    {
        auto line = stream.NextLine();
        if (line.IsEof())
            break;

        m_lines.emplace_back(std::move(line));
    }
}

char MenuTokenizer::CharAt(const Position& position) const
{
    if (position.m_line_index >= m_lines.size())
        return '\0';

    const auto& line = m_lines[position.m_line_index].m_line;
    if (position.m_column < line.size())
        return line[position.m_column];

    // The line stream drops line breaks, the lexer has to see them
    return '\n';
}

char MenuTokenizer::PeekChar(const size_t offset) const
{
    auto position = m_position;
    for (auto i = 0uz; i < offset; i++)
    {
        if (position.m_line_index >= m_lines.size())
            return '\0';

        if (position.m_column >= m_lines[position.m_line_index].m_line.size())
        {
            position.m_line_index++;
            position.m_column = 0;
        }
        else
            position.m_column++;
    }

    return CharAt(position);
}

void MenuTokenizer::Advance(const size_t count)
{
    for (auto i = 0uz; i < count; i++)
    {
        if (m_position.m_line_index >= m_lines.size())
            return;

        if (m_position.m_column >= m_lines[m_position.m_line_index].m_line.size())
        {
            m_position.m_line_index++;
            m_position.m_column = 0;
        }
        else
            m_position.m_column++;
    }
}

bool MenuTokenizer::SkipWhiteSpace(int& linesCrossed)
{
    linesCrossed = 0;
    while (true)
    {
        const auto c = PeekChar();
        if (c == '\0')
        {
            // The engine reads the file as a C string, so it would silently stop here
            if (m_position.m_line_index < m_lines.size())
                ReportError("unexpected NUL character, the game stops reading the file here");
            return false;
        }

        if (!IsWhiteSpace(c))
            return true;

        if (c == '\n')
            linesCrossed++;

        Advance();
    }
}

void MenuTokenizer::ReportError(const std::string& message)
{
    m_error = true;
    con::error("{}:{}: {}", GetFileName(), GetLine(), message);
}

namespace
{
    // The engine limits escape values above 255 to 255, values that wrapped around to negative numbers are kept
    char ClampEscapeValue(const unsigned value)
    {
        const auto signedValue = static_cast<int>(value);
        return static_cast<char>(signedValue > 255 ? 255 : signedValue);
    }
} // namespace

bool MenuTokenizer::ReadEscapeCharacter(char& out)
{
    // Skip the backslash
    Advance();
    const auto c = PeekChar();
    switch (c)
    {
    case '"':
    case '\'':
    case '?':
    case '\\':
        out = c;
        Advance();
        return true;
    case 'a':
        out = '\a';
        Advance();
        return true;
    case 'b':
        out = '\b';
        Advance();
        return true;
    case 'f':
        out = '\f';
        Advance();
        return true;
    case 'n':
        out = '\n';
        Advance();
        return true;
    case 'r':
        out = '\r';
        Advance();
        return true;
    case 't':
        out = '\t';
        Advance();
        return true;
    case 'v':
        out = '\v';
        Advance();
        return true;
    case 'x':
    {
        Advance();

        // Like the engine's int, the value wraps around on overflow
        auto value = 0u;
        while (true)
        {
            const auto h = PeekChar();
            if (IsDigit(h))
                value = value * 16u + static_cast<unsigned>(h - '0');
            else if (h >= 'A' && h <= 'Z')
                value = value * 16u + static_cast<unsigned>(h - 'A' + 10);
            else if (h >= 'a' && h <= 'z')
                value = value * 16u + static_cast<unsigned>(h - 'a' + 10);
            else
                break;

            Advance();
        }

        out = ClampEscapeValue(value);
        return true;
    }
    default:
    {
        if (!IsDigit(c))
        {
            ReportError("unknown escape char");
            return false;
        }

        // Like the engine's int, the value wraps around on overflow
        auto value = 0u;
        while (IsDigit(PeekChar()))
        {
            value = value * 10u + static_cast<unsigned>(PeekChar() - '0');
            Advance();
        }

        out = ClampEscapeValue(value);
        return true;
    }
    }
}

bool MenuTokenizer::ReadString(MenuToken& token, char quote)
{
    if (quote == '"')
        token.m_type = MenuTokenType::STRING;
    else if (quote == '\'')
        token.m_type = MenuTokenType::LITERAL;
    else
    {
        // Hash strings are written as #"..."
        token.m_type = MenuTokenType::HASH;
        Advance();
        quote = '"';
    }

    // Hash strings are delimited by 0xFF so the expression parser can tell them apart
    const auto delimiter = token.m_type == MenuTokenType::HASH ? '\xFF' : quote;
    token.m_string.push_back(delimiter);
    Advance();

    while (true)
    {
        // Like PS_ReadString, which keeps the opening quote in a token of MAX_TOKEN (1024) characters
        if (token.m_string.size() >= MAX_TOKEN - 2u)
        {
            ReportError(std::format("string longer than MAX_TOKEN = {}", MAX_TOKEN));
            return false;
        }

        const auto c = PeekChar();
        if (c == '\\')
        {
            char escaped;
            if (!ReadEscapeCharacter(escaped))
                return false;
            token.m_string.push_back(escaped);
            continue;
        }

        if (c == quote)
        {
            Advance();

            // Directly following strings with the same quote are concatenated
            const auto positionAfterString = m_position;
            int linesCrossed;
            if (SkipWhiteSpace(linesCrossed) && PeekChar() == quote)
            {
                Advance();
                continue;
            }

            m_position = positionAfterString;
            break;
        }

        if (c == '\0')
        {
            ReportError("missing trailing quote");
            return false;
        }

        if (c == '\n')
        {
            ReportError(std::format("newline inside string {}", token.m_string));
            return false;
        }

        token.m_string.push_back(c);
        Advance();
    }

    token.m_string.push_back(delimiter);
    token.m_subtype = static_cast<int>(token.m_string.size());
    return true;
}

bool MenuTokenizer::ReadNumber(MenuToken& token)
{
    token.m_type = MenuTokenType::NUMBER;

    const auto first = PeekChar();
    const auto second = PeekChar(1);
    if (first == '0' && (second == 'x' || second == 'X'))
    {
        token.m_string.push_back(first);
        token.m_string.push_back(second);
        Advance(2);

        // The engine only accepts upper case "A" as hex digit, keep it that way
        for (auto c = PeekChar(); IsDigit(c) || (c >= 'a' && c <= 'f') || c == 'A'; c = PeekChar())
        {
            token.m_string.push_back(c);
            Advance();
        }
        token.m_subtype |= NUMBER_HEX;
    }
    else if (first == '0' && (second == 'b' || second == 'B'))
    {
        token.m_string.push_back(first);
        token.m_string.push_back(second);
        Advance(2);

        for (auto c = PeekChar(); c == '0' || c == '1'; c = PeekChar())
        {
            token.m_string.push_back(c);
            Advance();
        }
        token.m_subtype |= NUMBER_BINARY;
    }
    else
    {
        auto octal = first == '0';
        auto dot = false;
        while (true)
        {
            const auto c = PeekChar();
            if (c == '.')
                dot = true;
            else if (c == '8' || c == '9')
                octal = false;
            else if (!IsDigit(c))
                break;

            token.m_string.push_back(c);
            Advance();
        }

        token.m_subtype |= octal ? NUMBER_OCTAL : NUMBER_DECIMAL;
        if (dot)
            token.m_subtype |= NUMBER_FLOAT;
    }

    // Integer suffixes are consumed but not part of the token
    for (auto i = 0; i < 2; i++)
    {
        const auto c = PeekChar();
        if ((c == 'l' || c == 'L') && !(token.m_subtype & NUMBER_LONG))
        {
            Advance();
            token.m_subtype |= NUMBER_LONG;
        }
        else if ((c == 'u' || c == 'U') && !(token.m_subtype & (NUMBER_UNSIGNED | NUMBER_FLOAT)))
        {
            Advance();
            token.m_subtype |= NUMBER_UNSIGNED;
        }
    }

    // Like PS_ReadNumber, which fails before a decimal number reaches MAX_TOKEN - 1 characters and other numbers MAX_TOKEN
    if (token.m_string.size() >= ((token.m_subtype & (NUMBER_HEX | NUMBER_BINARY)) ? MAX_TOKEN : MAX_TOKEN - 1u))
    {
        ReportError(std::format("number longer than MAX_TOKEN = {}", MAX_TOKEN));
        return false;
    }

    EvaluateNumber(token.m_string, token.m_subtype, token.m_int_value, token.m_float_value);
    if (!(token.m_subtype & NUMBER_FLOAT))
        token.m_subtype |= NUMBER_INTEGER;

    return true;
}

bool MenuTokenizer::ReadName(MenuToken& token)
{
    token.m_type = MenuTokenType::NAME;
    do
    {
        token.m_string.push_back(PeekChar());
        Advance();
    } while (IsNameChar(PeekChar()));

    // Like PS_ReadName
    if (token.m_string.size() >= MAX_TOKEN)
    {
        ReportError(std::format("name longer than MAX_TOKEN = {}", MAX_TOKEN));
        return false;
    }

    token.m_subtype = static_cast<int>(token.m_string.size());
    return true;
}

bool MenuTokenizer::ReadPunctuation(MenuToken& token)
{
    for (const auto& punctuation : PUNCTUATIONS)
    {
        const auto len = std::strlen(punctuation.m_value);

        auto matches = true;
        for (auto i = 0uz; i < len; i++)
        {
            if (PeekChar(i) != punctuation.m_value[i])
            {
                matches = false;
                break;
            }
        }

        if (matches)
        {
            token.m_type = MenuTokenType::PUNCTUATION;
            token.m_subtype = punctuation.m_subtype;
            token.m_string = punctuation.m_value;
            Advance(len);
            return true;
        }
    }

    return false;
}

bool MenuTokenizer::ReadRawToken(MenuToken& token)
{
    token = MenuToken();

    int linesCrossed;
    if (!SkipWhiteSpace(linesCrossed))
        return false;

    token.m_lines_crossed = linesCrossed;
    token.m_line = GetLine();
    if (m_position.m_line_index < m_lines.size())
        token.m_file_name = m_lines[m_position.m_line_index].m_filename;

    const auto c = PeekChar();
    const auto next = PeekChar(1);
    if (c == '"' || c == '\'' || (c == '#' && next == '"'))
        return ReadString(token, c);

    if (IsDigit(c) || (c == '.' && IsDigit(next)))
        return ReadNumber(token);

    if (IsNameStart(c))
        return ReadName(token);

    if (ReadPunctuation(token))
        return true;

    ReportError(std::format("can't read token '{}'", c));
    return false;
}

bool MenuTokenizer::ReadToken(MenuToken& token)
{
    if (m_token_available)
    {
        m_token_available = false;
        token = m_last_token;
        return true;
    }

    if (m_error || !ReadRawToken(token))
        return false;

    // Like the precompiler, "#" starts a directive wherever it appears. The preprocessor handles directives at the start of a line,
    // so one left here comes from a macro expansion and cannot be run
    if (token.m_type == MenuTokenType::PUNCTUATION && token.m_string[0] == '#')
    {
        ReportError("a precompiler directive inside of a macro expansion is not supported");
        return false;
    }

    // Like the precompiler, "$" starts a directive. Its only directives "$evalint(...)" and "$evalfloat(...)" are not used by any menu.
    if (token.m_type == MenuTokenType::PUNCTUATION && token.m_string[0] == '$')
    {
        MenuToken name;
        if (!ReadRawToken(name))
            ReportError("found $ without name");
        else if (name.m_lines_crossed > 0)
            ReportError("found $ at end of line");
        else if (name.m_type == MenuTokenType::NAME && (name.m_string == "evalint" || name.m_string == "evalfloat"))
            ReportError(std::format("the precompiler directive ${} is not supported", name.m_string));
        else
            ReportError(std::format("unknown precompiler directive {}", name.m_string));

        return false;
    }

    m_has_last_token = true;

    // Callers get strings without their double quotes
    if (token.m_type == MenuTokenType::STRING && token.m_string.size() >= 2)
        token.m_string = token.m_string.substr(1, token.m_string.size() - 2);

    m_last_token = token;
    return true;
}

void MenuTokenizer::UnreadToken()
{
    if (m_has_last_token)
        m_token_available = true;
}

bool MenuTokenizer::HasError() const
{
    return m_error;
}

const std::string& MenuTokenizer::GetFileName() const
{
    static const std::string EMPTY;

    const auto lineIndex = std::min(m_position.m_line_index, m_lines.empty() ? 0uz : m_lines.size() - 1);
    if (lineIndex < m_lines.size() && m_lines[lineIndex].m_filename)
        return *m_lines[lineIndex].m_filename;

    return EMPTY;
}

int MenuTokenizer::GetLine() const
{
    if (m_lines.empty())
        return 0;

    const auto lineIndex = std::min(m_position.m_line_index, m_lines.size() - 1);
    return m_lines[lineIndex].m_line_number;
}
