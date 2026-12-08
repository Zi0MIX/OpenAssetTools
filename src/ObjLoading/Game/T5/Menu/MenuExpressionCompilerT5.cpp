#include "MenuExpressionCompilerT5.h"

#include "Game/T5/Menu/MenuScriptT5.h"
#include "Game/T5/MenuConstantsT5.h"
#include "Utils/StringUtils.h"

#include <cctype>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <format>
#include <optional>
#include <unordered_map>
#include <vector>

using namespace T5;
using namespace menu::t5;

namespace
{
    // Fixed sizes of the engine's conversion buffers
    constexpr auto MAX_RPN_ENTRIES = 150uz;
    constexpr auto MAX_TOKEN_LENGTH = 1023uz;

    constexpr int OPERATOR_NOOP = 0;
    constexpr int OPERATOR_RIGHT_PAREN = 1;
    constexpr int OPERATOR_MINUS = 6;
    constexpr int OPERATOR_UNARY_MINUS = 7;
    constexpr int OPERATOR_NOT = 8;
    constexpr int OPERATOR_LEFT_PAREN = 17;
    constexpr int OPERATOR_COMMA = 18;
    constexpr int OPERATOR_BIT_NOT = 21;
    constexpr int OPERATOR_COUNT = static_cast<int>(std::extent_v<decltype(g_expOperatorNames)>);

    enum class ExpressionTokenType : std::uint8_t
    {
        UNKNOWN,
        NUMBER,
        STRING,
        NAME,
        HASH,
        PUNCTUATION,
    };

    struct ExpressionToken
    {
        ExpressionTokenType m_type = ExpressionTokenType::UNKNOWN;
        std::string m_value;
    };

    // Multi character punctuation the expression tokenizer recognizes
    constexpr const char* EXPRESSION_PUNCTUATION[]{
        "+=",
        "-=",
        "*=",
        "/=",
        "&=",
        "|=",
        "++",
        "--",
        "&&",
        "||",
        "<=",
        ">=",
        "==",
        "!=",
        "<<",
        ">>",
    };

    // Engine reads text as signed chars: all bytes outside of ASCII count as white space
    bool IsExpressionWhiteSpace(const char c)
    {
        return static_cast<signed char>(c) <= ' ';
    }

    bool IsAsciiDigit(const char c)
    {
        return c >= '0' && c <= '9';
    }

    bool IsAsciiLetter(const char c)
    {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
    }

    /**
     * \brief The engine's general purpose text tokenizer in the configuration the expression parser uses:
     * not space delimited, no negative number literals and no line breaks.
     */
    class ExpressionLexer
    {
    public:
        explicit ExpressionLexer(const std::string& text)
            : m_text(text),
              m_pos(0)
        {
        }

        // Returns the next token. Its type is UNKNOWN at the end of the text or at a line break.
        ExpressionToken Next()
        {
            ExpressionToken token;

            while (true)
            {
                auto newLines = 0;
                if (!SkipWhiteSpace(newLines))
                    return token;
                if (newLines > 0)
                    return token;

                if (CharAt(0) == '/' && CharAt(1) == '/')
                {
                    while (CharAt(0) && CharAt(0) != '\n')
                        m_pos++;
                    continue;
                }

                if (CharAt(0) == '/' && CharAt(1) == '*')
                {
                    while (CharAt(0) && (CharAt(0) != '*' || CharAt(1) != '/'))
                        m_pos++;
                    if (CharAt(0))
                        m_pos += 2;
                    continue;
                }

                break;
            }

            auto c = CharAt(0);
            if (c == '"')
            {
                m_pos++;
                while (true)
                {
                    auto ch = CharAt(0);
                    m_pos++;
                    if (ch == '\\' && (CharAt(0) == '"' || CharAt(0) == '\\'))
                    {
                        ch = CharAt(0);
                        m_pos++;
                    }
                    else if (ch == '"' || ch == '\0')
                    {
                        if (ch == '\0')
                            m_pos--;
                        token.m_type = ExpressionTokenType::STRING;
                        return token;
                    }

                    Append(token, ch);
                }
            }

            if (c == '\xFF')
            {
                // Unreachable in the engine since such bytes are skipped as white space, kept for completeness
                m_pos++;
                while (true)
                {
                    const auto ch = CharAt(0);
                    if (ch)
                        m_pos++;
                    if (ch == '\xFF' || ch == '\0')
                        break;
                    Append(token, ch);
                }

                token.m_type = ExpressionTokenType::HASH;
                return token;
            }

            if (IsAsciiDigit(c) || (c == '.' && IsAsciiDigit(CharAt(1))))
            {
                do
                {
                    Append(token, c);
                    c = Advance();
                } while (IsAsciiDigit(c) || c == '.');

                if (c == 'e' || c == 'E')
                {
                    Append(token, c);
                    c = Advance();
                    if (c == '-' || c == '+')
                    {
                        Append(token, c);
                        c = Advance();
                    }

                    do
                    {
                        Append(token, c);
                        if (c)
                            c = Advance();
                    } while (IsAsciiDigit(c));
                }

                token.m_type = ExpressionTokenType::NUMBER;
                return token;
            }

            if (IsAsciiLetter(c) || c == '_' || c == '/' || c == '\\')
            {
                do
                {
                    Append(token, c);
                    c = Advance();
                } while (IsAsciiLetter(c) || c == '_' || IsAsciiDigit(c));

                token.m_type = ExpressionTokenType::NAME;
                return token;
            }

            token.m_type = ExpressionTokenType::PUNCTUATION;
            for (const auto* punctuation : EXPRESSION_PUNCTUATION)
            {
                const auto len = std::strlen(punctuation);
                if (m_text.compare(m_pos, len, punctuation) == 0)
                {
                    token.m_value = punctuation;
                    m_pos += len;
                    return token;
                }
            }

            token.m_value = std::string(1, c);
            m_pos++;
            return token;
        }

