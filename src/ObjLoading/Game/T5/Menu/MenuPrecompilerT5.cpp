#include "MenuPrecompilerT5.h"

#include "Utils/Logging/Log.h"
#include "Utils/StringUtils.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <limits>

using namespace menu::t5;

namespace
{
    // The game's precompiler (PC_ReadDefineParms) supports at most this many macro parameters
    constexpr auto MAX_DEFINE_PARAMETERS = 128uz;

    // The game evaluates conditions with fixed size heaps (PC_EvaluateTokens)
    constexpr auto MAX_EVALUATION_VALUES = 64uz;
    constexpr auto MAX_EVALUATION_OPERATORS = 64uz;

    // The game copies the path of an included file into a buffer of 64 characters (LoadScriptFile)
    constexpr auto MAX_INCLUDE_PATH_LENGTH = 63uz;

    // The game expands macros without a limit. Expansions that repeat an earlier state are found exactly and never end.
    // Any other expansion that reads nothing from the file for this long is treated as one that never ends as well:
    // the game would take hours for it.
    constexpr auto MAX_EXPANSIONS_WITHOUT_SOURCE = 100'000'000uz;

    // The game keeps every token that is waiting to be read in about 1 KiB of memory,
    // so the 32-bit game cannot hold this many while expanding macros
    constexpr auto MAX_PENDING_TOKENS = 1'000'000uz;

    // The game reads each string that follows a string with another recursive call that keeps a 1 KiB token on its stack
    constexpr auto MAX_CONCATENATED_STRINGS = 1000u;

    bool SameToken(const ScriptToken& a, const ScriptToken& b)
    {
        return a.m_type == b.m_type && a.m_subtype == b.m_subtype && a.m_string == b.m_string && a.m_int_value == b.m_int_value
               && a.m_float_value == b.m_float_value && a.m_line == b.m_line && a.m_lines_crossed == b.m_lines_crossed
               && a.m_white_space_before == b.m_white_space_before;
    }

    bool SameTokens(const std::vector<ScriptToken>& a, const std::vector<ScriptToken>& b)
    {
        if (a.size() != b.size())
            return false;

        // The next tokens to read are at the back, they differ first
        for (auto i = a.size(); i > 0; i--)
        {
            if (!SameToken(a[i - 1], b[i - 1]))
                return false;
        }

        return true;
    }

    // sprintf("%1.2f") of the C runtime the game is linked with: halves round up and at most 17 significant digits are written,
    // the digits after those are zeros
    std::string FormatTwoDecimalsLikeGame(const float value)
    {
        const auto absValue = static_cast<double>(std::abs(value));

        // Below 2^24 a float times 100 plus 0.5 is exact in a double, so this rounds the exact value
        if (absValue < 16777216.0)
        {
            const auto hundredths = static_cast<std::uint64_t>(std::floor(absValue * 100.0 + 0.5));
            return std::format("{}.{:02}", hundredths / 100u, hundredths % 100u);
        }

        // Larger floats are integers, which std::format writes with all of their digits
        constexpr auto MAX_SIGNIFICANT_DIGITS = 17uz;
        auto digits = std::format("{:.0f}", absValue);
        if (digits.size() > MAX_SIGNIFICANT_DIGITS)
        {
            const auto roundUp = digits[MAX_SIGNIFICANT_DIGITS] >= '5';
            std::fill(digits.begin() + MAX_SIGNIFICANT_DIGITS, digits.end(), '0');

            auto i = MAX_SIGNIFICANT_DIGITS;
            while (roundUp && i > 0 && digits[i - 1] == '9')
                digits[--i] = '0';

            if (roundUp)
            {
                if (i == 0)
                    digits.insert(digits.begin(), '1');
                else
                    digits[i - 1]++;
            }
        }

        return digits + ".00";
    }

    // PC_OperatorPriority
    int OperatorPriority(const int op)
    {
        switch (op)
        {
        case punctuation::LOGIC_AND:
            return 7;
        case punctuation::LOGIC_OR:
            return 6;
        case punctuation::LOGIC_GEQ:
        case punctuation::LOGIC_LEQ:
        case punctuation::LOGIC_GREATER:
        case punctuation::LOGIC_LESS:
            return 12;
        case punctuation::LOGIC_EQ:
        case punctuation::LOGIC_UNEQ:
            return 11;
        case punctuation::RSHIFT:
        case punctuation::LSHIFT:
            return 13;
        case punctuation::MUL:
        case punctuation::DIV:
        case punctuation::MOD:
            return 15;
        case punctuation::ADD:
        case punctuation::SUB:
            return 14;
        case punctuation::BIN_AND:
            return 10;
        case punctuation::BIN_OR:
            return 8;
        case punctuation::BIN_XOR:
            return 9;
        case punctuation::BIN_NOT:
        case punctuation::LOGIC_NOT:
            return 16;
        case punctuation::COLON:
        case punctuation::QUESTION_MARK:
            return 5;
        default:
            return 0;
        }
    }

    bool IsUnaryOperator(const int op)
    {
        return op == punctuation::LOGIC_NOT || op == punctuation::BIN_NOT;
    }

    // StripDoubleQuotes
    std::string StripDoubleQuotes(std::string str)
    {
        if (!str.empty() && str.front() == '"')
            str.erase(0, 1);
        if (!str.empty() && str.back() == '"')
            str.pop_back();

        return str;
    }

    // PC_ConvertPath: repeated separators count as one and every separator becomes a backslash
    std::string ConvertPath(const std::string& path)
    {
        std::string result;
        result.reserve(path.size());
        for (const auto c : path)
        {
            const auto isSeparator = c == '/' || c == '\\';
            if (isSeparator && !result.empty() && result.back() == '\\')
                continue;
            result += isSeparator ? '\\' : c;
        }

        return result;
    }

    // Arithmetic of the game's 32 bit integers, which wraps around
    std::int32_t Wrap(const std::uint32_t value)
    {
        return static_cast<std::int32_t>(value);
    }

