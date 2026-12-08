#include "DefinesStreamProxy.h"

#include "ParserSingleInputStream.h"
#include "Parsing/ParsingException.h"
#include "Parsing/Simple/Expression/ISimpleExpression.h"
#include "Parsing/Simple/Expression/SimpleExpressionMatchers.h"
#include "Parsing/Simple/SimpleExpressionInterpreter.h"
#include "Utils/Logging/Log.h"
#include "Utils/StringUtils.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <regex>
#include <sstream>
#include <utility>

namespace
{
    constexpr auto DEFINE_DIRECTIVE = "define";
    constexpr auto UNDEF_DIRECTIVE = "undef";
    constexpr auto IF_DIRECTIVE = "if";
    constexpr auto ELIF_DIRECTIVE = "elif";
    constexpr auto IFDEF_DIRECTIVE = "ifdef";
    constexpr auto IFNDEF_DIRECTIVE = "ifndef";
    constexpr auto ELSE_DIRECTIVE = "else";
    constexpr auto ENDIF_DIRECTIVE = "endif";
    constexpr auto DEFINED_KEYWORD = "defined";

    bool IsStringizeParameterForwardLookup(const std::string& value, const size_t pos)
    {
        return pos + 1 < value.size() && (isalpha(static_cast<unsigned char>(value[pos + 1])) || value[pos + 1] == '_');
    }

    bool IsTokenPastingOperatorForwardLookup(const std::string& value, const size_t pos)
    {
        return pos + 1 < value.size() && value[pos + 1] == '#';
    }

    bool IsNumberStart(const std::string& value, const size_t pos)
    {
        return isdigit(static_cast<unsigned char>(value[pos]))
               || (value[pos] == '.' && pos + 1 < value.size() && isdigit(static_cast<unsigned char>(value[pos + 1])));
    }

    // Returns the end of the number that starts at the given position, so names are not looked for inside of numbers like "0x10".
    size_t SkipNumber(const std::string& value, size_t pos, const bool gamePrecompilerSemantics)
    {
        const auto size = value.size();
        if (!gamePrecompilerSemantics)
        {
            // A preprocessing number of C
            for (pos++; pos < size; pos++)
            {
                const auto c = value[pos];
                const auto prev = value[pos - 1];
                if (!isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '.'
                    && !((c == '+' || c == '-') && (prev == 'e' || prev == 'E' || prev == 'p' || prev == 'P')))
                {
                    break;
                }
            }

            return pos;
        }

        // Like the games' PS_ReadNumber, which ends hexadecimal numbers at upper case letters other than "A"
        auto isFloat = false;
        if (value[pos] == '0' && pos + 1 < size && (value[pos + 1] == 'x' || value[pos + 1] == 'X'))
        {
            for (pos += 2; pos < size && (isdigit(static_cast<unsigned char>(value[pos])) || (value[pos] >= 'a' && value[pos] <= 'f') || value[pos] == 'A');
                 pos++)
                ;
        }
        else if (value[pos] == '0' && pos + 1 < size && (value[pos + 1] == 'b' || value[pos + 1] == 'B'))
        {
            for (pos += 2; pos < size && (value[pos] == '0' || value[pos] == '1'); pos++)
                ;
        }
        else
        {
            for (; pos < size && (isdigit(static_cast<unsigned char>(value[pos])) || value[pos] == '.'); pos++)
                isFloat = isFloat || value[pos] == '.';
        }

        // Up to one long and one unsigned suffix, floats cannot be unsigned
        auto isLong = false;
        auto isUnsigned = false;
        for (auto i = 0; i < 2 && pos < size; i++)
        {
            const auto c = value[pos];
            if ((c == 'l' || c == 'L') && !isLong)
            {
                isLong = true;
                pos++;
            }
            else if ((c == 'u' || c == 'U') && !isUnsigned && !isFloat)
            {
                isUnsigned = true;
                pos++;
            }
        }

        return pos;
    }

    // The integer value of a number token like the games' PS_ReadNumber computes it: floats are truncated and suffixes are ignored
    int32_t GameIntegerValueOfNumber(const std::string& number)
    {
        uint64_t value = 0;
        if (number.size() > 1 && number[0] == '0' && (number[1] == 'x' || number[1] == 'X'))
        {
            for (auto i = 2uz; i < number.size(); i++)
            {
                const auto c = number[i];
                if (isdigit(static_cast<unsigned char>(c)))
                    value = (value << 4) + static_cast<uint64_t>(c - '0');
                else if (c >= 'a' && c <= 'f')
                    value = (value << 4) + static_cast<uint64_t>(c - 'a' + 10);
                else if (c == 'A')
                    value = (value << 4) + 10u;
                else
                    break;
            }
        }
        else if (number.size() > 1 && number[0] == '0' && (number[1] == 'b' || number[1] == 'B'))
        {
            for (auto i = 2uz; i < number.size() && (number[i] == '0' || number[i] == '1'); i++)
                value = (value << 1) + static_cast<uint64_t>(number[i] - '0');
        }
        else if (number.find('.') != std::string::npos)
        {
            value = static_cast<uint64_t>(std::strtod(number.c_str(), nullptr));
        }
        else
        {
            for (auto i = 0uz; i < number.size() && isdigit(static_cast<unsigned char>(number[i])); i++)
                value = value * 10u + static_cast<uint64_t>(number[i] - '0');
        }

        return static_cast<int32_t>(static_cast<uint32_t>(value));
    }

    // Like PC_EvaluateTokens, "defined" may be followed by the name without parentheses
    void AddParenthesesToGameDefinedExpressions(std::string& value)
    {
        std::string result;
        result.reserve(value.size());

        char quote = 0;
        auto escape = false;
        for (auto i = 0uz; i < value.size();)
        {
            const auto c = value[i];
            if (quote)
            {
                if (escape)
                    escape = false;
                else if (c == '\\')
                    escape = true;
                else if (c == quote)
                    quote = 0;
                result += c;
                i++;
            }
            else if (c == '"' || c == '\'')
            {
                quote = c;
                result += c;
                i++;
            }
            else if (IsNumberStart(value, i))
            {
                const auto end = SkipNumber(value, i, true);
                result.append(value, i, end - i);
                i = end;
            }
            else if (isalpha(static_cast<unsigned char>(c)) || c == '_')
            {
                const auto start = i;
                while (i < value.size() && (isalnum(static_cast<unsigned char>(value[i])) || value[i] == '_'))
                    i++;
                result.append(value, start, i - start);

                if (value.compare(start, i - start, "defined") != 0 || i - start != std::char_traits<char>::length("defined"))
                    continue;

                auto nameStart = i;
                while (nameStart < value.size() && isspace(static_cast<unsigned char>(value[nameStart])))
                    nameStart++;
                if (nameStart >= value.size() || !(isalpha(static_cast<unsigned char>(value[nameStart])) || value[nameStart] == '_'))
                    continue;

                auto nameEnd = nameStart;
                while (nameEnd < value.size() && (isalnum(static_cast<unsigned char>(value[nameEnd])) || value[nameEnd] == '_'))
                    nameEnd++;
                result += '(';
                result.append(value, nameStart, nameEnd - nameStart);
                result += ')';
                i = nameEnd;
            }
            else
            {
                result += c;
                i++;
            }
        }

        value = std::move(result);
    }

    // The games evaluate the expressions of "#if" and "#elif" with the integer values of number tokens (PC_Directive_if).
    // Like PC_Evaluate, a name that is not a macro and anything that is neither a number nor an operator cannot be evaluated.
    void ReplaceNumbersWithGameIntegerValues(std::string& value, const TokenPos& pos)
    {
        std::string result;
        result.reserve(value.size());

        char quote = 0;
        auto escape = false;
        for (auto i = 0uz; i < value.size();)
        {
            const auto c = value[i];
            if (quote)
            {
                if (escape)
                    escape = false;
                else if (c == '\\')
                    escape = true;
                else if (c == quote)
                    quote = 0;
                result += c;
                i++;
            }
            else if (c == '"' || c == '\'')
            {
                throw ParsingException(pos, "Strings and literals cannot be evaluated in a condition");
            }
            else if (isalpha(static_cast<unsigned char>(c)) || c == '_')
            {
                const auto start = i;
                while (i < value.size() && (isalnum(static_cast<unsigned char>(value[i])) || value[i] == '_'))
                    i++;
                throw ParsingException(pos, std::format("Cannot evaluate \"{}\" in a condition, it is not defined", value.substr(start, i - start)));
            }
            else if (IsNumberStart(value, i))
            {
                const auto end = SkipNumber(value, i, true);
                result += std::format(" ({}) ", GameIntegerValueOfNumber(value.substr(i, end - i)));
                i = end;
            }
            else if (c == '?' || c == ':')
            {
                // PC_EvaluateTokens has its own interpretation of the conditional operator, which no menu uses
                throw ParsingException(pos, "The conditional operator is not supported in conditions");
            }
            else
            {
                result += c;
                i++;
            }
        }

        value = std::move(result);
    }

    // The games concatenate literals in single quotes that follow each other in a file, but not a literal of a macro expansion with
    // a literal next to it, which are separate tokens already. Text cannot keep them apart, so that is not supported.
    void RejectLiteralNextToExpansion(
        const TokenPos& pos, const std::string& macroName, const std::string& before, const std::string& expansion, const std::string& after)
    {
        constexpr auto whitespace = " \t\r\n\v\f";
        const auto lastOf = [whitespace](const std::string& value)
        {
            const auto last = value.find_last_not_of(whitespace);
            return last == std::string::npos ? '\0' : value[last];
        };
        const auto firstOf = [whitespace](const std::string& value)
        {
            const auto first = value.find_first_not_of(whitespace);
            return first == std::string::npos ? '\0' : value[first];
        };

        if ((lastOf(expansion) == '\'' && firstOf(after) == '\'') || (firstOf(expansion) == '\'' && lastOf(before) == '\''))
        {
            throw ParsingException(
                pos,
                std::format("The expansion of macro \"{}\" ends or starts with a literal next to another literal, the games keep them apart, which is "
                            "not supported",
                            macroName));
        }
    }