    private:
        // Moves to the next character and returns it
        char Advance()
        {
            m_pos++;
            return CharAt(0);
        }

        [[nodiscard]] char CharAt(const size_t offset) const
        {
            const auto pos = m_pos + offset;
            return pos < m_text.size() ? m_text[pos] : '\0';
        }

        bool SkipWhiteSpace(int& newLines)
        {
            newLines = 0;
            while (true)
            {
                const auto c = CharAt(0);
                if (!IsExpressionWhiteSpace(c))
                    return true;
                if (c == '\0')
                    return false;
                if (c == '\n')
                    newLines++;
                m_pos++;
            }
        }

        static void Append(ExpressionToken& token, const char c)
        {
            if (token.m_value.size() < MAX_TOKEN_LENGTH)
                token.m_value.push_back(c);
        }

        const std::string& m_text;
        size_t m_pos;
    };

    struct ExpressionEntry
    {
        bool m_is_operand;
        int m_operator;
        Operand m_operand;
    };

    int ParseOperatorToken(const std::string& token)
    {
        for (auto op = 0; op < OPERATOR_COUNT; op++)
        {
            if (utils::StringEqualsIgnoreCase(token, g_expOperatorNames[op]))
                return op;
        }

        return MenuExpressionCompiler::GetFunctionOperatorCode(token);
    }

    int Precedence(const int op)
    {
        return g_expOperatorPrecedence[op];
    }

    // Converts the infix entries to RPN with the engine's precedence rules
    bool MakeRpn(const std::vector<ExpressionEntry>& entries, std::vector<expressionRpn>& program, std::string& errorMessage)
    {
        std::vector<int> operators;

        const auto emitOperator = [&program, &operators]
        {
            expressionRpn rpn{};
            rpn.type = RPN_CMD_IDX;
            rpn.data.cmdIdx = operators.back();
            operators.pop_back();
            program.emplace_back(rpn);
        };

        for (const auto& entry : entries)
        {
            if (entry.m_is_operand)
            {
                expressionRpn rpn{};
                rpn.type = RPN_CONSTANT;
                rpn.data.constant = entry.m_operand;
                program.emplace_back(rpn);
            }
            else if (entry.m_operator == OPERATOR_LEFT_PAREN || entry.m_operator >= OPERATOR_COUNT)
            {
                operators.emplace_back(entry.m_operator);
            }
            else if (entry.m_operator == OPERATOR_RIGHT_PAREN)
            {
                while (!operators.empty() && operators.back() != OPERATOR_LEFT_PAREN && operators.back() < OPERATOR_COUNT)
                    emitOperator();

                if (operators.empty())
                {
                    errorMessage = "Found a right parenthesis without matching left parenthesis";
                    return false;
                }

                if (operators.back() == OPERATOR_LEFT_PAREN)
                    operators.pop_back();
                else
                    emitOperator();
            }
            else
            {
                while (!operators.empty() && operators.back() < OPERATOR_COUNT && Precedence(operators.back()) <= Precedence(entry.m_operator))
                    emitOperator();

                operators.emplace_back(entry.m_operator);
            }

            if (operators.size() > MAX_RPN_ENTRIES || program.size() >= MAX_RPN_ENTRIES)
            {
                errorMessage = "Expression is too complex";
                return false;
            }
        }

        while (!operators.empty() && operators.back() != OPERATOR_LEFT_PAREN)
            emitOperator();

        expressionRpn end{};
        end.type = RPN_END;
        program.emplace_back(end);

        if (program.size() > MAX_RPN_ENTRIES)
        {
            errorMessage = "Expression is too complex";
            return false;
        }

        return true;
    }