    std::uint32_t Bits(const std::int32_t value)
    {
        return static_cast<std::uint32_t>(value);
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

MenuPrecompiler::MenuPrecompiler(const std::string& fileName, const std::string& text, IncludeOpener includeOpener)
    : m_include_opener(std::move(includeOpener)),
      m_next_script_id(0u),
      m_skip(0),
      m_has_last_token(false),
      m_error(false)
{
    m_scripts.emplace_back(Script{.m_script = std::make_unique<MenuScript>(fileName, text), .m_id = m_next_script_id++});
}

MenuPrecompiler::~MenuPrecompiler() = default;

void MenuPrecompiler::AddDefine(const std::string& name)
{
    m_defines[name] = Define();
}

std::optional<std::string> menu::t5::SanitizeFileName(const std::string& fileName)
{
    // The game's buffer for the name
    constexpr auto MAX_SANITIZED_NAME_SIZE = 256uz;

    const auto isSeparator = [](const char c)
    {
        return c == '/' || c == '\\';
    };

    auto i = 0uz;
    while (i < fileName.size() && isSeparator(fileName[i]))
        i++;

    std::string result;
    for (; i < fileName.size(); i++)
    {
        const auto c = fileName[i];
        const auto hasNext = i + 1 < fileName.size();

        // FS_IsBackupSubStr
        if ((c == '.' || c == ':') && hasNext && fileName[i + 1] == c)
            return std::nullopt;

        if (c == '.' && (!hasNext || isSeparator(fileName[i + 1])))
            continue;

        if (result.size() + 1 >= MAX_SANITIZED_NAME_SIZE)
            return std::nullopt;

        if (isSeparator(c))
        {
            // A dropped dot can leave two separators next to each other ("ui/./a")
            if (result.empty() || result.back() != '/')
                result += '/';
            while (i + 1 < fileName.size() && isSeparator(fileName[i + 1]))
                i++;
        }
        else
            result += c;
    }

    // A dropped dot can leave a separator at the start ("./ui"), which the game's path appends to its folder
    if (!result.empty() && result.front() == '/')
        result.erase(0, 1);

    if (result.empty() || result.find(':') != std::string::npos)
        return std::nullopt;

    return result;
}

std::optional<std::string> MenuPrecompiler::ReadFile(const std::string& path) const
{
    const auto sanitizedPath = SanitizeFileName(path);
    if (!sanitizedPath)
        return std::nullopt;

    return m_include_opener(*sanitizedPath);
}

const std::string& MenuPrecompiler::GetFileName() const
{
    return m_scripts.back().m_script->GetFileName();
}

int MenuPrecompiler::GetLine() const
{
    return m_scripts.back().m_script->GetLine();
}

bool MenuPrecompiler::HasError() const
{
    return m_error;
}

void MenuPrecompiler::Error(const std::string& message)
{
    // Once something failed the game stops reading, so only the first error is meaningful
    if (m_error)
        return;

    m_error = true;
    con::error("{}:{}: {}", GetFileName(), GetLine(), message);
}

void MenuPrecompiler::Warning(const std::string& message) const
{
    con::warn("{}:{}: {}", GetFileName(), GetLine(), message);
}

unsigned MenuPrecompiler::CurrentScriptId() const
{
    return m_scripts.back().m_id;
}

// =========================================================
// Reading tokens
// =========================================================

bool MenuPrecompiler::ReadSourceToken(ScriptToken& token)
{
    if (m_error)
        return false;

    while (m_tokens.empty())
    {
        auto& script = *m_scripts.back().m_script;
        if (script.ReadToken(token))
        {
            ResetExpansionTracking();
            return true;
        }

        if (script.HasError())
        {
            m_error = true;
            return false;
        }

        // The conditional blocks a file opened end with it. The game only closes them when it read the whole file,
        // which is not the case when comments were removed from it: then the blocks stay open for the including file.
        if (script.EndOfScript())
        {
            while (true)
            {
                auto owns = false;
                if (!CurrentScriptOwnsLastIndent(owns))
                    return false;
                if (!owns)
                    break;

                Warning("missing #endif");
                std::optional<IndentType> type;
                Skip skip;
                PopIndent(type, skip);
            }
        }

        if (m_scripts.size() <= 1)
            return false;

        const auto scriptId = CurrentScriptId();
        auto leaked = false;
        for (auto& indent : m_indents)
        {
            if (indent.m_script_id == scriptId && !indent.m_leaked)
            {
                indent.m_leaked = true;
                indent.m_leaked_before_script_id = m_next_script_id;
                leaked = true;
            }
        }
        if (leaked)
            Warning("missing #endif. The game leaves the conditional block open after the end of the file because the file contains comments, "
                    "so it also applies to the file that included it and no #endif can close it anymore");

        m_scripts.pop_back();
    }

    token = std::move(m_tokens.back());
    m_tokens.pop_back();
    return true;
}

void MenuPrecompiler::UnreadSourceToken(const ScriptToken& token)
{
    m_tokens.emplace_back(token);
}

bool MenuPrecompiler::ReadLineTokens(ScriptToken& token, const bool expandDefines)
{
    // PC_ReadLine: a backslash continues the line
    auto crossLine = 0;
    while (true)
    {
        while (true)
        {
            if (!ReadSourceToken(token))
                return false;

            if (token.m_lines_crossed > crossLine)
            {
                UnreadSourceToken(token);
                return false;
            }

            if (token.m_type != MenuTokenType::NAME || !expandDefines)
                break;

            const auto* define = FindDefine(token.m_string);
            if (!define)
                break;

            if (!ExpandDefineIntoSource(token, *define))
                return false;
        }

        if (!token.Is("\\"))
            return true;

        crossLine = 1;
    }
}

bool MenuPrecompiler::CheckTokenString(const char* str)
{
    ScriptToken token;
    if (!ReadPrecompilerToken(token))
        return false;

    if (token.Is(str))
        return true;

    UnreadSourceToken(token);
    return false;
}

bool MenuPrecompiler::ReadPrecompilerToken(ScriptToken& token)
{
    // PC_ReadToken
    while (true)
    {
        do
        {
            while (true)
            {
                if (!ReadSourceToken(token))
                    return false;

                if (token.m_type == MenuTokenType::PUNCTUATION && token.Is("#"))
                {
                    if (!ReadDirective())
                        return false;
                    continue;
                }

                if (token.m_type == MenuTokenType::PUNCTUATION && token.Is("$"))
                {
                    if (!ReadDollarDirective())
                        return false;
                    continue;
                }

                break;
            }
        } while (m_skip > 0);

        // Strings that follow each other are concatenated, also when they come from macros
        if (token.m_type == MenuTokenType::STRING)
        {
            if (m_concatenation_depth >= MAX_CONCATENATED_STRINGS)
            {
                Error(std::format("more than {} strings follow each other, the game would run out of stack space reading them", MAX_CONCATENATED_STRINGS));
                return false;
            }

            ScriptToken nextToken;
            m_concatenation_depth++;
            const auto readNextToken = ReadPrecompilerToken(nextToken);
            m_concatenation_depth--;

            if (readNextToken)
            {
                if (nextToken.m_type == MenuTokenType::STRING)
                {
                    // Strings always keep their opening quote and one more character, see MenuScript::ReadString
                    if (token.m_string.size() < 2u || nextToken.m_string.empty())
                    {
                        Error("can't concatenate a string without content");
                        return false;
                    }

                    token.m_string.pop_back();
                    if (token.m_string.size() + nextToken.m_string.size() >= MAX_TOKEN)
                    {
                        Error(std::format("string longer than MAX_TOKEN {}", MAX_TOKEN));
                        return false;
                    }

                    token.m_string.append(nextToken.m_string, 1);
                }
                else
                    UnreadSourceToken(nextToken);
            }
            else if (m_error)
                return false;
        }

        if (token.m_type != MenuTokenType::NAME)
            break;

        const auto* define = FindDefine(token.m_string);
        if (!define)
            break;

        if (!ExpandDefineIntoSource(token, *define))
            return false;
    }

    m_last_token = token;
    m_has_last_token = true;
    return true;
}

namespace
{
    MenuToken ToMenuToken(const ScriptToken& token)
    {
        MenuToken result;
        result.m_type = token.m_type;
        result.m_subtype = token.m_subtype;
        result.m_int_value = static_cast<int>(token.m_int_value);
        result.m_float_value = NarrowToFloat(token.m_float_value);
        result.m_string = token.m_type == MenuTokenType::STRING ? StripDoubleQuotes(token.m_string) : token.m_string;
        return result;
    }
} // namespace

bool MenuPrecompiler::ReadToken(MenuToken& token)
{
    ScriptToken scriptToken;
    if (!ReadPrecompilerToken(scriptToken))
        return false;

    token = ToMenuToken(scriptToken);
    return true;
}

bool MenuPrecompiler::ReadLine(MenuToken& token)
{
    ScriptToken scriptToken;
    if (!ReadLineTokens(scriptToken, true))
        return false;

    token = ToMenuToken(scriptToken);
    return true;
}

void MenuPrecompiler::UnreadLastToken()
{
    if (m_has_last_token)
        UnreadSourceToken(m_last_token);
}

// =========================================================
// Macros
// =========================================================

const MenuPrecompiler::Define* MenuPrecompiler::FindDefine(const std::string& name) const
{
    const auto existing = m_defines.find(name);
    return existing != m_defines.end() ? &existing->second : nullptr;
}

bool MenuPrecompiler::ReadDefineParameters(const std::string& name, const Define& define, std::vector<std::vector<ScriptToken>>& parameters)
{
    // PC_ReadDefineParms. The arguments are read as they are, without expanding macros or running directives.
    ScriptToken token;
    if (!ReadSourceToken(token))
    {
        Error(std::format("define {} missing parms", name));
        return false;
    }

    const auto parameterCount = define.m_parameters.size();
    if (parameterCount > MAX_DEFINE_PARAMETERS)
    {
        Error(std::format("define with more than {} parameters", MAX_DEFINE_PARAMETERS));
        return false;
    }

    parameters.assign(parameterCount, {});
    if (!token.Is("("))
    {
        UnreadSourceToken(token);
        Error(std::format("define {} missing parms", name));
        return false;
    }

    auto done = false;
    auto parameterIndex = 0uz;
    auto indent = 0;
    while (!done)
    {
        if (parameterIndex >= MAX_DEFINE_PARAMETERS)
        {
            Error(std::format("define {} with too many parms", name));
            return false;
        }

        // The game only warns, but stops reading the file
        if (parameterIndex >= parameterCount)
        {
            Error(std::format("define {} has too many parms", name));
            return false;
        }

        auto lastComma = true;
        while (true)
        {
            if (!ReadSourceToken(token))
            {
                Error(std::format("define {} incomplete", name));
                return false;
            }

            if (token.Is(",") && indent == 0)
            {
                if (lastComma)
                    Warning("too many comma's");
                break;
            }

            lastComma = false;
            if (token.Is("("))
                indent++;
            else if (token.Is(")"))
            {
                if (indent == 0)
                {
                    if (parameters[parameterCount - 1].empty())
                        Warning(std::format("too few define parms to {}", name));
                    done = true;
                    break;
                }

                indent--;
            }

            if (parameterIndex < parameterCount)
                parameters[parameterIndex].emplace_back(token);
        }

        parameterIndex++;
    }

    return true;
}

bool MenuPrecompiler::StringizeTokens(const std::vector<ScriptToken>& tokens, ScriptToken& result)
{
    result = ScriptToken();
    result.m_type = MenuTokenType::STRING;
    result.m_string = "\"";
    for (const auto& token : tokens)
        result.m_string += token.m_string;
    result.m_string += '"';

    // The game cuts the result at the size of its token buffer, which can overflow it
    if (result.m_string.size() >= MAX_TOKEN)
        return false;

    result.m_subtype = static_cast<int>(result.m_string.size());
    return true;
}

bool MenuPrecompiler::MergeTokens(ScriptToken& first, const ScriptToken& second)
{
    // PC_MergeTokens: names merge with names and numbers, strings with strings
    if (first.m_type == MenuTokenType::NAME && (second.m_type == MenuTokenType::NAME || second.m_type == MenuTokenType::NUMBER))
        first.m_string += second.m_string;
    else if (first.m_type == MenuTokenType::STRING && second.m_type == MenuTokenType::STRING)
    {
        // Strings always keep their opening quote and one more character, see MenuScript::ReadString
        if (first.m_string.size() < 2u || second.m_string.empty())
            return false;

        first.m_string.pop_back();
        first.m_string.append(second.m_string, 1);
    }
    else
        return false;

    // The game does not check the size of the merged token, it would overflow its token buffer
    if (first.m_string.size() >= MAX_TOKEN)
    {
        Error(std::format("merging tokens gives a token longer than MAX_TOKEN {}", MAX_TOKEN));
        return false;
    }

    return true;
}

bool MenuPrecompiler::ExpandDefine(const ScriptToken& defineToken, const Define& define, std::vector<ScriptToken>& result)
{
    // PC_ExpandDefine: the arguments replace the parameters as they are, the result is read again afterwards
    std::vector<std::vector<ScriptToken>> parameters;
    if (!define.m_parameters.empty() && !ReadDefineParameters(defineToken.m_string, define, parameters))
        return false;

    const auto findParameter = [&define](const std::string& name) -> std::optional<size_t>
    {
        const auto existing = std::ranges::find(define.m_parameters, name);
        if (existing == define.m_parameters.end())
            return std::nullopt;
        return static_cast<size_t>(existing - define.m_parameters.begin());
    };

    result.clear();
    for (auto i = 0uz; i < define.m_tokens.size(); i++)
    {
        const auto& defineBodyToken = define.m_tokens[i];
        const auto parameterIndex = defineBodyToken.m_type == MenuTokenType::NAME ? findParameter(defineBodyToken.m_string) : std::nullopt;
        if (parameterIndex)
        {
            // Arguments used more than once can grow without limit when macros pass them on
            if (!CheckPendingTokenCount(result.size() + parameters[*parameterIndex].size(), defineToken.m_string))
                return false;

            result.insert(result.end(), parameters[*parameterIndex].begin(), parameters[*parameterIndex].end());
            continue;
        }

        if (!defineBodyToken.Is("#"))
        {
            result.emplace_back(defineBodyToken);
            continue;
        }

        const auto stringizedParameter = i + 1 < define.m_tokens.size() ? findParameter(define.m_tokens[i + 1].m_string) : std::nullopt;
        if (!stringizedParameter)
        {
            Warning("stringizing operator without define parameter");
            continue;
        }

        i++;
        ScriptToken stringized;
        if (!StringizeTokens(parameters[*stringizedParameter], stringized))
        {
            Error("can't stringize tokens");
            return false;
        }

        result.emplace_back(std::move(stringized));
    }

    // Token pasting operators work on the result, so also on ones that came from arguments
    for (auto i = 0uz; i < result.size();)
    {
        if (i + 2 < result.size() && result[i + 1].m_string.starts_with("##"))
        {
            if (!MergeTokens(result[i], result[i + 2]))
            {
                Error(std::format("can't merge {} with {}", result[i].m_string, result[i + 2].m_string));
                return false;
            }

            result.erase(result.begin() + static_cast<std::ptrdiff_t>(i) + 1, result.begin() + static_cast<std::ptrdiff_t>(i) + 3);
        }
        else
            i++;
    }

    return true;
}

bool MenuPrecompiler::ExpandDefineIntoSource(const ScriptToken& defineToken, const Define& define)
{
    if (!CheckExpansionEnds(defineToken))
        return false;

    std::vector<ScriptToken> result;
    if (!ExpandDefine(defineToken, define, result))
        return false;

    if (!CheckPendingTokenCount(result.size(), defineToken.m_string))
        return false;

    // The first token of the result is read next
    m_tokens.insert(m_tokens.end(), std::make_move_iterator(result.rbegin()), std::make_move_iterator(result.rend()));
    return true;
}

bool MenuPrecompiler::CheckExpansionEnds(const ScriptToken& defineToken)
{
    // Without reading the file, the next expansions only depend on the tokens waiting to be read and the macros.
    // When an expansion of the same macro starts with the same of both again, the expansions repeat forever.
    // The tokens they give the menu parser repeat as well. The game reads a menu file up to its end and only stops
    // early at an error, so it either never finishes or fails then.
    if (m_has_cycle_state && m_cycle_state_version == m_state_version && m_cycle_define == defineToken.m_string && SameTokens(m_cycle_tokens, m_tokens))
    {
        Error(std::format("expanding {} never ends, it repeats itself without reading more of the file", defineToken.m_string));
        return false;
    }

    if (++m_expansions_without_source > MAX_EXPANSIONS_WITHOUT_SOURCE)
    {
        Error(std::format("expanding {} did not end after {} expansions without reading more of the file, the game would take hours for it",
                          defineToken.m_string,
                          MAX_EXPANSIONS_WITHOUT_SOURCE));
        return false;
    }

    // Brent's algorithm: the state to compare with moves forward after periods that double in length
    if (!m_has_cycle_state || ++m_cycle_steps >= m_cycle_period_limit)
    {
        if (m_has_cycle_state)
            m_cycle_period_limit *= 2u;

        m_has_cycle_state = true;
        m_cycle_define = defineToken.m_string;
        m_cycle_state_version = m_state_version;
        m_cycle_tokens = m_tokens;
        m_cycle_steps = 0u;
    }

    return true;
}

void MenuPrecompiler::ResetExpansionTracking()
{
    m_expansions_without_source = 0u;
    if (m_has_cycle_state)
    {
        m_has_cycle_state = false;
        m_cycle_tokens.clear();
        m_cycle_steps = 0u;
        m_cycle_period_limit = 1u;
    }
}

bool MenuPrecompiler::CheckPendingTokenCount(const size_t additionalTokens, const std::string& defineName)
{
    if (m_tokens.size() + additionalTokens > MAX_PENDING_TOKENS)
    {
        Error(std::format("expanding {} needs more than {} tokens at once, the game would run out of memory", defineName, MAX_PENDING_TOKENS));
        return false;
    }

    return true;
}

// =========================================================
// Conditional blocks
// =========================================================

void MenuPrecompiler::PushIndent(const IndentType type, const Skip skip)
{
    m_indents.emplace_back(Indent{.m_type = type, .m_skip = skip, .m_script_id = CurrentScriptId(), .m_leaked = false, .m_leaked_before_script_id = 0u});
    if (skip != Skip::NO)
        m_skip++;
}

bool MenuPrecompiler::CurrentScriptOwnsLastIndent(bool& owns)
{
    owns = false;
    if (m_indents.empty())
        return true;

    const auto& indent = m_indents.back();
    const auto scriptId = CurrentScriptId();
    if (!indent.m_leaked)
    {
        owns = indent.m_script_id == scriptId;
        return true;
    }

    // The game compares the address of the freed file that opened the block with the address of the current file.
    // Files that were already read when it was freed cannot have the same address, but later files can.
    if (scriptId >= indent.m_leaked_before_script_id)
    {
        Error("a conditional block that an included file left open reaches the end of a later file or one of its #else, #elif or #endif "
              "directives. Whether the game closes the block there depends on where it puts the later file in memory");
        return false;
    }

    return true;
}

bool MenuPrecompiler::PopIndent(std::optional<IndentType>& type, Skip& skip)
{
    // A block can only be closed by the file that opened it
    type.reset();
    skip = Skip::NO;

    auto owns = false;
    if (!CurrentScriptOwnsLastIndent(owns))
        return false;
    if (!owns)
        return true;

    type = m_indents.back().m_type;
    skip = m_indents.back().m_skip;
    if (skip != Skip::NO)
        m_skip--;
    m_indents.pop_back();
    return true;
}

// =========================================================
// Directives
// =========================================================

bool MenuPrecompiler::ReadDirective()
{
    m_state_version++;

    ScriptToken token;
    if (!ReadSourceToken(token))
    {
        Error("found # without name");
        return false;
    }

    if (token.m_lines_crossed > 0)
    {
        UnreadSourceToken(token);
        Error("found # at end of line");
        return false;
    }

    if (token.m_type == MenuTokenType::NAME)
    {
        const auto& name = token.m_string;
        if (name == "if")
            return DirectiveIf();
        if (name == "ifdef")
            return DirectiveIfDef(IndentType::IFDEF);
        if (name == "ifndef")
            return DirectiveIfDef(IndentType::IFNDEF);
        if (name == "elif")
            return DirectiveElif();
        if (name == "else")
            return DirectiveElse();
        if (name == "endif")
            return DirectiveEndif();
        if (name == "include")
            return DirectiveInclude();
        if (name == "define")
            return DirectiveDefine();
        if (name == "undef")
            return DirectiveUndef();
        if (name == "line")
        {
            Error("#line directive not supported");
            return false;
        }
        if (name == "error")
            return DirectiveError();
        if (name == "pragma")
            return DirectivePragma();
        if (name == "eval" || name == "evalfloat")
        {
            // The game evaluates the expression even in skipped blocks, where the number it produces is dropped.
            // Elsewhere menus would get random values: the game does not set the value of that number.
            const auto integer = name == "eval";
            std::int32_t intValue;
            double floatValue;
            if (!Evaluate(integer ? &intValue : nullptr, integer ? nullptr : &floatValue, integer))
                return false;

            if (m_skip > 0)
                return true;

            Error(std::format("#{} is not supported, the game does not set the value of the number it produces", name));
            return false;
        }
    }

    Error(std::format("unknown precompiler directive {}", token.m_string));
    return false;
}

bool MenuPrecompiler::ReadDollarDirective()
{
    ScriptToken token;
    if (!ReadSourceToken(token))
    {
        Error("found $ without name");
        return false;
    }

    if (token.m_lines_crossed > 0)
    {
        UnreadSourceToken(token);
        Error("found $ at end of line");
        return false;
    }

    if (token.m_type == MenuTokenType::NAME)
    {
        if (token.Is("evalint"))
            return DollarDirectiveEval(true);
        if (token.Is("evalfloat"))
            return DollarDirectiveEval(false);
    }

    UnreadSourceToken(token);
    Error(std::format("unknown precompiler directive {}", token.m_string));
    return false;
}

bool MenuPrecompiler::DirectiveInclude()
{
    if (m_skip > 0)
        return true;

    ScriptToken token;
    if (!ReadSourceToken(token) || token.m_lines_crossed > 0)
    {
        Error("#include without file name");
        return false;
    }

    std::string path;
    if (token.m_type == MenuTokenType::STRING)
        path = ConvertPath(StripDoubleQuotes(token.m_string));
    else if (token.m_type == MenuTokenType::PUNCTUATION && token.m_string.starts_with("<"))
    {
        while (ReadSourceToken(token))
        {
            if (token.m_lines_crossed > 0)
            {
                UnreadSourceToken(token);
                break;
            }

            if (token.m_type == MenuTokenType::PUNCTUATION && token.m_string.starts_with(">"))
                break;

            path += token.m_string;
        }

        if (m_error)
            return false;

        if (!token.m_string.starts_with(">"))
            Warning("#include missing trailing >");

        if (path.empty())
        {
            Error("#include without file name between < >");
            return false;
        }

        path = ConvertPath(path);
    }
    else
    {
        Error("#include without file name");
        return false;
    }

    if (path.size() > MAX_INCLUDE_PATH_LENGTH)
    {
        Error(std::format("the path of included file {} is longer than the {} characters the game supports", path, MAX_INCLUDE_PATH_LENGTH));
        return false;
    }

    auto text = ReadFile(path);
    if (!text)
    {
        Error(std::format("file {} not found", path));
        return false;
    }

    // PC_PushScript. The game reports the error and ignores the include.
    for (const auto& script : m_scripts)
    {
        if (utils::StringEqualsIgnoreCase(ConvertPath(script.m_script->GetFileName()), path))
        {
            Error(std::format("{} recursively included", path));
            return false;
        }
    }

    m_scripts.emplace_back(Script{.m_script = std::make_unique<MenuScript>(path, *text), .m_id = m_next_script_id++});
    return true;
}

bool MenuPrecompiler::DirectiveDefine()
{
    if (m_skip > 0)
        return true;

    ScriptToken token;
    if (!ReadLineTokens(token, false))
    {
        Error("#define without name");
        return false;
    }

    if (token.m_type != MenuTokenType::NAME)
    {
        UnreadSourceToken(token);
        Error(std::format("expected name after #define, found {}", token.m_string));
        return false;
    }

    const auto name = token.m_string;
    if (m_defines.contains(name))
        Warning(std::format("redefinition of {}", name));

    // The game adds the define before it reads its parameters and value
    m_defines[name] = Define();

    Define define;
    if (!ReadLineTokens(token, false))
        return !m_error;

    if (!token.m_white_space_before && token.Is("("))
    {
        if (!CheckTokenString(")"))
        {
            if (m_error)
                return false;

            while (true)
            {
                if (!ReadLineTokens(token, false))
                {
                    Error("expected define parameter");
                    return false;
                }

                if (token.m_type != MenuTokenType::NAME)
                {
                    Error("invalid define parameter");
                    return false;
                }

                if (std::ranges::find(define.m_parameters, token.m_string) != define.m_parameters.end())
                {
                    Error("two of the same define parameters");
                    return false;
                }

                define.m_parameters.emplace_back(token.m_string);
                if (!ReadLineTokens(token, false))
                {
                    Error("define parameters not terminated");
                    return false;
                }

                if (token.Is(")"))
                    break;

                if (!token.Is(","))
                {
                    Error("define not terminated");
                    return false;
                }
            }
        }

        if (!ReadLineTokens(token, false))
        {
            m_defines[name] = std::move(define);
            return !m_error;
        }
    }

    do
    {
        // The game removes the name of the define from its own value and reports it
        if (token.m_type == MenuTokenType::NAME && token.m_string == name)
        {
            Error("recursive define (removed recursion)");
            return false;
        }

        token.m_white_space_before = false;
        token.m_lines_crossed = 0;
        define.m_tokens.emplace_back(std::move(token));
    } while (ReadLineTokens(token, false));

    if (m_error)
        return false;

    if (!define.m_tokens.empty() && (define.m_tokens.front().Is("##") || define.m_tokens.back().Is("##")))
    {
        Error("define with misplaced ##");
        return false;
    }

    m_defines[name] = std::move(define);
    return true;
}

bool MenuPrecompiler::DirectiveUndef()
{
    if (m_skip > 0)
        return true;

    ScriptToken token;
    if (!ReadLineTokens(token, false))
    {
        Error("undef without name");
        return false;
    }

    if (token.m_type != MenuTokenType::NAME)
    {
        UnreadSourceToken(token);
        Error(std::format("expected name, found {}", token.m_string));
        return false;
    }

    m_defines.erase(token.m_string);
    return true;
}

bool MenuPrecompiler::DirectiveIfDef(const IndentType type)
{
    ScriptToken token;
    if (!ReadLineTokens(token, false))
    {
        Error("#ifdef without name");
        return false;
    }

    if (token.m_type != MenuTokenType::NAME)
    {
        UnreadSourceToken(token);
        Error(std::format("expected name after #ifdef, found {}", token.m_string));
        return false;
    }

    const auto isDefined = FindDefine(token.m_string) != nullptr;
    PushIndent(type, (type == IndentType::IFDEF) != isDefined ? Skip::YES : Skip::NO);
    return true;
}

bool MenuPrecompiler::DirectiveIf()
{
    // Like the game, the condition is evaluated in skipped blocks as well
    std::int32_t value;
    if (!Evaluate(&value, nullptr, true))
        return false;

    PushIndent(IndentType::IF, value == 0 ? Skip::YES : Skip::NO);
    return true;
}

bool MenuPrecompiler::DirectiveElif()
{
    std::optional<IndentType> type;
    Skip skip;
    if (!PopIndent(type, skip))
        return false;
    if (!type || *type == IndentType::ELSE)
    {
        Error("misplaced #elif");
        return false;
    }

    std::int32_t value;
    if (!Evaluate(&value, nullptr, true))
        return false;

    if (skip == Skip::YES)
        skip = value == 0 ? Skip::YES : Skip::NO;
    else
        skip = Skip::ALL_ELIFS;

    PushIndent(IndentType::ELIF, skip);
    return true;
}

bool MenuPrecompiler::DirectiveElse()
{
    std::optional<IndentType> type;
    Skip skip;
    if (!PopIndent(type, skip))
        return false;
    if (!type)
    {
        Error("misplaced #else");
        return false;
    }

    if (*type == IndentType::ELSE)
    {
        Error("#else after #else");
        return false;
    }

    PushIndent(IndentType::ELSE, skip != Skip::YES ? Skip::YES : Skip::NO);
    return true;
}

bool MenuPrecompiler::DirectiveEndif()
{
    std::optional<IndentType> type;
    Skip skip;
    if (!PopIndent(type, skip))
        return false;
    if (!type)
    {
        Error("misplaced #endif");
        return false;
    }

    return true;
}

bool MenuPrecompiler::DirectiveError()
{
    ScriptToken token;
    ReadSourceToken(token);
    if (m_skip > 0)
        return !m_error;

    Error(std::format("#error directive: {}", token.m_string));
    return false;
}

bool MenuPrecompiler::DirectivePragma()
{
    // Like the game, every pragma is ignored, even in skipped blocks
    Warning("#pragma directive not supported");

    ScriptToken token;
    while (ReadLineTokens(token, false))
    {
    }

    return !m_error;
}

bool MenuPrecompiler::DollarDirectiveEval(const bool integer)
{
    std::int32_t intValue = 0;
    double floatValue = 0.0;
    if (!DollarEvaluate(integer ? &intValue : nullptr, integer ? nullptr : &floatValue, integer))
        return false;

    // The game would write the C runtime's text for infinity or NaN into the menu. Values up to half a step above the largest
    // float still round down to it.
    if (!integer && !std::isfinite(NarrowToFloat(floatValue)))
    {
        Error("$evalfloat result is out of the range of a float");
        return false;
    }

    PushNumberToken(intValue, floatValue, integer);
    return true;
}

void MenuPrecompiler::PushNumberToken(const std::int32_t intValue, const double floatValue, const bool integer)
{
    // The number is written without sign and a minus token is put before negative ones.
    // Its value keeps the sign though, which the menu parser negates again.
    ScriptToken token;
    token.m_type = MenuTokenType::NUMBER;
    token.m_line = GetLine();
    if (integer)
    {
        token.m_string = std::format("{}", intValue == std::numeric_limits<std::int32_t>::min() ? intValue : std::abs(intValue));
        token.m_subtype = number::DECIMAL | number::INTEGER | number::LONG;
        token.m_int_value = static_cast<std::uint32_t>(intValue);
        token.m_float_value = static_cast<double>(intValue);
    }
    else
    {
        token.m_string = FormatTwoDecimalsLikeGame(NarrowToFloat(floatValue));
        token.m_subtype = number::DECIMAL | number::FLOAT | number::LONG;
        token.m_int_value =
            floatValue > -9223372036854775808.0 && floatValue < 9223372036854775808.0 ? static_cast<std::uint32_t>(static_cast<long long>(floatValue)) : 0u;
        token.m_float_value = floatValue;
    }
    UnreadSourceToken(token);

    if (integer ? intValue < 0 : floatValue < 0.0)
    {
        ScriptToken sign;
        sign.m_type = MenuTokenType::PUNCTUATION;
        sign.m_subtype = punctuation::SUB;
        sign.m_string = "-";
        sign.m_line = GetLine();
        UnreadSourceToken(sign);
    }
}

// =========================================================
// Evaluation
// =========================================================

bool MenuPrecompiler::Evaluate(std::int32_t* intValue, double* floatValue, const bool integer)
{
    // PC_Evaluate: the rest of the line with macros expanded
    if (intValue)
        *intValue = 0;
    if (floatValue)
        *floatValue = 0.0;

    ScriptToken token;
    if (!ReadLineTokens(token, true))
    {
        Error("no value after #if/#elif");
        return false;
    }

    std::vector<ScriptToken> tokens;
    auto defined = false;
    do
    {
        if (token.m_type == MenuTokenType::NAME)
        {
            if (defined)
            {
                defined = false;
                tokens.emplace_back(token);
            }
            else if (token.Is("defined"))
            {
                defined = true;
                tokens.emplace_back(token);
            }
            else
            {
                const auto* define = FindDefine(token.m_string);
                if (!define)
                {
                    Error(std::format("can't evaluate {}, not defined", token.m_string));
                    return false;
                }

                if (!ExpandDefineIntoSource(token, *define))
                    return false;
            }
        }
        else
        {
            if (token.m_type != MenuTokenType::NUMBER && token.m_type != MenuTokenType::PUNCTUATION)
            {
                Error(std::format("can't evaluate {}", token.m_string));
                return false;
            }

            tokens.emplace_back(token);
        }
    } while (ReadLineTokens(token, !defined));

    if (m_error)
        return false;

    return EvaluateTokens(tokens, intValue, floatValue, integer);
}

bool MenuPrecompiler::DollarEvaluate(std::int32_t* intValue, double* floatValue, const bool integer)
{
    // PC_DollarEvaluate: the tokens up to the closing parenthesis, the first token is taken as the opening one
    if (intValue)
        *intValue = 0;
    if (floatValue)
        *floatValue = 0.0;

    ScriptToken token;
    if (!ReadSourceToken(token))
    {
        Error("no leading ( after $evalint/$evalfloat");
        return false;
    }

    if (!ReadSourceToken(token))
    {
        Error("nothing to evaluate");
        return false;
    }

    std::vector<ScriptToken> tokens;
    auto indent = 1;
    auto defined = false;
    do
    {
        if (token.m_type == MenuTokenType::NAME)
        {
            if (defined)
            {
                defined = false;
                tokens.emplace_back(token);
            }
            else if (token.Is("defined"))
            {
                defined = true;
                tokens.emplace_back(token);
            }
            else
            {
                const auto* define = FindDefine(token.m_string);
                if (!define)
                {
                    Error(std::format("can't evaluate {}, not defined", token.m_string));
                    return false;
                }

                if (!ExpandDefineIntoSource(token, *define))
                    return false;
            }

            continue;
        }

        if (token.m_type != MenuTokenType::NUMBER && token.m_type != MenuTokenType::PUNCTUATION)
        {
            Error(std::format("can't evaluate {}", token.m_string));
            return false;
        }

        if (token.m_string.starts_with("("))
            indent++;
        else if (token.m_string.starts_with(")"))
            indent--;

        if (indent <= 0)
            break;

        tokens.emplace_back(token);
    } while (ReadSourceToken(token));

    if (m_error)
        return false;

    return EvaluateTokens(tokens, intValue, floatValue, integer);
}

bool MenuPrecompiler::EvaluateTokens(const std::vector<ScriptToken>& tokens, std::int32_t* intValue, double* floatValue, const bool integer)
{
    // PC_EvaluateTokens: values and operators are collected, then the operator with the highest priority in the
    // innermost parentheses is applied until none is left. Operators of the same priority are applied from left to right.
    struct Value
    {
        std::int32_t m_int_value;
        double m_float_value;
    };

    struct Operator
    {
        int m_operator;
        int m_priority;
        int m_parentheses;
    };

    if (intValue)
        *intValue = 0;
    if (floatValue)
        *floatValue = 0.0;

    std::vector<Value> values;
    std::vector<Operator> operators;
    auto parentheses = 0;
    auto lastWasValue = false;
    auto negativeValue = false;

    const auto addValue = [&](const std::int32_t i, const double f)
    {
        if (values.size() >= MAX_EVALUATION_VALUES)
        {
            Error("out of value space");
            return false;
        }

        values.emplace_back(Value{.m_int_value = i, .m_float_value = f});
        return true;
    };

    for (auto i = 0uz; i < tokens.size(); i++)
    {
        const auto& token = tokens[i];
        switch (token.m_type)
        {
        case MenuTokenType::NUMBER:
            if (lastWasValue)
            {
                Error("syntax error in #if/#elif");
                return false;
            }

            if (negativeValue)
            {
                if (!addValue(Wrap(0u - token.m_int_value), -token.m_float_value))
                    return false;
            }
            else if (!addValue(Wrap(token.m_int_value), token.m_float_value))
                return false;

            lastWasValue = true;
            negativeValue = false;
            break;

        case MenuTokenType::NAME:
        {
            if (lastWasValue || negativeValue)
            {
                Error("syntax error in #if/#elif");
                return false;
            }

            if (!token.Is("defined"))
            {
                Error(std::format("undefined name {} in #if/#elif", token.m_string));
                return false;
            }

            // The game reads past the end here
            if (++i >= tokens.size())
            {
                Error("defined without name in #if/#elif; got end-of-file");
                return false;
            }

            auto brace = false;
            if (tokens[i].Is("("))
            {
                brace = true;
                i++;
            }

            if (i >= tokens.size() || tokens[i].m_type != MenuTokenType::NAME)
            {
                Error(std::format("defined without name in #if/#elif; got {}", i < tokens.size() ? tokens[i].m_string : "end-of-file"));
                return false;
            }

            const auto isDefined = FindDefine(tokens[i].m_string) != nullptr;
            if (!addValue(isDefined ? 1 : 0, isDefined ? 1.0 : 0.0))
                return false;

            if (brace && (++i >= tokens.size() || !tokens[i].Is(")")))
            {
                Error("defined without ) in #if/#elif");
                return false;
            }

            lastWasValue = true;
            break;
        }

        case MenuTokenType::PUNCTUATION:
        {
            const auto op = token.m_subtype;
            if (negativeValue)
            {
                Error("misplaced minus sign in #if/#elif");
                return false;
            }

            if (op == punctuation::PARENTHESES_OPEN)
            {
                parentheses++;
                break;
            }

            if (op == punctuation::PARENTHESES_CLOSE)
            {
                if (--parentheses < 0)
                {
                    Error("too many ) in #if/#elsif");
                    return false;
                }
                break;
            }

            if (!integer
                && (op == punctuation::BIN_NOT || op == punctuation::MOD || op == punctuation::RSHIFT || op == punctuation::LSHIFT || op == punctuation::BIN_AND
                    || op == punctuation::BIN_OR || op == punctuation::BIN_XOR))
            {
                Error(std::format("illigal operator {} on floating point operands", token.m_string));
                return false;
            }

            switch (op)
            {
            case punctuation::LOGIC_AND:
            case punctuation::LOGIC_OR:
            case punctuation::LOGIC_GEQ:
            case punctuation::LOGIC_LEQ:
            case punctuation::LOGIC_EQ:
            case punctuation::LOGIC_UNEQ:
            case punctuation::RSHIFT:
            case punctuation::LSHIFT:
            case punctuation::MUL:
            case punctuation::DIV:
            case punctuation::MOD:
            case punctuation::ADD:
            case punctuation::BIN_AND:
            case punctuation::BIN_OR:
            case punctuation::BIN_XOR:
            case punctuation::LOGIC_GREATER:
            case punctuation::LOGIC_LESS:
            case punctuation::COLON:
            case punctuation::QUESTION_MARK:
                if (!lastWasValue)
                {
                    Error(std::format("operator {} after operator in #if/#elif", token.m_string));
                    return false;
                }
                break;

            case punctuation::INC:
            case punctuation::DEC:
                // The game reports this but continues with an operator it cannot apply
                Error("++ or -- used in #if/#elif");
                return false;

            case punctuation::SUB:
                if (!lastWasValue)
                    negativeValue = true;
                break;

            case punctuation::BIN_NOT:
            case punctuation::LOGIC_NOT:
                if (lastWasValue)
                {
                    Error("! or ~ after value in #if/#elif");
                    return false;
                }
                break;

            default:
                Error(std::format("invalid operator {} in #if/#elif", token.m_string));
                return false;
            }

            if (!negativeValue)
            {
                if (operators.size() >= MAX_EVALUATION_OPERATORS)
                {
                    Error("out of operator space");
                    return false;
                }

                operators.emplace_back(Operator{.m_operator = op, .m_priority = OperatorPriority(op), .m_parentheses = parentheses});
                lastWasValue = false;
            }
            break;
        }

        default:
            Error(std::format("unknown {} in #if/#elif", token.m_string));
            return false;
        }
    }

    if (!lastWasValue)
    {
        Error("trailing operator in #if/#elif");
        return false;
    }

    if (parentheses)
    {
        Error("too many ( in #if/#elif");
        return false;
    }

    auto gotQuestionMarkValue = false;
    std::int32_t questionMarkIntValue = 0;
    double questionMarkFloatValue = 0.0;
    while (!operators.empty())
    {
        auto valueIndex = 0uz;
        auto operatorIndex = 0uz;
        for (; operatorIndex + 1 < operators.size(); operatorIndex++)
        {
            const auto& current = operators[operatorIndex];
            const auto& next = operators[operatorIndex + 1];
            if (current.m_parentheses > next.m_parentheses || (current.m_parentheses == next.m_parentheses && current.m_priority >= next.m_priority))
                break;

            if (!IsUnaryOperator(current.m_operator))
                valueIndex++;

            if (valueIndex >= values.size())
            {
                Error("mising values in #if/#elif");
                return false;
            }
        }

        const auto op = operators[operatorIndex].m_operator;
        if (valueIndex >= values.size() || (!IsUnaryOperator(op) && op != punctuation::QUESTION_MARK && valueIndex + 1 >= values.size()))
        {
            // The game would read past its values
            Error("mising values in #if/#elif");
            return false;
        }

        auto& v1 = values[valueIndex];
        const auto& v2 = valueIndex + 1 < values.size() ? values[valueIndex + 1] : v1;
        switch (op)
        {
        case punctuation::LOGIC_AND:
            v1.m_int_value = v1.m_int_value && v2.m_int_value;
            v1.m_float_value = v1.m_float_value != 0.0 && v2.m_float_value != 0.0;
            break;
        case punctuation::LOGIC_OR:
            v1.m_int_value = v1.m_int_value || v2.m_int_value;
            v1.m_float_value = v1.m_float_value != 0.0 || v2.m_float_value != 0.0;
            break;
        case punctuation::LOGIC_GEQ:
            v1.m_int_value = v1.m_int_value >= v2.m_int_value;
            v1.m_float_value = v1.m_float_value >= v2.m_float_value;
            break;
        case punctuation::LOGIC_LEQ:
            v1.m_int_value = v1.m_int_value <= v2.m_int_value;
            v1.m_float_value = v1.m_float_value <= v2.m_float_value;
            break;
        case punctuation::LOGIC_EQ:
            v1.m_int_value = v1.m_int_value == v2.m_int_value;
            v1.m_float_value = v1.m_float_value == v2.m_float_value;
            break;
        case punctuation::LOGIC_UNEQ:
            v1.m_int_value = v1.m_int_value != v2.m_int_value;
            v1.m_float_value = v1.m_float_value != v2.m_float_value;
            break;
        case punctuation::RSHIFT:
            // x86 only uses the low 5 bits of the shift count
            v1.m_int_value >>= v2.m_int_value & 31;
            break;
        case punctuation::LSHIFT:
            v1.m_int_value = Wrap(Bits(v1.m_int_value) << (v2.m_int_value & 31));
            break;
        case punctuation::MUL:
            v1.m_int_value = Wrap(Bits(v1.m_int_value) * Bits(v2.m_int_value));
            v1.m_float_value *= v2.m_float_value;
            break;
        case punctuation::DIV:
            if (!v2.m_int_value || v2.m_float_value == 0.0)
            {
                Error("divide by zero in #if/#elif");
                return false;
            }
            if (v1.m_int_value == std::numeric_limits<std::int32_t>::min() && v2.m_int_value == -1)
            {
                Error("integer overflow in division in #if/#elif, the game crashes on it");
                return false;
            }
            v1.m_int_value /= v2.m_int_value;
            v1.m_float_value /= v2.m_float_value;
            break;
        case punctuation::MOD:
            if (!v2.m_int_value)
            {
                Error("divide by zero in #if/#elif");
                return false;
            }
            if (v1.m_int_value == std::numeric_limits<std::int32_t>::min() && v2.m_int_value == -1)
            {
                Error("integer overflow in division in #if/#elif, the game crashes on it");
                return false;
            }
            v1.m_int_value %= v2.m_int_value;
            break;
        case punctuation::ADD:
            v1.m_int_value = Wrap(Bits(v1.m_int_value) + Bits(v2.m_int_value));
            v1.m_float_value += v2.m_float_value;
            break;
        case punctuation::SUB:
            v1.m_int_value = Wrap(Bits(v1.m_int_value) - Bits(v2.m_int_value));
            v1.m_float_value -= v2.m_float_value;
            break;
        case punctuation::BIN_AND:
            v1.m_int_value &= v2.m_int_value;
            break;
        case punctuation::BIN_OR:
            v1.m_int_value |= v2.m_int_value;
            break;
        case punctuation::BIN_XOR:
            v1.m_int_value ^= v2.m_int_value;
            break;
        case punctuation::BIN_NOT:
            v1.m_int_value = ~v1.m_int_value;
            break;
        case punctuation::LOGIC_NOT:
            v1.m_int_value = v1.m_int_value == 0;
            v1.m_float_value = v1.m_float_value == 0.0;
            break;
        case punctuation::LOGIC_GREATER:
            v1.m_int_value = v1.m_int_value > v2.m_int_value;
            v1.m_float_value = v1.m_float_value > v2.m_float_value;
            break;
        case punctuation::LOGIC_LESS:
            v1.m_int_value = v1.m_int_value < v2.m_int_value;
            v1.m_float_value = v1.m_float_value < v2.m_float_value;
            break;
        case punctuation::COLON:
            if (!gotQuestionMarkValue)
            {
                Error(": without ? in #if/#elif");
                return false;
            }
            if (integer)
            {
                if (!questionMarkIntValue)
                    v1.m_int_value = v2.m_int_value;
            }
            else if (questionMarkFloatValue == 0.0)
                v1.m_float_value = v2.m_float_value;
            gotQuestionMarkValue = false;
            break;
        case punctuation::QUESTION_MARK:
            if (gotQuestionMarkValue)
            {
                Error("? after ? in #if/#elif");
                return false;
            }
            questionMarkIntValue = v1.m_int_value;
            questionMarkFloatValue = v1.m_float_value;
            gotQuestionMarkValue = true;
            break;
        default:
            break;
        }

        // A binary operator removes its second value, the question mark its condition
        if (!IsUnaryOperator(op))
        {
            const auto removedIndex = op != punctuation::QUESTION_MARK ? valueIndex + 1 : valueIndex;
            values.erase(values.begin() + static_cast<std::ptrdiff_t>(removedIndex));
        }
        operators.erase(operators.begin() + static_cast<std::ptrdiff_t>(operatorIndex));
    }

    if (!values.empty())
    {
        if (intValue)
            *intValue = values.front().m_int_value;
        if (floatValue)
            *floatValue = values.front().m_float_value;
    }

    return true;
}