    // Whether the value contains the name as a token outside of quotes, like the games' precompiler reads it
    bool ContainsNameToken(const std::string& value, const std::string& name)
    {
        char quote = 0;
        auto escape = false;
        for (auto i = 0uz; i < value.size();)
        {
            const auto c = value[i];
            if (quote)
            {
                if (escape)
                    escape = false;
                else if (c == '\\')
                    escape = true;
                else if (c == quote)
                    quote = 0;
                i++;
            }
            else if (c == '"' || c == '\'')
            {
                quote = c;
                i++;
            }
            else if (IsNumberStart(value, i))
            {
                i = SkipNumber(value, i, true);
            }
            else if (isalpha(static_cast<unsigned char>(c)) || c == '_')
            {
                const auto start = i;
                while (i < value.size() && (isalnum(static_cast<unsigned char>(value[i])) || value[i] == '_'))
                    i++;
                if (value.compare(start, i - start, name) == 0 && i - start == name.size())
                    return true;
            }
            else
            {
                i++;
            }
        }

        return false;
    }

    // Precedes an identifier that must not be expanded anymore because it names a macro that was being expanded when it was found.
    // This is the C preprocessor's "painted blue" state. The marker is removed before the line is passed on.
    constexpr char DISABLED_IDENTIFIER_MARKER = '\x01';

    void RemoveDisabledIdentifierMarkers(std::string& value)
    {
        std::erase(value, DISABLED_IDENTIFIER_MARKER);
    }

    std::string WithoutDisabledIdentifierMarkers(std::string value)
    {
        RemoveDisabledIdentifierMarkers(value);
        return value;
    }

    // The games join the tokens of a stringized argument without any whitespace (PC_StringizeTokens)
    std::string JoinTokensWithoutWhitespace(const std::string& value)
    {
        std::string result;
        result.reserve(value.size());

        char quote = 0;
        auto escape = false;
        for (const auto c : value)
        {
            if (quote)
            {
                if (escape)
                    escape = false;
                else if (c == '\\')
                    escape = true;
                else if (c == quote)
                    quote = 0;
            }
            else if (c == '"' || c == '\'')
                quote = c;
            else if (isspace(static_cast<unsigned char>(c)))
                continue;

            result += c;
        }

        return result;
    }

    // The games read every "\\" token of a macro definition as a line continuation and drop it, also in the middle of a line (PC_ReadLine)
    void RemoveBackslashTokens(std::string& value)
    {
        char quote = 0;
        auto escape = false;
        for (auto& c : value)
        {
            if (quote)
            {
                if (escape)
                    escape = false;
                else if (c == '\\')
                    escape = true;
                else if (c == quote)
                    quote = 0;
            }
            else if (c == '"' || c == '\'')
                quote = c;
            else if (c == '\\')
                c = ' ';
        }
    }

    // A macro expanding into itself makes the games hang. Legitimate macros are nowhere near this deep.
    constexpr auto MAX_GAME_PRECOMPILER_EXPANSION_DEPTH = 256uz;
    constexpr auto MAX_GAME_PRECOMPILER_LINE_LENGTH = 16uz * 1024uz * 1024uz;
} // namespace

DefinesStreamProxy::DefineParameterPosition::DefineParameterPosition()
    : m_parameter_index(0u),
      m_parameter_position(0u),
      m_stringize(false),
      m_token_pasting(false)
{
}

DefinesStreamProxy::DefineParameterPosition::DefineParameterPosition(const unsigned index, const unsigned position, const bool stringize)
    : m_parameter_index(index),
      m_parameter_position(position),
      m_stringize(stringize),
      m_token_pasting(false)
{
}

DefinesStreamProxy::Define::Define()
    : m_parameter_count(0u),
      m_parameterized(false),
      m_contains_token_pasting_operators(false)
{
}

DefinesStreamProxy::Define::Define(std::string name, std::string value)
    : Define(std::move(name), std::move(value), false)
{
}

DefinesStreamProxy::Define::Define(std::string name, std::string value, const bool parameterized)
    : m_name(std::move(name)),
      m_value(std::move(value)),
      m_parameter_count(0u),
      m_parameterized(parameterized),
      m_contains_token_pasting_operators(false)
{
}

DefinesStreamProxy::MacroParameterState::MacroParameterState()
    : m_parameter_state(ParameterState::NOT_IN_PARAMETERS),
      m_in_string(false),
      m_string_quote('"'),
      m_after_escape(false)
{
}

void DefinesStreamProxy::Define::IdentifyTokenPasteOperatorOnly()
{
    for (auto i = 0u; i < m_value.size(); i++)
    {
        if (m_value[i] == '#' && IsTokenPastingOperatorForwardLookup(m_value, i))
        {
            m_contains_token_pasting_operators = true;
            return;
        }
    }
}

void DefinesStreamProxy::Define::IdentifyParameters(const std::vector<std::string>& parameterNames, const bool gamePrecompilerSemantics)
{
    m_parameter_count = static_cast<unsigned>(parameterNames.size());
    if (parameterNames.empty())
    {
        IdentifyTokenPasteOperatorOnly();
        return;
    }

    auto inWord = false;
    auto stringizeNext = false;
    auto wordStart = 0u;
    char quote = 0;
    auto quoteEscape = false;
    for (auto i = 0u; i < m_value.size(); i++)
    {
        const auto c = m_value[i];
        if (quote)
        {
            if (quoteEscape)
                quoteEscape = false;
            else if (c == '\\')
                quoteEscape = true;
            else if (c == quote)
                quote = 0;
            continue;
        }

        if (!isalnum(static_cast<unsigned char>(c)) && c != '_')
        {
            if (inWord)
            {
                const std::string word(m_value, wordStart, i - wordStart);

                auto parameterIndex = 0u;
                for (; parameterIndex < parameterNames.size(); parameterIndex++)
                {
                    if (word == parameterNames[parameterIndex])
                        break;
                }

                if (parameterIndex < parameterNames.size())
                {
                    const auto stringizeOffset = stringizeNext ? 1 : 0;

                    m_value.erase(wordStart - stringizeOffset, i - wordStart + stringizeOffset);
                    m_parameter_positions.emplace_back(parameterIndex, wordStart - stringizeOffset, stringizeNext);
                    i = wordStart - stringizeOffset;
                }

                inWord = false;
                stringizeNext = false;
            }

            if (gamePrecompilerSemantics && (c == '"' || c == '\''))
            {
                // Names inside of quotes are part of a string or literal token and not parameters
                quote = c;
                stringizeNext = false;
                continue;
            }

            if (c == '#')
            {
                if (IsStringizeParameterForwardLookup(m_value, i))
                    stringizeNext = true;
                else if (IsTokenPastingOperatorForwardLookup(m_value, i))
                {
                    m_contains_token_pasting_operators = true;

                    // Skip next char since it's # anyway, and we do not want to count it as stringize
                    i++;
                }
            }
        }
        else if (!inWord)
        {
            if (isalpha(static_cast<unsigned char>(c)) || c == '_')
            {
                inWord = true;
                wordStart = i;
            }
            else if (IsNumberStart(m_value, i))
            {
                i = static_cast<unsigned>(SkipNumber(m_value, i, gamePrecompilerSemantics)) - 1u;
            }
        }
    }

    if (inWord)
    {
        const std::string word(m_value, wordStart, m_value.size() - wordStart);

        auto parameterIndex = 0u;
        for (; parameterIndex < parameterNames.size(); parameterIndex++)
        {
            if (word == parameterNames[parameterIndex])
                break;
        }

        if (parameterIndex < parameterNames.size())
        {
            const auto stringizeOffset = stringizeNext ? 1 : 0;

            m_value.erase(wordStart - stringizeOffset, m_value.size() - wordStart + stringizeOffset);
            m_parameter_positions.emplace_back(parameterIndex, wordStart - stringizeOffset, stringizeNext);
        }
    }

    if (m_contains_token_pasting_operators)
        IdentifyTokenPastingParameters();
}

void DefinesStreamProxy::Define::IdentifyTokenPastingParameters()
{
    const auto parameterCount = m_parameter_positions.size();
    for (auto i = 0uz; i < parameterCount; i++)
    {
        auto& parameterPosition = m_parameter_positions[i];
        if (parameterPosition.m_stringize)
            continue;

        // The parameters were erased from the value, so whitespace next to a parameter can continue past a neighbouring parameter.
        // Only the text up to the neighbouring parameters belongs to this one.
        const auto minBefore = i > 0 ? static_cast<size_t>(m_parameter_positions[i - 1].m_parameter_position) : 0uz;
        const auto maxAfter = i + 1 < parameterCount ? static_cast<size_t>(m_parameter_positions[i + 1].m_parameter_position) : m_value.size();

        size_t before = parameterPosition.m_parameter_position;
        while (before > minBefore && isspace(static_cast<unsigned char>(m_value[before - 1])))
            before--;

        size_t after = parameterPosition.m_parameter_position;
        while (after < maxAfter && isspace(static_cast<unsigned char>(m_value[after])))
            after++;

        parameterPosition.m_token_pasting = (before >= minBefore + 2 && m_value[before - 1] == '#' && m_value[before - 2] == '#')
                                            || (after + 2 <= maxAfter && m_value[after] == '#' && m_value[after + 1] == '#');
    }
}