    std::string OperandToString(const Operand& operand)
    {
        switch (operand.dataType)
        {
        case VAL_INT:
            return std::to_string(operand.internals.intVal);
        case VAL_FLOAT:
            return std::format("{:f}", operand.internals.floatVal);
        case VAL_STRING:
            return operand.internals.string ? operand.internals.string : "";
        default:
            return "";
        }
    }

    // atoi as implemented by the MSVC runtime: clamps on overflow
    int AsciiToInt(const char* str)
    {
        const auto value = std::strtoll(str, nullptr, 10);
        if (value > INT_MAX)
            return INT_MAX;
        if (value < INT_MIN)
            return INT_MIN;
        return static_cast<int>(value);
    }

    int HashString(const std::string& str)
    {
        auto hash = 5381u;
        for (const auto c : str)
            hash = static_cast<unsigned>(std::tolower(static_cast<unsigned char>(c))) + 33u * hash;
        return static_cast<int>(hash);
    }

    std::unordered_map<std::string, int> CreateFunctionLookup()
    {
        std::unordered_map<std::string, int> lookup;
        const auto functionCount = static_cast<int>(std::extent_v<decltype(g_expFunctionNames)>);
        for (auto i = 0; i < functionCount; i++)
        {
            auto name = std::string(g_expFunctionNames[i]);
            utils::MakeStringLowerCase(name);
            lookup.emplace(std::move(name), i + OPERATOR_COUNT);
        }

        // The game does not know these functions, it treats them like any other name
        for (const auto* unknownFunction : g_expFunctionsUnknownToEngine)
        {
            auto name = std::string(unknownFunction);
            utils::MakeStringLowerCase(name);
            lookup.erase(name);
        }

        return lookup;
    }
} // namespace

MenuExpressionCompiler::MenuExpressionCompiler(MemoryManager& memory)
    : m_memory(memory)
{
}

int MenuExpressionCompiler::GetFunctionOperatorCode(const std::string& name)
{
    static const auto LOOKUP = CreateFunctionLookup();

    auto lowerName = name;
    utils::MakeStringLowerCase(lowerName);
    const auto existing = LOOKUP.find(lowerName);
    return existing != LOOKUP.end() ? existing->second : 0;
}