DefinesStreamProxy::DefinesStreamProxy(IParserLineStream* stream, const bool skipDirectiveLines)
    : m_stream(stream),
      m_skip_directive_lines(skipDirectiveLines),
      m_game_precompiler_semantics(false),
      m_ignore_depth(0),
      m_in_define(false),
      m_parameter_state(ParameterState::NOT_IN_PARAMETERS),
      m_current_define_parameterized(false),
      m_current_macro(nullptr),
      m_waiting_for_macro_parameters(false)
{
}

void DefinesStreamProxy::SetGamePrecompilerSemantics(const bool value)
{
    m_game_precompiler_semantics = value;
}

bool DefinesStreamProxy::IsStringQuote(const char c) const
{
    return c == '"' || (m_game_precompiler_semantics && c == '\'');
}

int DefinesStreamProxy::GetLineEndEscapePos(const ParserLine& line)
{
    for (auto linePos = line.m_line.size(); linePos > 0; linePos--)
    {
        const auto c = line.m_line[linePos - 1];
        if (c == '\\')
            return static_cast<int>(linePos) - 1;

        if (!isspace(static_cast<unsigned char>(c)))
            return -1;
    }

    return -1;
}

void DefinesStreamProxy::ContinueDefine(const ParserLine& line, const size_t currentPos)
{
    const auto lineEndEscapePos = GetLineEndEscapePos(line);
    if (lineEndEscapePos < 0)
    {
        if (m_parameter_state != ParameterState::NOT_IN_PARAMETERS)
            throw ParsingException(CreatePos(line, currentPos), "Unclosed macro parameters");

        if (currentPos <= 0)
            m_current_define_value << line.m_line;
        else
            m_current_define_value << line.m_line.substr(currentPos);

        m_current_define.m_value = m_current_define_value.str();
        if (m_game_precompiler_semantics)
        {
            RemoveBackslashTokens(m_current_define.m_value);

            // The game removes the reference with an error (PC_Directive_define), the macro would differ from what its text says
            if (ContainsNameToken(m_current_define.m_value, m_current_define.m_name))
            {
                throw ParsingException(m_define_pos,
                                       std::format("Macro \"{}\" refers to itself, the game removes the reference with an error", m_current_define.m_name));
            }
        }
        m_current_define.IdentifyParameters(m_current_define_parameters, m_game_precompiler_semantics);
        AddDefine(std::move(m_current_define));

        m_in_define = false;
        m_current_define = Define();
        m_current_define_value.str(std::string());
        m_current_define_parameters.clear();
    }
    else
    {
        if (line.m_line.size() > static_cast<unsigned>(lineEndEscapePos) && currentPos < static_cast<unsigned>(lineEndEscapePos))
            m_current_define_value << line.m_line.substr(currentPos, static_cast<unsigned>(lineEndEscapePos) - currentPos);

        // The games read the lines of a definition as tokens, so a line break separates them
        if (m_game_precompiler_semantics)
            m_current_define_value << ' ';
    }
}

void DefinesStreamProxy::ContinueParameters(const ParserLine& line, size_t& currentPos)
{
    const auto lineEndEscapePos = GetLineEndEscapePos(line);
    while (true)
    {
        if (!SkipWhitespace(line, currentPos))
            throw ParsingException(CreatePos(line, currentPos), "Invalid define parameter list");

        if (lineEndEscapePos >= 0 && currentPos >= static_cast<unsigned>(lineEndEscapePos))
            return;

        if (currentPos >= line.m_line.size())
            throw ParsingException(CreatePos(line, currentPos), "Invalid define parameter list");

        if ((m_parameter_state == ParameterState::AFTER_OPEN || m_parameter_state == ParameterState::AFTER_PARAM) && line.m_line[currentPos] == ')')
        {
            currentPos++;
            m_parameter_state = ParameterState::NOT_IN_PARAMETERS;
            return;
        }

        if (m_parameter_state == ParameterState::AFTER_PARAM && line.m_line[currentPos] == ',')
        {
            currentPos++;
            m_parameter_state = ParameterState::AFTER_COMMA;
            continue;
        }

        const auto nameStartPos = currentPos;
        if (!ExtractIdentifier(line, currentPos))
            throw ParsingException(CreatePos(line, currentPos), "Cannot extract name of parameter of define");

        std::string parameterName(line.m_line, nameStartPos, currentPos - nameStartPos);

        // Like PC_Directive_define
        if (m_game_precompiler_semantics && std::ranges::find(m_current_define_parameters, parameterName) != m_current_define_parameters.end())
            throw ParsingException(CreatePos(line, nameStartPos), std::format("Two parameters of the macro are called \"{}\"", parameterName));

        m_current_define_parameters.emplace_back(std::move(parameterName));
        m_parameter_state = ParameterState::AFTER_PARAM;
    }
}

void DefinesStreamProxy::MatchDefineParameters(const ParserLine& line, size_t& currentPos)
{
    m_current_define_parameters = std::vector<std::string>();
    m_current_define_parameterized = false;
    if (line.m_line[currentPos] != '(')
        return;

    m_current_define_parameterized = true;
    m_parameter_state = ParameterState::AFTER_OPEN;
    currentPos++;

    ContinueParameters(line, currentPos);
}

bool DefinesStreamProxy::MatchDefineDirective(const ParserLine& line, const size_t directiveStartPosition, const size_t directiveEndPosition)
{
    auto currentPos = directiveStartPosition;

    if (directiveEndPosition - directiveStartPosition != std::char_traits<char>::length(DEFINE_DIRECTIVE)
        || !MatchString(line, currentPos, DEFINE_DIRECTIVE, std::char_traits<char>::length(DEFINE_DIRECTIVE)))
    {
        return false;
    }

    if (!SkipWhitespace(line, currentPos))
        throw ParsingException(CreatePos(line, currentPos), "Cannot define without a name.");

    const auto nameStartPos = currentPos;
    if (!ExtractIdentifier(line, currentPos))
        throw ParsingException(CreatePos(line, currentPos), "Cannot define without a name.");

    const auto name = line.m_line.substr(nameStartPos, currentPos - nameStartPos);

    MatchDefineParameters(line, currentPos);
    SkipWhitespace(line, currentPos);

    m_in_define = true;
    SavePosition(line, nameStartPos, m_define_file, m_define_pos);
    m_current_define = Define(name, std::string(), m_current_define_parameterized);
    m_current_define_value.str(std::string());

    ContinueDefine(line, currentPos);

    return true;
}

bool DefinesStreamProxy::MatchUndefDirective(const ParserLine& line, const size_t directiveStartPosition, const size_t directiveEndPosition)
{
    auto currentPos = directiveStartPosition;

    if (directiveEndPosition - directiveStartPosition != std::char_traits<char>::length(UNDEF_DIRECTIVE)
        || !MatchString(line, currentPos, UNDEF_DIRECTIVE, std::char_traits<char>::length(UNDEF_DIRECTIVE)))
    {
        return false;
    }

    if (!SkipWhitespace(line, currentPos))
        throw ParsingException(CreatePos(line, currentPos), "Cannot undef without a name.");

    const auto nameStartPos = currentPos;
    if (!ExtractIdentifier(line, currentPos))
        throw ParsingException(CreatePos(line, currentPos), "Cannot undef without a name.");

    const auto name = line.m_line.substr(nameStartPos, currentPos - nameStartPos);
    const auto entry = m_defines.find(name);

    if (entry != m_defines.end())
        m_defines.erase(entry);

    return true;
}

std::unique_ptr<ISimpleExpression> DefinesStreamProxy::ParseExpression(std::shared_ptr<std::string> fileName, int lineNumber, std::string expressionString)
{
    ParserLine pseudoLine(std::move(fileName), lineNumber, std::move(expressionString));
    if (m_game_precompiler_semantics)
        AddParenthesesToGameDefinedExpressions(pseudoLine.m_line);
    ExpandDefinedExpressions(pseudoLine);
    ProcessMacrosMultiLine(pseudoLine);
    if (m_game_precompiler_semantics)
        ReplaceNumbersWithGameIntegerValues(pseudoLine.m_line, CreatePos(pseudoLine, 0));

    std::istringstream ss(pseudoLine.m_line);
    ParserSingleInputStream inputStream(ss, "defines directive expression");

    const SimpleExpressionInterpreter expressionInterpreter(&inputStream);
    return expressionInterpreter.Evaluate();
}

bool DefinesStreamProxy::MatchIfDirective(const ParserLine& line, const size_t directiveStartPosition, const size_t directiveEndPosition)
{
    auto currentPos = directiveStartPosition;

    if (directiveEndPosition - directiveStartPosition != std::char_traits<char>::length(IF_DIRECTIVE)
        || !MatchString(line, currentPos, IF_DIRECTIVE, std::char_traits<char>::length(IF_DIRECTIVE)))
    {
        return false;
    }

    if (!m_modes.empty() && m_modes.top() != BlockMode::IN_BLOCK)
    {
        m_ignore_depth++;
        return true;
    }

    if (!SkipWhitespace(line, currentPos))
        throw ParsingException(CreatePos(line, currentPos), "Cannot if without an expression.");

    const auto expressionString = line.m_line.substr(currentPos, line.m_line.size() - currentPos);

    if (expressionString.empty())
        throw ParsingException(CreatePos(line, currentPos), "Cannot if without an expression.");

    const auto expression = ParseExpression(line.m_filename, line.m_line_number, expressionString);
    if (!expression)
        throw ParsingException(CreatePos(line, currentPos), "Failed to parse if expression");

    PushBlock(expression->EvaluateStatic().IsTruthy() ? BlockMode::IN_BLOCK : BlockMode::NOT_IN_BLOCK);

    return true;
}

bool DefinesStreamProxy::MatchElIfDirective(const ParserLine& line, const size_t directiveStartPosition, const size_t directiveEndPosition)
{
    auto currentPos = directiveStartPosition;

    if (directiveEndPosition - directiveStartPosition != std::char_traits<char>::length(ELIF_DIRECTIVE)
        || !MatchString(line, currentPos, ELIF_DIRECTIVE, std::char_traits<char>::length(ELIF_DIRECTIVE)))
    {
        return false;
    }

    if (m_ignore_depth > 0)
        return true;

    if (m_modes.empty())
        throw ParsingException(CreatePos(line, currentPos), "Cannot use elif without if");
    RejectBlockOfOtherFile(line, currentPos, ELIF_DIRECTIVE);
    if (m_game_precompiler_semantics && m_mode_had_else.top())
        throw ParsingException(CreatePos(line, currentPos), "Misplaced #elif, it follows the #else of its conditional block");

    if (m_modes.top() == BlockMode::BLOCK_BLOCKED)
        return true;

    if (m_modes.top() == BlockMode::IN_BLOCK)
    {
        m_modes.top() = BlockMode::BLOCK_BLOCKED;
        return true;
    }

    if (!SkipWhitespace(line, currentPos))
        throw ParsingException(CreatePos(line, currentPos), "Cannot elif without an expression.");

    const auto expressionString = line.m_line.substr(currentPos, line.m_line.size() - currentPos);

    if (expressionString.empty())
        throw ParsingException(CreatePos(line, currentPos), "Cannot elif without an expression.");

    const auto expression = ParseExpression(line.m_filename, line.m_line_number, expressionString);
    if (!expression)
        throw ParsingException(CreatePos(line, currentPos), "Failed to parse elif expression");

    m_modes.top() = expression->EvaluateStatic().IsTruthy() ? BlockMode::IN_BLOCK : BlockMode::NOT_IN_BLOCK;

    return true;
}

bool DefinesStreamProxy::MatchIfdefDirective(const ParserLine& line, const size_t directiveStartPosition, const size_t directiveEndPosition)
{
    auto currentPos = directiveStartPosition;

    auto reverse = false;
    if (directiveEndPosition - directiveStartPosition != std::char_traits<char>::length(IFDEF_DIRECTIVE)
        || !MatchString(line, currentPos, IFDEF_DIRECTIVE, std::char_traits<char>::length(IFDEF_DIRECTIVE)))
    {
        if (directiveEndPosition - directiveStartPosition != std::char_traits<char>::length(IFNDEF_DIRECTIVE)
            || !MatchString(line, currentPos, IFNDEF_DIRECTIVE, std::char_traits<char>::length(IFNDEF_DIRECTIVE)))
        {
            return false;
        }

        reverse = true;
    }

    if (!m_modes.empty() && m_modes.top() != BlockMode::IN_BLOCK)
    {
        m_ignore_depth++;
        return true;
    }

    if (!SkipWhitespace(line, currentPos))
        throw ParsingException(CreatePos(line, currentPos), "Cannot ifdef without a name.");

    const auto nameStartPos = currentPos;
    if (!ExtractIdentifier(line, currentPos))
        throw ParsingException(CreatePos(line, currentPos), "Cannot ifdef without a name.");

    const auto name = line.m_line.substr(nameStartPos, currentPos - nameStartPos);
    const auto entry = m_defines.find(name);

    if (entry != m_defines.end())
        PushBlock(!reverse ? BlockMode::IN_BLOCK : BlockMode::NOT_IN_BLOCK);
    else
        PushBlock(reverse ? BlockMode::IN_BLOCK : BlockMode::NOT_IN_BLOCK);

    return true;
}

bool DefinesStreamProxy::MatchElseDirective(const ParserLine& line, const size_t directiveStartPosition, const size_t directiveEndPosition)
{
    auto currentPos = directiveStartPosition;

    if (directiveEndPosition - directiveStartPosition != std::char_traits<char>::length(ELSE_DIRECTIVE)
        || !MatchString(line, currentPos, ELSE_DIRECTIVE, std::char_traits<char>::length(ELSE_DIRECTIVE)))
    {
        return false;
    }

    if (m_ignore_depth > 0)
        return true;

    if (m_modes.empty())
        throw ParsingException(CreatePos(line, currentPos), "Cannot use else without ifdef");
    RejectBlockOfOtherFile(line, currentPos, ELSE_DIRECTIVE);
    if (m_game_precompiler_semantics && m_mode_had_else.top())
        throw ParsingException(CreatePos(line, currentPos), "#else after #else");
    m_mode_had_else.top() = true;

    m_modes.top() = m_modes.top() == BlockMode::NOT_IN_BLOCK ? BlockMode::IN_BLOCK : BlockMode::BLOCK_BLOCKED;

    return true;
}

bool DefinesStreamProxy::MatchEndifDirective(const ParserLine& line, const size_t directiveStartPosition, const size_t directiveEndPosition)
{
    auto currentPos = directiveStartPosition;

    if (directiveEndPosition - directiveStartPosition != std::char_traits<char>::length(ENDIF_DIRECTIVE)
        || !MatchString(line, currentPos, ENDIF_DIRECTIVE, std::char_traits<char>::length(ENDIF_DIRECTIVE)))
    {
        return false;
    }

    if (m_ignore_depth > 0)
    {
        m_ignore_depth--;
        return true;
    }

    if (m_modes.empty())
        throw ParsingException(CreatePos(line, currentPos), "Cannot use endif without ifdef");
    RejectBlockOfOtherFile(line, currentPos, ENDIF_DIRECTIVE);
    PopBlock();

    return true;
}

bool DefinesStreamProxy::IsInDefine() const
{
    return m_in_define;
}

bool DefinesStreamProxy::IsInMacroUsage() const
{
    return m_waiting_for_macro_parameters || m_multi_line_macro_parameters.m_parameter_state != ParameterState::NOT_IN_PARAMETERS;
}

void DefinesStreamProxy::PrepareForLine(const ParserLine& line)
{
    if (m_game_precompiler_semantics)
        TrackFileOfLine(line);
}

void DefinesStreamProxy::RejectBlockOfOtherFile(const ParserLine& line, const size_t position, const char* directive) const
{
    // Like PC_Directive_endif and the others: the conditional blocks of a file can only be continued and ended by the same file
    if (m_game_precompiler_semantics && !m_mode_file_depths.empty() && m_mode_file_depths.top() != m_file_stack.size())
        throw ParsingException(CreatePos(line, position), std::format("Misplaced #{}, its conditional block was started by another file", directive));
}

void DefinesStreamProxy::PushBlock(const BlockMode mode)
{
    m_modes.push(mode);
    m_mode_file_depths.push(m_file_stack.size());
    m_mode_had_else.push(false);
}

void DefinesStreamProxy::PopBlock()
{
    m_modes.pop();
    m_mode_file_depths.pop();
    m_mode_had_else.pop();
}

void DefinesStreamProxy::TrackFileOfLine(const ParserLine& line)
{
    // Like the games' precompiler, the conditional blocks of a file end with the file (PC_ReadSourceToken warns about the missing #endif)
    auto depth = 0uz;
    if (!line.IsEof())
    {
        const auto& fileName = *line.m_filename;
        if (!m_file_stack.empty() && m_file_stack.back() == fileName)
            return;

        const auto includingFile = std::ranges::find(m_file_stack, fileName);
        if (includingFile == m_file_stack.end())
        {
            m_file_stack.emplace_back(fileName);
            return;
        }

        // Lines of an including file follow, so the included files ended
        depth = static_cast<size_t>(includingFile - m_file_stack.begin()) + 1uz;
    }

    // Warn once for each file that ended with open blocks
    std::string lastWarnedFile;
    while (!m_mode_file_depths.empty() && m_mode_file_depths.top() > depth)
    {
        const auto blockDepth = m_mode_file_depths.top();
        const auto& blockFile = blockDepth > 0 && blockDepth <= m_file_stack.size() ? m_file_stack[blockDepth - 1] : std::string();
        if (blockFile != lastWarnedFile || lastWarnedFile.empty())
            con::warn("{}: missing #endif at the end of the file, the game ends the conditional block there", blockFile);
        lastWarnedFile = blockFile;
        PopBlock();
    }
    m_ignore_depth = 0;

    if (!line.IsEof())
        m_file_stack.resize(depth);
}

bool DefinesStreamProxy::MatchGamePrecompilerDirective(const ParserLine& line, const size_t directiveStartPosition, const size_t directiveEndPosition) const
{
    // Like the games' PC_ReadDirective, which also runs the directives of inactive conditional blocks
    const auto name = line.m_line.substr(directiveStartPosition, directiveEndPosition - directiveStartPosition);
    if (name == "if" || name == "ifdef" || name == "ifndef" || name == "elif" || name == "else" || name == "endif" || name == "define" || name == "undef"
        || name == "include")
    {
        return false;
    }

    if (name == "pragma")
    {
        con::warn("{} L{}: ignoring #pragma like the game does", *line.m_filename, line.m_line_number);
        return true;
    }

    if (name == "line")
        throw ParsingException(CreatePos(line, directiveStartPosition), "The game does not support the #line directive");

    if (!IsInActiveBlock() && (name == "error" || name == "eval" || name == "evalfloat"))
        return true;

    if (name == "error")
        throw ParsingException(CreatePos(line, directiveStartPosition), std::format("#error directive:{}", line.m_line.substr(directiveEndPosition)));

    if (name == "eval" || name == "evalfloat")
        throw ParsingException(CreatePos(line, directiveStartPosition), std::format("The precompiler directive #{} is not supported", name));

    throw ParsingException(CreatePos(line, directiveStartPosition), std::format("Unknown precompiler directive #{}", name));
}