bool MenuExpressionCompiler::Compile(const std::string& text, ExpressionStatement& statement, std::string& errorMessage, std::string& warningMessage) const
{
    statement.numRpn = 0;
    statement.rpn = nullptr;

    // The game compiles malformed expressions without complaint and evaluates them with missing or superfluous operands.
    // Report the first problem as a warning. Function calls are not checked since their parameter counts vary.
    auto expectingOperand = true;
    auto afterFunctionStart = false;
    const auto warnMalformed = [&warningMessage, &text](const std::string& problem)
    {
        if (warningMessage.empty())
            warningMessage = std::format("{} in expression: {}", problem, text);
    };
    const auto checkEnd = [&]
    {
        if (expectingOperand && !afterFunctionStart)
            warnMalformed("Missing operand at the end");
    };

    std::vector<ExpressionEntry> entries;
    ExpressionLexer lexer(text);

    // 0 = operator, 1 = operand, 2 = start of expression
    auto lastType = 2;
    auto lastOperator = OPERATOR_NOOP;
    Operand lastOperand{};
    auto numOpenLeftParens = 0;

    while (true)
    {
        const auto token = lexer.Next();
        if (token.m_value == ";")
        {
            checkEnd();
            break;
        }

        auto op = token.m_type == ExpressionTokenType::STRING ? 0 : ParseOperatorToken(token.m_value);
        if (op == 0)
        {
            Operand operand{};
            switch (token.m_type)
            {
            case ExpressionTokenType::NUMBER:
            {
                const auto floatValue = menu::t5::NarrowToFloat(std::strtod(token.m_value.c_str(), nullptr));
                const auto intValue = AsciiToInt(token.m_value.c_str());
                if (floatValue == static_cast<float>(intValue))
                {
                    operand.dataType = VAL_INT;
                    operand.internals.intVal = intValue;
                }
                else
                {
                    operand.dataType = VAL_FLOAT;
                    operand.internals.floatVal = floatValue;
                }
                break;
            }

            case ExpressionTokenType::STRING:
            case ExpressionTokenType::NAME:
                operand.dataType = VAL_STRING;
                operand.internals.string = m_memory.Dup(token.m_value.c_str());
                break;

            case ExpressionTokenType::HASH:
                operand.dataType = VAL_INT;
                operand.internals.intVal = HashString(token.m_value);
                break;

            default:
                errorMessage = std::format("Unknown token '{}' in expression: {}", token.m_value, text);
                return false;
            }

            if (!expectingOperand)
                warnMalformed(std::format("Missing operator before '{}'", token.m_value));
            expectingOperand = false;
            afterFunctionStart = false;

            entries.emplace_back(ExpressionEntry{.m_is_operand = true, .m_operator = OPERATOR_NOOP, .m_operand = operand});
            lastType = 1;
            lastOperand = operand;
            continue;
        }

        if (op == OPERATOR_MINUS)
        {
            if ((lastType == 0 && lastOperator != OPERATOR_RIGHT_PAREN) || lastType == 2)
                op = OPERATOR_UNARY_MINUS;

            // A unary minus is only chosen where an operand is expected and comes before it, a binary minus follows an operand
            expectingOperand = true;
            afterFunctionStart = false;
        }
        else if (op == OPERATOR_LEFT_PAREN)
        {
            numOpenLeftParens++;
            if (lastType == 1)
            {
                errorMessage = std::format("Unexpected '{}(' in expression: {}", OperandToString(lastOperand), text);
                return false;
            }

            // The parenthesis of a function call is implied by the function operator
            if (lastType == 0 && lastOperator >= OPERATOR_COUNT)
            {
                lastOperator = OPERATOR_LEFT_PAREN;
                afterFunctionStart = true;
                continue;
            }

            if (!expectingOperand)
                warnMalformed("Missing operator before '('");
            expectingOperand = true;
            afterFunctionStart = false;
        }
        else if (op == OPERATOR_RIGHT_PAREN)
        {
            if (--numOpenLeftParens < 0)
            {
                errorMessage = std::format("Found a right parenthesis that doesn't match any left parenthesis in expression: {}", text);
                return false;
            }

            if (expectingOperand && !afterFunctionStart)
                warnMalformed("Missing operand before ')'");
            expectingOperand = false;
            afterFunctionStart = false;

            if (numOpenLeftParens == 0)
                break;
        }
        else if (op >= OPERATOR_COUNT || op == OPERATOR_NOT || op == OPERATOR_BIT_NOT || op == OPERATOR_UNARY_MINUS)
        {
            // Functions and unary operators come before their operand
            if (!expectingOperand)
                warnMalformed(std::format("Missing operator before '{}'", token.m_value));
            expectingOperand = true;
            afterFunctionStart = false;
        }
        else
        {
            // Binary operators and the parameter separator
            if (expectingOperand)
                warnMalformed(std::format("Missing operand before '{}'", token.m_value));
            expectingOperand = true;
            afterFunctionStart = false;
        }

        entries.emplace_back(ExpressionEntry{.m_is_operand = false, .m_operator = op, .m_operand = {}});
        lastType = 0;
        lastOperator = op;
    }

    std::vector<expressionRpn> program;
    if (!MakeRpn(entries, program, errorMessage))
    {
        errorMessage = std::format("{} in expression: {}", errorMessage, text);
        return false;
    }

    statement.numRpn = static_cast<int>(program.size());
    statement.rpn = m_memory.Alloc<expressionRpn>(program.size());
    std::memcpy(statement.rpn, program.data(), sizeof(expressionRpn) * program.size());

    return true;
}