bool DefinesStreamProxy::IsInActiveBlock() const
{
    return m_modes.empty() || m_modes.top() == BlockMode::IN_BLOCK;
}

bool DefinesStreamProxy::MatchDirectives(const ParserLine& line)
{
    size_t directiveStartPos;
    size_t directiveEndPos;

    if (!FindDirective(line, directiveStartPos, directiveEndPos, m_game_precompiler_semantics))
        return false;

    if (m_game_precompiler_semantics)
        RejectTextBeforeDirective(line, directiveStartPos);

    directiveStartPos++;

    if (m_modes.empty() || m_modes.top() == BlockMode::IN_BLOCK)
    {
        if (MatchDefineDirective(line, directiveStartPos, directiveEndPos) || MatchUndefDirective(line, directiveStartPos, directiveEndPos))
            return true;
    }

    if (MatchIfdefDirective(line, directiveStartPos, directiveEndPos) || MatchIfDirective(line, directiveStartPos, directiveEndPos)
        || MatchElIfDirective(line, directiveStartPos, directiveEndPos) || MatchElseDirective(line, directiveStartPos, directiveEndPos)
        || MatchEndifDirective(line, directiveStartPos, directiveEndPos))
    {
        return true;
    }

    return m_game_precompiler_semantics && MatchGamePrecompilerDirective(line, directiveStartPos, directiveEndPos);
}

bool DefinesStreamProxy::FindMacroForIdentifier(const std::string& input,
                                                const unsigned identifierStart,
                                                const unsigned identifierEnd,
                                                const Define*& value) const
{
    const std::string identifier(input, identifierStart, identifierEnd - identifierStart);
    const auto foundEntry = m_defines.find(identifier);
    if (foundEntry != m_defines.end())
    {
        value = &foundEntry->second;
        return true;
    }

    return false;
}

bool DefinesStreamProxy::ExtractParametersFromMacroUsage(
    const ParserLine& line, const unsigned& linePos, MacroParameterState& state, const std::string& input, unsigned& inputPos) const
{
    auto parameterStart = inputPos;
    while (parameterStart < input.size() && isspace(static_cast<unsigned char>(input[parameterStart])))
        parameterStart++;

    if (parameterStart >= input.size() || input[parameterStart] != '(')
        return false;

    inputPos = parameterStart + 1u;
    state.m_parameter_state = ParameterState::AFTER_OPEN;
    state.m_parameters = std::vector<std::string>();
    state.m_current_parameter.clear();
    state.m_current_parameter.str(std::string());
    state.m_bracket_depth = std::stack<char>();

    ContinueMacroParameters(line, linePos, state, input, inputPos);
    return true;
}

bool DefinesStreamProxy::MatchDefinedExpression(const ParserLine& line, size_t& pos, std::string& definitionName)
{
    auto currentPos = pos;

    if (!MatchNextCharacter(line, currentPos, '('))
        return false;

    if (!SkipWhitespace(line, currentPos))
        return false;

    const auto nameStartPos = currentPos;
    if (!ExtractIdentifier(line, currentPos))
        return false;

    const auto nameEndPos = currentPos;
    if (!MatchNextCharacter(line, currentPos, ')'))
        return false;

    pos = currentPos;
    definitionName = line.m_line.substr(nameStartPos, nameEndPos - nameStartPos);
    return true;
}

void DefinesStreamProxy::ExpandDefinedExpressions(ParserLine& line) const
{
    auto currentPos = 0uz;

    while (true)
    {
        const auto definedPos = line.m_line.find(DEFINED_KEYWORD, currentPos);
        if (definedPos == std::string::npos)
            break;

        currentPos = definedPos;

        if (definedPos > 0 && (isalnum(static_cast<unsigned char>(line.m_line[definedPos - 1])) || line.m_line[definedPos - 1] == '_'))
        {
            currentPos += std::char_traits<char>::length(DEFINED_KEYWORD);
            continue;
        }

        auto definitionEndPos = currentPos + std::char_traits<char>::length(DEFINED_KEYWORD);
        std::string definitionName;
        if (!MatchDefinedExpression(line, definitionEndPos, definitionName))
        {
            currentPos += std::char_traits<char>::length(DEFINED_KEYWORD);
            continue;
        }

        const auto entry = m_defines.find(definitionName);
        line.m_line.replace(currentPos, definitionEndPos - currentPos, entry != m_defines.end() ? "1" : "0");
    }
}

bool DefinesStreamProxy::FindNextMacro(const std::string& input, unsigned& inputPos, unsigned& defineStart, const Define*& define) const
{
    const auto inputSize = input.size();
    auto wordStart = 0u;
    auto inWord = false;
    auto wordDisabled = false;
    auto inString = false;
    auto stringQuote = '"';
    auto stringEscape = false;

    for (; inputPos < inputSize; inputPos++)
    {
        const auto c = input[inputPos];
        if (inString)
        {
            if (!stringEscape)
            {
                if (c == stringQuote)
                    inString = false;
                else if (c == '\\')
                    stringEscape = true;
            }
            else
                stringEscape = false;
        }
        else
        {
            if (IsStringQuote(c))
            {
                inString = true;
                stringQuote = c;
            }

            if (!inWord)
            {
                if (isalpha(static_cast<unsigned char>(c)) || c == '_')
                {
                    wordStart = inputPos;
                    inWord = true;
                    wordDisabled = inputPos > 0 && input[inputPos - 1] == DISABLED_IDENTIFIER_MARKER;
                }
                else if (IsNumberStart(input, inputPos))
                {
                    inputPos = static_cast<unsigned>(SkipNumber(input, inputPos, m_game_precompiler_semantics)) - 1u;
                }
            }
            else
            {
                if (!isalnum(static_cast<unsigned char>(c)) && c != '_')
                {
                    if (!wordDisabled && FindMacroForIdentifier(input, wordStart, inputPos, define))
                    {
                        defineStart = wordStart;
                        return true;
                    }

                    inWord = false;
                }
            }
        }
    }

    if (inWord && !wordDisabled)
    {
        if (FindMacroForIdentifier(input, wordStart, inputPos, define))
        {
            defineStart = wordStart;
            return true;
        }
    }

    return false;
}

namespace
{
    enum class TokenPasteTokenType : std::uint8_t
    {
        NONE,
        STRING,
        IDENTIFIER,
        NUMBER,
        LITERAL,
        SYMBOL
    };

    class TokenPasteToken
    {
    public:
        TokenPasteToken()
            : m_type(TokenPasteTokenType::NONE),
              m_start(0u),
              m_end(0u)
        {
        }

        void SetFromInput(const ParserLine& line, const unsigned& linePos, const std::string& input, unsigned& offset, const bool gamePrecompilerSemantics)
        {
            m_game_precompiler_semantics = gamePrecompilerSemantics;
            if (IsNumberStart(input, offset))
            {
                m_type = TokenPasteTokenType::NUMBER;
                m_start = offset;
                offset = static_cast<unsigned>(SkipNumber(input, offset, gamePrecompilerSemantics));
                m_end = offset;
                return;
            }

            m_start = offset;

            const auto firstChar = input[offset++];
            const auto inputSize = input.size();
            if (firstChar == '\'' && gamePrecompilerSemantics)
            {
                // A literal token of the games, which cannot contain operators
                m_type = TokenPasteTokenType::LITERAL;
                for (; offset < inputSize; offset++)
                {
                    const auto c = input[offset];
                    if (c == '\\')
                        offset++; // Skip next char
                    else if (c == '\'')
                        break;
                }

                if (offset >= inputSize)
                    throw ParsingException(TokenPos(*line.m_filename, line.m_line_number, static_cast<int>(linePos + 1)),
                                           "Token-pasting operator cannot be used on unclosed literal");

                offset++;
            }
            else if (firstChar == '"')
            {
                m_type = TokenPasteTokenType::STRING;
                for (; offset < inputSize; offset++)
                {
                    const auto c = input[offset];
                    if (c == '\\')
                        offset++; // Skip next char
                    else if (c == '"')
                        break;
                }

                if (offset >= inputSize)
                    throw ParsingException(TokenPos(*line.m_filename, line.m_line_number, static_cast<int>(linePos + 1)),
                                           "Token-pasting operator cannot be used on unclosed string");

                offset++;
            }
            else if (isalpha(static_cast<unsigned char>(firstChar)) || firstChar == '_')
            {
                m_type = TokenPasteTokenType::IDENTIFIER;
                for (; offset < inputSize; offset++)
                {
                    const auto c = input[offset];
                    if (!isalnum(static_cast<unsigned char>(c)) && c != '_')
                        break;
                }
            }
            else
            {
                m_type = TokenPasteTokenType::SYMBOL;
            }

            m_end = offset;
        }

        void EmitValue(std::ostream& out, const std::string& input) const
        {
            if (m_end <= m_start)
                return;

            if (m_type == TokenPasteTokenType::STRING)
            {
                if (m_end - m_start > 2)
                    out << std::string(input, m_start + 1, m_end - m_start - 2);
            }
            else if (m_type == TokenPasteTokenType::NUMBER && m_game_precompiler_semantics)
            {
                // The games' PS_ReadNumber does not keep the long and unsigned suffixes in the text of a number token
                auto end = m_end;
                while (end > m_start + 1 && (input[end - 1] == 'l' || input[end - 1] == 'L' || input[end - 1] == 'u' || input[end - 1] == 'U'))
                    end--;
                out << std::string(input, m_start, end - m_start);
            }
            else
            {
                assert(m_type == TokenPasteTokenType::IDENTIFIER || m_type == TokenPasteTokenType::NUMBER || m_type == TokenPasteTokenType::LITERAL
                       || m_type == TokenPasteTokenType::SYMBOL);
                out << std::string(input, m_start, m_end - m_start);
            }
        }

        TokenPasteTokenType m_type;
        unsigned m_start;
        unsigned m_end;
        bool m_game_precompiler_semantics = false;
    };

    void FlushTokenPastingResult(std::ostringstream& pasteOutput, std::ostringstream& pasted, const bool pastedIsString)
    {
        if (pastedIsString)
            pasteOutput << '"' << pasted.str() << '"';
        else
            pasteOutput << pasted.str();

        pasted.str(std::string());
    };
} // namespace

void DefinesStreamProxy::ProcessTokenPastingOperators(const ParserLine& line, const unsigned& linePos, std::string& input, const bool gamePrecompilerSemantics)
{
    std::ostringstream pasteOutput;

    std::ostringstream pasted;
    auto pasting = false;
    auto pastedIsString = false;
    auto pastedType = TokenPasteTokenType::NONE;
    auto copyStart = 0u;

    auto pasteNext = false;
    TokenPasteToken currentToken;

    const auto inputSize = input.size();
    for (auto i = 0u; i < inputSize;)
    {
        const auto c = input[i];

        if (isspace(static_cast<unsigned char>(c)) || c == DISABLED_IDENTIFIER_MARKER)
        {
            i++;
            continue;
        }

        if (c == '#' && IsTokenPastingOperatorForwardLookup(input, i))
        {
            if (currentToken.m_type == TokenPasteTokenType::NONE)
                throw ParsingException(CreatePos(line, linePos), "Cannot use token-pasting operator without previous token");

            if (!pasting)
            {
                // Pasting creates a new token, a disabled identifier marker of the first pasted token does not apply to it.
                // Markers of tokens that are not pasted stay so the tokens are not expanded again.
                auto copyEnd = currentToken.m_start;
                if (copyEnd > copyStart && input[copyEnd - 1] == DISABLED_IDENTIFIER_MARKER)
                    copyEnd--;
                if (copyStart < copyEnd)
                    pasteOutput << std::string(input, copyStart, copyEnd - copyStart);

                currentToken.EmitValue(pasted, input);
                pastedIsString = currentToken.m_type == TokenPasteTokenType::STRING;
                pastedType = currentToken.m_type;
                copyStart = currentToken.m_end;
                pasting = true;
            }

            pasteNext = true;

            // Skip second #
            i += 2;
        }
        else
        {
            currentToken.SetFromInput(line, linePos, input, i, gamePrecompilerSemantics);
            if (pasteNext)
            {
                // Like the games' PC_MergeTokens: a name merges with a name or number, a string with a string
                if (gamePrecompilerSemantics
                    && !(pastedType == TokenPasteTokenType::IDENTIFIER
                         && (currentToken.m_type == TokenPasteTokenType::IDENTIFIER || currentToken.m_type == TokenPasteTokenType::NUMBER))
                    && !(pastedType == TokenPasteTokenType::STRING && currentToken.m_type == TokenPasteTokenType::STRING))
                {
                    throw ParsingException(CreatePos(line, linePos),
                                           std::format("Cannot merge \"{}\" with \"{}\"",
                                                       pastedIsString ? std::format("\"{}\"", pasted.str()) : pasted.str(),
                                                       std::string(input, currentToken.m_start, currentToken.m_end - currentToken.m_start)));
                }

                if (pastedIsString != (currentToken.m_type == TokenPasteTokenType::STRING))
                {
                    throw ParsingException(TokenPos(*line.m_filename, line.m_line_number, static_cast<int>(linePos + 1)),
                                           "String token can only use token-pasting operator on other string token");
                }

                currentToken.EmitValue(pasted, input);
                copyStart = currentToken.m_end;
                pasteNext = false;
            }
            else if (pasting)
            {
                FlushTokenPastingResult(pasteOutput, pasted, pastedIsString);
                pasting = false;
            }
        }
    }

    if (pasteNext)
        throw ParsingException(CreatePos(line, linePos), "Cannot use token-pasting operator without following token");

    if (pasting)
        FlushTokenPastingResult(pasteOutput, pasted, pastedIsString);

    if (inputSize > copyStart)
        pasteOutput << std::string(input, copyStart, inputSize - copyStart);

    input = pasteOutput.str();
}

void DefinesStreamProxy::InsertMacroParameters(std::ostringstream& out,
                                               const Define* macro,
                                               const std::vector<std::string>& parameterValues,
                                               const std::vector<std::string>& expandedParameterValues,
                                               const bool gamePrecompilerSemantics)
{
    if (parameterValues.empty() || macro->m_parameter_positions.empty())
    {
        out << macro->m_value;
        return;
    }

    auto lastPos = 0uz;
    for (const auto& parameterPosition : macro->m_parameter_positions)
    {
        if (lastPos < parameterPosition.m_parameter_position)
            out << std::string(macro->m_value, lastPos, parameterPosition.m_parameter_position - lastPos);

        if (parameterPosition.m_parameter_index < parameterValues.size())
        {
            const auto& value = parameterValues[parameterPosition.m_parameter_index];

            // The games substitute tokens, so the value must not merge with the text around it
            const auto position = parameterPosition.m_parameter_position;
            if (gamePrecompilerSemantics && position > 0 && !isspace(static_cast<unsigned char>(macro->m_value[position - 1])))
                out << ' ';

            if (parameterPosition.m_stringize)
            {
                auto stringized = WithoutDisabledIdentifierMarkers(value);
                if (gamePrecompilerSemantics)
                    stringized = JoinTokensWithoutWhitespace(stringized);
                out << '"' << utils::EscapeStringForQuotationMarks(stringized) << '"';
            }
            else if (parameterPosition.m_token_pasting)
                out << value;
            else
                out << expandedParameterValues[parameterPosition.m_parameter_index];

            if (gamePrecompilerSemantics && position < macro->m_value.size() && !isspace(static_cast<unsigned char>(macro->m_value[position])))
                out << ' ';
        }

        lastPos = parameterPosition.m_parameter_position;
    }

    if (lastPos < macro->m_value.size())
        out << std::string(macro->m_value, lastPos, macro->m_value.size() - lastPos);
}

void DefinesStreamProxy::ExpandMacro(ParserLine& line,
                                     unsigned& linePos,
                                     std::ostringstream& out,
                                     std::vector<const Define*>& callstack,
                                     const Define* macro,
                                     const std::vector<std::string>& parameterValues)
{
    if (m_game_precompiler_semantics)
    {
        // Like PC_ExpandDefine: the arguments are substituted as they are and '##' merges the resulting tokens.
        // The caller reads the result again.
        std::ostringstream rawOutput;
        InsertMacroParameters(rawOutput, macro, parameterValues, parameterValues, true);

        auto str = rawOutput.str();
        if (str.find("##") != std::string::npos)
            ProcessTokenPastingOperators(line, linePos, str, m_game_precompiler_semantics);

        out << str;
        return;
    }

    std::vector<std::string> pastedValues;
    const auto* values = &parameterValues;
    if (std::ranges::any_of(parameterValues,
                            [](const std::string& value)
                            {
                                return value.find("##") != std::string::npos;
                            }))
    {
        pastedValues = parameterValues;
        for (auto& value : pastedValues)
        {
            if (value.find("##") != std::string::npos)
                ProcessTokenPastingOperators(line, linePos, value, m_game_precompiler_semantics);
        }
        values = &pastedValues;
    }

    // Like the C preprocessor, arguments are fully macro expanded before they are substituted.
    // Arguments that are only stringized or used with the token-pasting operator are substituted as they are.
    std::vector<std::string> expandedValues(*values);
    std::vector<bool> isExpanded(values->size(), false);
    for (const auto& parameterPosition : macro->m_parameter_positions)
    {
        const auto index = parameterPosition.m_parameter_index;
        if (parameterPosition.m_stringize || parameterPosition.m_token_pasting || index >= values->size() || isExpanded[index])
            continue;

        // Arguments are expanded in the context of the macro usage, in which the macro itself is not being expanded yet
        std::vector<const Define*> argumentCallstack(callstack);
        if (!argumentCallstack.empty() && argumentCallstack.back() == macro)
            argumentCallstack.pop_back();

        auto argumentLinePos = linePos;
        ProcessNestedMacros(line, argumentLinePos, argumentCallstack, expandedValues[index]);
        isExpanded[index] = true;
    }

    std::ostringstream rawOutput;
    InsertMacroParameters(rawOutput, macro, *values, expandedValues, false);

    std::string str = rawOutput.str();
    ProcessNestedMacros(line, linePos, callstack, str);

    if (macro->m_contains_token_pasting_operators)
        ProcessTokenPastingOperators(line, linePos, str, m_game_precompiler_semantics);

    out << str;
}

void DefinesStreamProxy::ContinueMacroParameters(
    const ParserLine& line, const unsigned& linePos, MacroParameterState& state, const std::string& input, unsigned& inputPos) const
{
    const auto inputLength = input.size();
    while (state.m_parameter_state != ParameterState::NOT_IN_PARAMETERS && inputPos < inputLength)
    {
        const auto c = input[inputPos];

        if (state.m_in_string)
        {
            if (state.m_after_escape)
                state.m_after_escape = false;
            else if (c == '\\')
                state.m_after_escape = true;
            else if (c == state.m_string_quote)
                state.m_in_string = false;

            state.m_current_parameter << c;
        }
        else if (IsStringQuote(c))
        {
            state.m_in_string = true;
            state.m_string_quote = c;
            state.m_parameter_state = ParameterState::AFTER_PARAM;
            state.m_current_parameter << c;
        }
        else if (c == ',')
        {
            if (!state.m_bracket_depth.empty())
            {
                state.m_parameter_state = ParameterState::AFTER_PARAM;
                state.m_current_parameter << c;
            }
            else
            {
                state.m_parameters.emplace_back(state.m_current_parameter.str());
                state.m_current_parameter.clear();
                state.m_current_parameter.str(std::string());
                state.m_parameter_state = ParameterState::AFTER_COMMA;
            }
        }
        else if (c == '(' || (!m_game_precompiler_semantics && (c == '[' || c == '{')))
        {
            // The games' PC_ReadDefineParms only nests parentheses
            state.m_parameter_state = ParameterState::AFTER_PARAM;
            state.m_bracket_depth.push(c);
            state.m_current_parameter << c;
        }
        else if (c == ')')
        {
            if (!state.m_bracket_depth.empty())
            {
                if (state.m_bracket_depth.top() != '(')
                    throw ParsingException(CreatePos(line, linePos), "Unbalanced brackets in macro parameters");

                state.m_bracket_depth.pop();
                state.m_parameter_state = ParameterState::AFTER_PARAM;
                state.m_current_parameter << c;
            }
            else if (state.m_parameter_state == ParameterState::AFTER_COMMA)
            {
                state.m_parameters.emplace_back();
                state.m_parameter_state = ParameterState::NOT_IN_PARAMETERS;
            }
            else
            {
                state.m_parameters.emplace_back(state.m_current_parameter.str());
                state.m_parameter_state = ParameterState::NOT_IN_PARAMETERS;
            }
        }
        else if (!m_game_precompiler_semantics && (c == ']' || c == '}'))
        {
            if (!state.m_bracket_depth.empty())
            {
                const auto otherBracket = c == ']' ? '[' : '{';
                if (state.m_bracket_depth.top() != otherBracket)
                    throw ParsingException(CreatePos(line, linePos), "Unbalanced brackets in macro parameters");
                state.m_bracket_depth.pop();
            }

            state.m_parameter_state = ParameterState::AFTER_PARAM;
            state.m_current_parameter << c;
        }
        else if (state.m_parameter_state == ParameterState::AFTER_PARAM || !isspace(static_cast<unsigned char>(c)))
        {
            state.m_parameter_state = ParameterState::AFTER_PARAM;
            state.m_current_parameter << c;
        }

        inputPos++;
    }
}

void DefinesStreamProxy::ContinueMultiLineMacro(ParserLine& line)
{
    auto& state = m_multi_line_macro_parameters;
    if (m_game_precompiler_semantics)
    {
        // PC_ReadDefineParms fails when the source ends inside of the parameters
        if (line.IsEof())
            throw ParsingException(m_waiting_macro_pos, std::format("Parameters of macro \"{}\" are not closed", m_current_macro->m_name));
        // The games read parameters as tokens: a line break separates them and cannot be inside of a string (PS_ReadString)
        if (state.m_in_string)
            throw ParsingException(CreatePos(line, 0), "Newline inside of a string in macro parameters");
        if (state.m_parameter_state == ParameterState::AFTER_PARAM)
            state.m_current_parameter << ' ';
    }

    auto pos = 0u;
    ContinueMacroParameters(line, pos, state, line.m_line, pos);
    CompleteMultiLineMacro(line, pos);
}

void DefinesStreamProxy::ContinueWaitingForMacroParameters(ParserLine& line)
{
    // Like the games' PC_ReadDefineParms, the parameters of a macro can start on one of the next lines
    if (line.IsEof())
        throw ParsingException(m_waiting_macro_pos, std::format("Macro \"{}\" is used without parameters", m_current_macro->m_name));

    auto pos = 0u;
    while (pos < line.m_line.size() && isspace(static_cast<unsigned char>(line.m_line[pos])))
        pos++;
    if (pos >= line.m_line.size())
        return;

    m_waiting_for_macro_parameters = false;
    const auto linePos = pos;
    if (!ExtractParametersFromMacroUsage(line, linePos, m_multi_line_macro_parameters, line.m_line, pos))
        throw ParsingException(m_waiting_macro_pos, std::format("Macro \"{}\" is used without parameters", m_current_macro->m_name));

    CompleteMultiLineMacro(line, pos);
}

void DefinesStreamProxy::CheckParameterCount(const ParserLine& line,
                                             const unsigned linePos,
                                             const Define* macro,
                                             const std::vector<std::string>& parameters) const
{
    // Like the games' PC_ReadDefineParms: too many parameters fail the expansion, missing parameters are empty
    if (parameters.size() > macro->m_parameter_count)
    {
        throw ParsingException(CreatePos(line, linePos),
                               std::format("Macro \"{}\" takes {} parameters but is used with {}", macro->m_name, macro->m_parameter_count, parameters.size()));
    }

    if (parameters.size() < macro->m_parameter_count)
    {
        con::warn("{} L{}: macro \"{}\" takes {} parameters but is used with {}, the game leaves the others empty",
                  *line.m_filename,
                  line.m_line_number,
                  macro->m_name,
                  macro->m_parameter_count,
                  parameters.size());
    }
}

void DefinesStreamProxy::CompleteMultiLineMacro(ParserLine& line, unsigned pos)
{
    if (m_multi_line_macro_parameters.m_parameter_state == ParameterState::NOT_IN_PARAMETERS)
    {
        if (m_game_precompiler_semantics)
            CheckParameterCount(line, 0u, m_current_macro, m_multi_line_macro_parameters.m_parameters);

        std::ostringstream ss;
        std::vector<const Define*> callstack;
        ExpandMacro(line, pos, ss, callstack, m_current_macro, m_multi_line_macro_parameters.m_parameters);
        const auto expansionLength = static_cast<size_t>(ss.tellp());

        if (m_game_precompiler_semantics)
            RejectLiteralNextToExpansion(
                m_waiting_macro_pos, m_current_macro->m_name, std::string(), ss.str(), line.m_line.substr(std::min<size_t>(pos, line.m_line.size())));

        if (pos < line.m_line.size())
        {
            // The games keep tokens apart, the expansion must not merge with the text after it
            if (m_game_precompiler_semantics && !isspace(static_cast<unsigned char>(line.m_line[pos])))
                ss << ' ';
            ss << std::string(line.m_line, pos, line.m_line.size() - pos);
        }

        line.m_line = ss.str();

        if (m_game_precompiler_semantics)
            ProcessMacrosLikeGamePrecompiler(line, m_current_macro, expansionLength);
        else
            ProcessMacrosMultiLine(line);
    }
    else
    {
        line.m_line = std::string();
    }
}

void DefinesStreamProxy::ProcessNestedMacros(ParserLine& line, unsigned& linePos, std::vector<const Define*>& callstack, std::string& input)
{
    bool usesDefines = false;

    auto pos = 0u;
    auto defineStart = 0u;
    auto lastDefineEnd = 0u;
    std::ostringstream ss;

    const Define* nestedMacro = nullptr;
    while (FindNextMacro(input, pos, defineStart, nestedMacro))
    {
        const auto isRecursive = std::ranges::find(std::as_const(callstack), nestedMacro) != callstack.cend();

        // Make sure we account for all text between the last macro (or beginning) and now
        if (!usesDefines)
        {
            usesDefines = true;
            ss << std::string(input, 0, defineStart);
        }
        else
        {
            ss << std::string(input, lastDefineEnd, defineStart - (lastDefineEnd));
        }

        if (isRecursive)
        {
            // Do not expand recursively, not even when the result is scanned again
            ss << DISABLED_IDENTIFIER_MARKER << std::string(input, defineStart, pos - defineStart);
            lastDefineEnd = pos;
            continue;
        }

        MacroParameterState nestedMacroState;
        if (nestedMacro->m_parameterized)
        {
            const auto identifierEnd = pos;
            if (!ExtractParametersFromMacroUsage(line, linePos, nestedMacroState, input, pos))
            {
                // A function-like macro name that is not followed by parameters is not a macro usage
                ss << std::string(input, defineStart, identifierEnd - defineStart);
                lastDefineEnd = identifierEnd;
                continue;
            }

            if (nestedMacroState.m_parameter_state != ParameterState::NOT_IN_PARAMETERS)
                throw ParsingException(CreatePos(line, linePos), "Unbalanced brackets in macro parameters");
        }

        callstack.emplace_back(nestedMacro);
        ExpandMacro(line, linePos, ss, callstack, nestedMacro, nestedMacroState.m_parameters);

        callstack.pop_back();

        lastDefineEnd = pos;
    }

    if (usesDefines)
    {
        // Make sure we account for all text between the last macro and the end
        if (lastDefineEnd < input.size())
            ss << std::string(input, lastDefineEnd, input.size() - lastDefineEnd);
        input = ss.str();
    }
}

void DefinesStreamProxy::ProcessMacrosSingleLine(ParserLine& line)
{
    unsigned pos = 0;
    std::vector<const Define*> callstack;
    ProcessNestedMacros(line, pos, callstack, line.m_line);
    RemoveDisabledIdentifierMarkers(line.m_line);
}

void DefinesStreamProxy::ProcessMacrosLikeGamePrecompiler(ParserLine& line, const Define* firstMacro, const size_t firstExpansionLength)
{
    // Like PC_ExpandDefineIntoSource, the expansion of a macro takes the place of the macro usage and is read again, together with the text after it.
    // There is no protection against recursion, so the expansions that are being read are tracked to report a macro that expands into itself.
    class ActiveExpansion
    {
    public:
        const Define* m_macro;
        size_t m_end;
    };

    std::vector<ActiveExpansion> activeExpansions;
    if (firstMacro)
        activeExpansions.emplace_back(firstMacro, firstExpansionLength);

    auto pos = 0u;
    auto defineStart = 0u;
    const Define* macro = nullptr;
    while (FindNextMacro(line.m_line, pos, defineStart, macro))
    {
        while (!activeExpansions.empty() && activeExpansions.back().m_end <= defineStart)
            activeExpansions.pop_back();

        std::vector<std::string> parameters;

        // Like PC_ExpandDefine, a macro that was defined with empty parentheses does not read any
        if (macro->m_parameterized && macro->m_parameter_count > 0)
        {
            const auto identifierEnd = pos;
            if (!ExtractParametersFromMacroUsage(line, defineStart, m_multi_line_macro_parameters, line.m_line, pos))
            {
                // The games fail on a function-like macro without parameters, which may start on one of the next lines
                auto nextCharPos = identifierEnd;
                while (nextCharPos < line.m_line.size() && isspace(static_cast<unsigned char>(line.m_line[nextCharPos])))
                    nextCharPos++;
                if (nextCharPos < line.m_line.size())
                    throw ParsingException(CreatePos(line, defineStart), std::format("Macro \"{}\" is used without parameters", macro->m_name));

                m_current_macro = macro;
                m_waiting_for_macro_parameters = true;
                SavePosition(line, defineStart, m_waiting_macro_file, m_waiting_macro_pos);
                line.m_line.erase(defineStart);
                return;
            }

            if (m_multi_line_macro_parameters.m_parameter_state != ParameterState::NOT_IN_PARAMETERS)
            {
                // The parameters continue on the next line, the macro is expanded there
                m_current_macro = macro;
                SavePosition(line, defineStart, m_waiting_macro_file, m_waiting_macro_pos);
                line.m_line.erase(defineStart);
                return;
            }

            parameters = std::move(m_multi_line_macro_parameters.m_parameters);
            CheckParameterCount(line, defineStart, macro, parameters);
        }

        // An expansion that ends inside of the parameters of this macro is complete
        while (!activeExpansions.empty() && activeExpansions.back().m_end < pos)
            activeExpansions.pop_back();

        if (activeExpansions.size() >= MAX_GAME_PRECOMPILER_EXPANSION_DEPTH)
        {
            std::ostringstream chain;
            for (auto i = activeExpansions.size() - 8uz; i < activeExpansions.size(); i++)
                chain << activeExpansions[i].m_macro->m_name << " -> ";
            chain << macro->m_name;
            throw ParsingException(CreatePos(line, defineStart),
                                   std::format("Macro \"{}\" does not stop expanding into itself (... -> {})", macro->m_name, chain.str()));
        }

        std::ostringstream expansion;
        std::vector<const Define*> callstack;
        auto expansionLinePos = defineStart;
        ExpandMacro(line, expansionLinePos, expansion, callstack, macro, parameters);

        // The games keep tokens apart, the expansion must not merge with the text around it
        auto expandedValue = expansion.str();
        RejectLiteralNextToExpansion(CreatePos(line, defineStart), macro->m_name, line.m_line.substr(0, defineStart), expandedValue, line.m_line.substr(pos));
        if (pos < line.m_line.size() && !isspace(static_cast<unsigned char>(line.m_line[pos])))
            expandedValue += ' ';
        if (defineStart > 0 && !isspace(static_cast<unsigned char>(line.m_line[defineStart - 1])))
            expandedValue.insert(0, 1, ' ');

        const auto usageLength = pos - defineStart;
        line.m_line.replace(defineStart, usageLength, expandedValue);
        if (line.m_line.size() > MAX_GAME_PRECOMPILER_LINE_LENGTH)
            throw ParsingException(CreatePos(line, defineStart), std::format("Expanding macro \"{}\" makes the line too long", macro->m_name));

        // All remaining active expansions end after the replaced text
        for (auto& activeExpansion : activeExpansions)
            activeExpansion.m_end = activeExpansion.m_end - usageLength + expandedValue.size();
        activeExpansions.emplace_back(macro, defineStart + expandedValue.size());

        pos = defineStart;
    }
}

void DefinesStreamProxy::ProcessMacrosMultiLine(ParserLine& line)
{
    if (m_game_precompiler_semantics)
    {
        ProcessMacrosLikeGamePrecompiler(line, nullptr, 0);
        return;
    }

    bool usesDefines = false;

    auto pos = 0u;
    auto defineStart = 0u;
    auto lastDefineEnd = 0u;
    std::ostringstream str;
    std::vector<const Define*> callstack;
    while (FindNextMacro(line.m_line, pos, defineStart, m_current_macro))
    {
        // Make sure we account for all text between the last macro (or beginning) and now
        if (!usesDefines)
        {
            usesDefines = true;
            str << std::string(line.m_line, 0, defineStart);
        }
        else
        {
            str << std::string(line.m_line, lastDefineEnd, defineStart - (lastDefineEnd));
        }

        if (m_current_macro->m_parameterized)
        {
            const auto identifierEnd = pos;
            if (!ExtractParametersFromMacroUsage(line, pos, m_multi_line_macro_parameters, line.m_line, pos))
            {
                // A function-like macro name that is not followed by parameters is not a macro usage
                str << std::string(line.m_line, defineStart, identifierEnd - defineStart);
                lastDefineEnd = identifierEnd;
                continue;
            }
        }

        callstack.emplace_back(m_current_macro);

        // If still in parameters they continue on the next line
        if (m_multi_line_macro_parameters.m_parameter_state == ParameterState::NOT_IN_PARAMETERS)
            ExpandMacro(line, pos, str, callstack, m_current_macro, m_multi_line_macro_parameters.m_parameters);

        callstack.pop_back();

        lastDefineEnd = pos;
    }

    if (usesDefines)
    {
        // Make sure we account for all text between the last macro and the end
        if (lastDefineEnd < line.m_line.size())
            str << std::string(line.m_line, lastDefineEnd, line.m_line.size() - lastDefineEnd);
        line.m_line = str.str();
    }

    RemoveDisabledIdentifierMarkers(line.m_line);
}

void DefinesStreamProxy::AddDefine(Define define)
{
    m_defines[define.m_name] = std::move(define);
}

void DefinesStreamProxy::Undefine(const std::string& name)
{
    const auto entry = m_defines.find(name);

    if (entry != m_defines.end())
        m_defines.erase(entry);
}

ParserLine DefinesStreamProxy::NextLine()
{
    auto line = m_stream->NextLine();

    while (true)
    {
        if (m_game_precompiler_semantics)
            TrackFileOfLine(line);

        if (m_in_define)
        {
            auto currentPos = 0uz;

            // Like PC_Directive_define, the parameters of a definition must be closed before the end of the input
            if (line.IsEof() && m_parameter_state != ParameterState::NOT_IN_PARAMETERS)
                throw ParsingException(m_define_pos, std::format("Parameters of the definition of macro \"{}\" are not closed", m_current_define.m_name));

            if (m_parameter_state != ParameterState::NOT_IN_PARAMETERS)
            {
                ContinueParameters(line, currentPos);
                SkipWhitespace(line, currentPos);
            }

            ContinueDefine(line, currentPos);
            if (!m_skip_directive_lines)
            {
                line.m_line = std::string();
                return line;
            }

            line = m_stream->NextLine();
        }
        else if (m_waiting_for_macro_parameters)
        {
            ContinueWaitingForMacroParameters(line);
            return line;
        }
        else if (m_multi_line_macro_parameters.m_parameter_state != ParameterState::NOT_IN_PARAMETERS)
        {
            ContinueMultiLineMacro(line);
            return line;
        }
        else if (MatchDirectives(line) || !m_modes.empty() && m_modes.top() != BlockMode::IN_BLOCK)
        {
            if (!m_skip_directive_lines)
            {
                line.m_line = std::string();
                return line;
            }

            line = m_stream->NextLine();
        }
        else
        {
            ProcessMacrosMultiLine(line);
            return line;
        }
    }
}

bool DefinesStreamProxy::IncludeFile(const std::string& filename)
{
    return m_stream->IncludeFile(filename);
}

void DefinesStreamProxy::PopCurrentFile()
{
    m_stream->PopCurrentFile();
}

bool DefinesStreamProxy::IsOpen() const
{
    return m_stream->IsOpen();
}

bool DefinesStreamProxy::Eof() const
{
    // With game precompiler semantics the end of the input still has to be read to complete or reject an unfinished
    // definition or macro usage and to end the conditional blocks of the last file
    if (m_game_precompiler_semantics && (m_in_define || IsInMacroUsage() || !m_modes.empty()))
        return false;

    return m_stream->Eof();
}

void DefinesStreamProxy::SavePosition(const ParserLine& line, const size_t position, std::shared_ptr<std::string>& file, TokenPos& pos)
{
    // A position refers to the name of its file, which must outlive the line
    file = line.m_filename;
    pos = file ? TokenPos(*file, line.m_line_number, position + 1) : TokenPos();
}
