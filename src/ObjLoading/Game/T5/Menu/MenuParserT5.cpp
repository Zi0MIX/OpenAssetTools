#include "MenuParserT5.h"

#include "MenuExpressionCompilerT5.h"
#include "MenuTokenizerT5.h"
#include "Parsing/ParsingException.h"
#include "Utils/Logging/Log.h"
#include "Utils/StringUtils.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <format>
#include <limits>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>

using namespace T5;
using namespace menu::t5;

namespace
{
    // Window flags
    constexpr int WINDOW_FLAG_VISIBLE = 0x4;
    constexpr int WINDOW_FLAG_FORECOLOR_SET = 0x10000;
    constexpr int WINDOW_FLAG_DECORATION = 0x100000;
    constexpr int WINDOW_FLAG_HORIZONTAL_SCROLL = 0x200000;
    constexpr int WINDOW_FLAG_AUTO_WRAPPED = 0x800000;
    constexpr int WINDOW_FLAG_POPUP = 0x1000000;
    constexpr int WINDOW_FLAG_OUT_OF_BOUNDS_CLICK = 0x2000000;
    constexpr int WINDOW_FLAG_LEGACY_SPLIT_SCREEN_SCALE = 0x4000000;
    constexpr int WINDOW_FLAG_ALLOW_SIGN_IN = 0x8000000;
    constexpr int WINDOW_FLAG_HIDDEN_DURING_FLASHBANG = 0x10000000;
    constexpr int WINDOW_FLAG_HIDDEN_DURING_SCOPE = 0x20000000;
    constexpr int WINDOW_FLAG_HIDDEN_DURING_UI = 0x40000000;

    // Item flags of text defs
    constexpr int ITEM_FLAG_SAVE_GAME_INFO = 0x1;
    constexpr int ITEM_FLAG_CINEMATIC_SUBTITLE = 0x2;

    // Dvar flags
    constexpr int ITEM_DVAR_FLAG_ENABLE = 0x1;
    constexpr int ITEM_DVAR_FLAG_DISABLE = 0x2;
    constexpr int ITEM_DVAR_FLAG_SHOW = 0x4;
    constexpr int ITEM_DVAR_FLAG_HIDE = 0x8;
    constexpr int ITEM_DVAR_FLAG_FOCUS = 0x10;

    // Condition types of event scripts
    constexpr int CONDITION_TYPE_IF = 1;
    constexpr int CONDITION_TYPE_ELSEIF = 2;
    constexpr int CONDITION_TYPE_ELSE = 3;

    constexpr auto MAX_ITEMS_PER_MENU = 512uz;
    constexpr auto MAX_LISTBOX_COLUMNS = 16;
    constexpr auto MAX_MULTI_VALUES = 32;
    constexpr auto MAX_MATERIAL_NAME_LENGTH = 63uz;
    constexpr auto MAX_SCRIPT_LENGTH = 5120uz;
    constexpr auto MAX_EXPRESSION_TEXT_LENGTH = 2048uz;
    constexpr auto MAX_EVAL_PAREN_DEPTH = 16;

    // The engine allocates list box rows from its limited UI memory, so huge row counts or cell sizes cannot load
    constexpr auto MAX_LISTBOX_ROWS_MEMORY = 16uz * 1024uz * 1024uz;

    constexpr float DEFAULT_TEXT_SCALE = 0.55f;
    constexpr int DEFAULT_MAX_PAINT_CHARS = 256;

    char FirstChar(const MenuToken& token)
    {
        return token.m_string.empty() ? '\0' : token.m_string[0];
    }

    bool IsEditFieldType(const int type)
    {
        switch (type)
        {
        case ITEM_TYPE_EDITFIELD:
        case ITEM_TYPE_NUMERICFIELD:
        case ITEM_TYPE_SLIDER:
        case ITEM_TYPE_YESNO:
        case ITEM_TYPE_BIND:
        case ITEM_TYPE_VALIDFILEFIELD:
        case ITEM_TYPE_UPREDITFIELD:
        case ITEM_TYPE_BIND2:
        case ITEM_TYPE_ALPHANUMERICFIELD:
        case ITEM_TYPE_DECIMALFIELD:
            return true;
        default:
            return false;
        }
    }

    bool IsTextDefType(const int type)
    {
        switch (type)
        {
        case ITEM_TYPE_TEXT:
        case ITEM_TYPE_BUTTON:
        case ITEM_TYPE_LISTBOX:
        case ITEM_TYPE_EDITFIELD:
        case ITEM_TYPE_NUMERICFIELD:
        case ITEM_TYPE_SLIDER:
        case ITEM_TYPE_YESNO:
        case ITEM_TYPE_MULTI:
        case ITEM_TYPE_DVARENUM:
        case ITEM_TYPE_BIND:
        case ITEM_TYPE_VALIDFILEFIELD:
        case ITEM_TYPE_UPREDITFIELD:
        case ITEM_TYPE_GAME_MESSAGE_WINDOW:
        case ITEM_TYPE_BIND2:
        case ITEM_TYPE_OWNERDRAW_TEXT:
        case ITEM_TYPE_OD_TEXT_BUTTON:
        case ITEM_TYPE_ALPHANUMERICFIELD:
            return true;
        default:
            return false;
        }
    }

    bool IsFocusDefType(const int type)
    {
        switch (type)
        {
        case ITEM_TYPE_BUTTON:
        case ITEM_TYPE_LISTBOX:
        case ITEM_TYPE_EDITFIELD:
        case ITEM_TYPE_NUMERICFIELD:
        case ITEM_TYPE_SLIDER:
        case ITEM_TYPE_YESNO:
        case ITEM_TYPE_MULTI:
        case ITEM_TYPE_DVARENUM:
        case ITEM_TYPE_BIND:
        case ITEM_TYPE_VALIDFILEFIELD:
        case ITEM_TYPE_UPREDITFIELD:
        case ITEM_TYPE_BIND2:
        case ITEM_TYPE_OD_BUTTON:
        case ITEM_TYPE_OD_TEXT_BUTTON:
        case ITEM_TYPE_BUTTON_NO_TEXT:
        case ITEM_TYPE_ALPHANUMERICFIELD:
        case ITEM_TYPE_DECIMALFIELD:
            return true;
        default:
            return false;
        }
    }

    bool IsOwnerDrawType(const int type)
    {
        return type == ITEM_TYPE_OWNERDRAW || (type > ITEM_TYPE_HIGHLIGHT && type <= ITEM_TYPE_OD_TEXT_BUTTON);
    }

    void WindowInit(windowDef_t& window)
    {
        window = {};
        window.borderSize = 1.0f;
        window.foreColor[0] = 1.0f;
        window.foreColor[1] = 1.0f;
        window.foreColor[2] = 1.0f;
        window.foreColor[3] = 1.0f;
    }

    void PropertiesToAnimState(const itemDef_s& item, animParamsDef_t& animState)
    {
        animState.name = item.window.name;
        animState.rectClient = item.window.rectClient;
        animState.borderSize = item.window.borderSize;
        animState.rotation = item.window.rotation;
        std::memcpy(animState.foreColor, item.window.foreColor, sizeof(animState.foreColor));
        std::memcpy(animState.backColor, item.window.backColor, sizeof(animState.backColor));
        std::memcpy(animState.borderColor, item.window.borderColor, sizeof(animState.borderColor));
        std::memcpy(animState.outlineColor, item.window.outlineColor, sizeof(animState.outlineColor));
        if (IsTextDefType(item.dataType) && item.typeData.textDef)
            animState.textScale = item.typeData.textDef->textscale;
    }

    void AnimStateToProperties(const animParamsDef_t& animState, itemDef_s& item)
    {
        item.window.name = animState.name;
        item.window.rectClient = animState.rectClient;
        item.window.borderSize = animState.borderSize;
        item.window.rotation = animState.rotation;
        std::memcpy(item.window.foreColor, animState.foreColor, sizeof(animState.foreColor));
        std::memcpy(item.window.backColor, animState.backColor, sizeof(animState.backColor));
        std::memcpy(item.window.borderColor, animState.borderColor, sizeof(animState.borderColor));
        std::memcpy(item.window.outlineColor, animState.outlineColor, sizeof(animState.outlineColor));
        if (IsTextDefType(item.dataType) && item.typeData.textDef)
            item.typeData.textDef->textscale = animState.textScale;
    }

    /**
     * \brief Evaluates the constant expressions the engine accepts in parentheses wherever it expects a number.
     * This mirrors the engine's evaluator: an operator precedence parser with the same precedence table, so that
     * for example the conditional operator binds the same way as in the game ("a || b ? c : d" is "a || (b ? c : d)").
     * Inputs the engine silently drops or crashes on are reported as errors.
     */
    class ConstantExpressionEvaluator
    {
    public:
        struct Value
        {
            bool m_is_int;
            int m_int;
            double m_double;
        };

        ConstantExpressionEvaluator(const std::vector<MenuToken>& tokens, const bool isFloat)
            : m_tokens(tokens),
              m_is_float(isFloat),
              m_paren_count(0),
              m_pushed_operator(false)
        {
        }

        std::optional<Value> Evaluate(std::string& errorMessage)
        {
            if (!EvaluateTokens())
            {
                errorMessage = m_error;
                return std::nullopt;
            }

            return m_values[0];
        }

    private:
        enum class Operator : uint8_t
        {
            LPAREN,
            RPAREN,
            COLON,
            QUESTION,
            PLUS,
            MINUS,
            UNARY_PLUS,
            UNARY_MINUS,
            MULTIPLY,
            DIVIDE,
            MODULUS,
            LSHIFT,
            RSHIFT,
            BITWISE_NOT,
            BITWISE_AND,
            BITWISE_OR,
            BITWISE_XOR,
            LOGICAL_NOT,
            LOGICAL_AND,
            LOGICAL_OR,
            EQUALS,
            NOT_EQUAL,
            LESS,
            LESS_EQUAL,
            GREATER,
            GREATER_EQUAL,

            COUNT
        };

        static constexpr auto OPERATOR_COUNT = static_cast<size_t>(Operator::COUNT);

        // The engine's tables, in the order of the operators above
        static constexpr int PRECEDENCE[OPERATOR_COUNT]{99, 0, 3, 2, 11, 11, 13, 13, 12, 12, 12, 10, 10, 13, 7, 5, 6, 13, 2, 1, 8, 8, 9, 9, 9, 9};
        static constexpr bool RIGHT_TO_LEFT[OPERATOR_COUNT]{false, false, true,  true,  false, false, true,  true,  false, false, false, false, false,
                                                            true,  false, false, false, true,  false, false, false, false, false, false, false, false};
        static constexpr int CONSUMED_OPERANDS[OPERATOR_COUNT]{1, -1, 2, 0, 1, 1, 0, 0, 1, 1, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1};

        static constexpr auto MAX_STACK_SIZE = 1024uz;

        bool Fail(std::string message)
        {
            if (m_error.empty())
                m_error = std::move(message);
            return false;
        }

        static Value MakeInt(const int value)
        {
            return Value{.m_is_int = true, .m_int = value, .m_double = 0.0};
        }

        static Value MakeDouble(const double value)
        {
            return Value{.m_is_int = false, .m_int = 0, .m_double = value};
        }

        static bool IsTrue(const Value& value)
        {
            return value.m_is_int ? value.m_int != 0 : value.m_double != 0.0;
        }

        // Converts like the x86 instruction the engine uses: values out of range become INT_MIN
        static int TruncateToInt(const double value)
        {
            if (!(value > static_cast<double>(std::numeric_limits<int>::min()) - 1.0 && value < static_cast<double>(std::numeric_limits<int>::max()) + 1.0))
                return std::numeric_limits<int>::min();
            return static_cast<int>(value);
        }

        static Value ToInteger(const Value& value)
        {
            return value.m_is_int ? value : MakeInt(TruncateToInt(value.m_double));
        }

        static std::optional<Operator> OperatorForToken(const std::string& text)
        {
            const auto first = text.empty() ? '\0' : text[0];
            const auto second = text.size() > 1 ? text[1] : '\0';
            switch (first)
            {
            case '!':
                return second == '=' ? Operator::NOT_EQUAL : Operator::LOGICAL_NOT;
            case '%':
                return Operator::MODULUS;
            case '&':
                return second == '&' ? Operator::LOGICAL_AND : Operator::BITWISE_AND;
            case '(':
                return Operator::LPAREN;
            case ')':
                return Operator::RPAREN;
            case '*':
                return Operator::MULTIPLY;
            case '+':
                return Operator::PLUS;
            case '-':
                return Operator::MINUS;
            case '/':
                return Operator::DIVIDE;
            case ':':
                return Operator::COLON;
            case '<':
                if (second == '<')
                    return Operator::LSHIFT;
                return second == '=' ? Operator::LESS_EQUAL : Operator::LESS;
            case '=':
                if (second == '=')
                    return Operator::EQUALS;
                return std::nullopt;
            case '>':
                if (second == '>')
                    return Operator::RSHIFT;
                return second == '=' ? Operator::GREATER_EQUAL : Operator::GREATER;
            case '?':
                return Operator::QUESTION;
            case '^':
                return Operator::BITWISE_XOR;
            case '|':
                return second == '|' ? Operator::LOGICAL_OR : Operator::BITWISE_OR;
            case '~':
                return Operator::BITWISE_NOT;
            default:
                return std::nullopt;
            }
        }

        bool EvaluateTokens()
        {
            for (const auto& token : m_tokens)
            {
                if (token.m_type == MenuTokenType::NUMBER)
                {
                    if (!PushValue(m_is_float ? MakeDouble(token.m_float_value) : MakeInt(token.m_int_value)))
                        return false;
                    continue;
                }

                const auto op = OperatorForToken(token.m_string);
                if (!op)
                    return Fail(std::format("expected operator but found {}", token.m_string));

                if (!PushOperator(*op))
                    return false;
            }

            auto requiredOperandCount = 1;
            for (const auto op : m_operators)
                requiredOperandCount += CONSUMED_OPERANDS[static_cast<size_t>(op)];
            if (requiredOperandCount != static_cast<int>(m_values.size()))
                return Fail("missing operand (for example, 'a + ' or ' / b')");

            if (m_paren_count > 0)
                return Fail("missing ')'");

            while (!m_operators.empty())
            {
                if (!EvaluationStep())
                    return false;
            }

            if (m_values.size() > 1)
                return Fail("extra operand (for example, 'a b +')");

            return true;
        }

        [[nodiscard]] bool CanPushValue() const
        {
            return m_values.empty() || m_pushed_operator;
        }

        bool PushValue(const Value& value)
        {
            if (m_values.size() >= MAX_STACK_SIZE)
                return Fail("evaluation stack overflow - expression is too complex");
            if (!CanPushValue())
                return Fail("missing operator between two operands");

            m_values.emplace_back(value);
            m_pushed_operator = false;
            return true;
        }

        bool PushOperator(Operator op)
        {
            // The engine ignores the operators it does not accept here, which leaves an expression that means something else
            if (op == Operator::RPAREN && m_paren_count == 0)
                return Fail("found ')' without preceding '('");

            if (op == Operator::LPAREN)
            {
                if (!m_values.empty() && !m_pushed_operator)
                    return Fail("missing operator before '('");
                m_paren_count++;
            }

            const auto isUnary = m_values.empty() || m_pushed_operator;
            if (op == Operator::PLUS && isUnary)
                op = Operator::UNARY_PLUS;
            else if (op == Operator::MINUS && isUnary)
                op = Operator::UNARY_MINUS;

            const auto precedence = PRECEDENCE[static_cast<size_t>(op)];
            while (!m_operators.empty())
            {
                const auto top = m_operators.back();
                const auto topPrecedence = PRECEDENCE[static_cast<size_t>(top)];
                if (topPrecedence < precedence || (topPrecedence == precedence && RIGHT_TO_LEFT[static_cast<size_t>(top)]))
                    break;

                if (top == Operator::LPAREN)
                {
                    if (op == Operator::RPAREN)
                    {
                        m_paren_count--;
                        m_operators.pop_back();
                        m_pushed_operator = false;
                        return true;
                    }
                    break;
                }

                if (!EvaluationStep())
                    return false;
            }

            if (op == Operator::COLON && (m_operators.empty() || m_operators.back() != Operator::QUESTION))
                return Fail("found ':' without preceding '?' in expression of type 'a ? b : c'");

            if (m_operators.size() >= MAX_STACK_SIZE)
                return Fail("evaluation stack overflow - expression is too complex");

            m_operators.emplace_back(op);
            m_pushed_operator = true;
            return true;
        }

        // Converts both operands to double unless both are integers
        static void MakeSameTypes(Value& lhs, Value& rhs)
        {
            if (lhs.m_is_int == rhs.m_is_int)
                return;

            if (lhs.m_is_int)
                lhs = MakeDouble(static_cast<double>(lhs.m_int));
            else
                rhs = MakeDouble(static_cast<double>(rhs.m_int));
        }

        bool EvaluationStep()
        {
            const auto op = m_operators.back();
            m_operators.pop_back();

            if (op == Operator::LPAREN)
                return true;
            if (op == Operator::QUESTION)
                return Fail("found '?' with no following ':' in expression of type 'a ? b : c'");
            if (m_values.empty())
                return Fail("missing operand (for example, 'a + ' or ' / b')");

            switch (op)
            {
            case Operator::UNARY_PLUS:
                return true;

            case Operator::UNARY_MINUS:
            {
                auto& value = m_values.back();
                value = value.m_is_int ? MakeInt(static_cast<int>(0u - static_cast<unsigned>(value.m_int))) : MakeDouble(-value.m_double);
                return true;
            }

            case Operator::BITWISE_NOT:
            {
                auto& value = m_values.back();
                value = MakeInt(~ToInteger(value).m_int);
                return true;
            }

            case Operator::LOGICAL_NOT:
            {
                auto& value = m_values.back();
                value = MakeInt(!IsTrue(value));
                return true;
            }

            case Operator::COLON:
            {
                if (m_values.size() < 3)
                    return Fail("missing operand (for example, 'a + ' or ' / b')");

                auto onFalse = m_values.back();
                m_values.pop_back();
                auto onTrue = m_values.back();
                m_values.pop_back();
                MakeSameTypes(onTrue, onFalse);

                auto& condition = m_values.back();
                condition = IsTrue(condition) ? onTrue : onFalse;

                // The question mark operator is evaluated together with the colon
                m_operators.pop_back();
                return true;
            }

            default:
                break;
            }

            if (m_values.size() < 2)
                return Fail("missing operand (for example, 'a + ' or ' / b')");

            auto rhs = m_values.back();
            m_values.pop_back();
            auto& lhs = m_values.back();

            const auto result = Binary(op, lhs, rhs);
            if (!result)
                return false;

            lhs = *result;
            return true;
        }

        std::optional<Value> Binary(const Operator op, Value lhs, Value rhs)
        {
            switch (op)
            {
            case Operator::LOGICAL_AND:
                return MakeInt(IsTrue(lhs) && IsTrue(rhs));
            case Operator::LOGICAL_OR:
                return MakeInt(IsTrue(lhs) || IsTrue(rhs));
            case Operator::BITWISE_AND:
                return MakeInt(ToInteger(lhs).m_int & ToInteger(rhs).m_int);
            case Operator::BITWISE_OR:
                return MakeInt(ToInteger(lhs).m_int | ToInteger(rhs).m_int);
            case Operator::BITWISE_XOR:
                return MakeInt(ToInteger(lhs).m_int ^ ToInteger(rhs).m_int);
            default:
                break;
            }

            MakeSameTypes(lhs, rhs);
            if (lhs.m_is_int)
            {
                const auto a = lhs.m_int;
                const auto b = rhs.m_int;
                switch (op)
                {
                case Operator::PLUS:
                    return MakeInt(static_cast<int>(static_cast<unsigned>(a) + static_cast<unsigned>(b)));
                case Operator::MINUS:
                    return MakeInt(static_cast<int>(static_cast<unsigned>(a) - static_cast<unsigned>(b)));
                case Operator::MULTIPLY:
                    return MakeInt(static_cast<int>(static_cast<unsigned>(a) * static_cast<unsigned>(b)));
                case Operator::DIVIDE:
                case Operator::MODULUS:
                    if (b == 0)
                    {
                        Fail("divide by zero");
                        return std::nullopt;
                    }
                    if (a == std::numeric_limits<int>::min() && b == -1)
                    {
                        // Crashes the game
                        Fail("integer overflow in division");
                        return std::nullopt;
                    }
                    return MakeInt(op == Operator::DIVIDE ? a / b : a % b);
                case Operator::LSHIFT:
                    return MakeInt(static_cast<int>(static_cast<unsigned>(a) << (b & 31)));
                case Operator::RSHIFT:
                    return MakeInt(a >> (b & 31));
                case Operator::EQUALS:
                    return MakeInt(a == b);
                case Operator::NOT_EQUAL:
                    return MakeInt(a != b);
                case Operator::LESS:
                    return MakeInt(a < b);
                case Operator::LESS_EQUAL:
                    return MakeInt(a <= b);
                case Operator::GREATER:
                    return MakeInt(a > b);
                case Operator::GREATER_EQUAL:
                    return MakeInt(a >= b);
                default:
                    break;
                }
            }
            else
            {
                const auto a = lhs.m_double;
                const auto b = rhs.m_double;
                switch (op)
                {
                case Operator::PLUS:
                    return MakeDouble(a + b);
                case Operator::MINUS:
                    return MakeDouble(a - b);
                case Operator::MULTIPLY:
                    return MakeDouble(a * b);
                case Operator::DIVIDE:
                case Operator::MODULUS:
                    if (b == 0.0)
                    {
                        Fail("divide by zero");
                        return std::nullopt;
                    }
                    return MakeDouble(op == Operator::DIVIDE ? a / b : a - b * std::floor(a / b));
                case Operator::LSHIFT:
                    return MakeDouble(a * std::pow(2.0, b));
                case Operator::RSHIFT:
                    return MakeDouble(a * std::pow(2.0, -b));
                case Operator::EQUALS:
                    return MakeInt(a == b);
                case Operator::NOT_EQUAL:
                    return MakeInt(a != b);
                case Operator::LESS:
                    return MakeInt(a < b);
                case Operator::LESS_EQUAL:
                    return MakeInt(a <= b);
                case Operator::GREATER:
                    return MakeInt(a > b);
                case Operator::GREATER_EQUAL:
                    return MakeInt(a >= b);
                default:
                    break;
                }
            }

            Fail("unknown operator");
            return std::nullopt;
        }

        const std::vector<MenuToken>& m_tokens;
        bool m_is_float;
        std::vector<Operator> m_operators;
        std::vector<Value> m_values;
        int m_paren_count;
        bool m_pushed_operator;
        std::string m_error;
    };

    class MenuFileParser
    {
    public:
        MenuFileParser(MemoryManager& memory, AssetCreationContext& context, MenuLoadState& loadState, IParserLineStream& stream, std::string rootFileName)
            : m_memory(memory),
              m_context(context),
              m_load_state(loadState),
              m_root_file_name(std::move(rootFileName)),
              m_tokenizer(stream),
              m_expression_compiler(memory),
              m_condition_stack_size(0)
        {
        }

        bool Parse(std::vector<ParsedMenu>& menus)
        {
            // Like the engine, unknown tokens outside of definitions are skipped.
            // Files that only contain macros (like .inc files listed as menu files) have a lot of them, so only the first one is reported.
            auto unknownTokenCount = 0u;

            MenuToken token;
            while (ReadToken(token))
            {
                if (token.IsCaseInsensitive("}") || token.IsCaseInsensitive("{"))
                    continue;

                if (token.IsCaseInsensitive("assetGlobalDef"))
                {
                    if (!ParseAssetGlobalDef())
                        return false;
                }
                else if (token.IsCaseInsensitive("menuDef"))
                {
                    if (!ParseMenuDef(menus))
                        return false;
                }
                else if (unknownTokenCount++ == 0)
                    Warn(std::format("Unknown token {} in menu file. Expected \"menudef\" or \"assetglobaldef\"", token.m_string));
            }

            if (unknownTokenCount > 1)
                con::warn("{}: skipped {} unknown tokens outside of menu definitions", m_tokenizer.GetFileName(), unknownTokenCount);

            return !m_tokenizer.HasError();
        }

    private:
        // =========================================================
        // Messages
        // =========================================================

        void Error(const std::string& message) const
        {
            ReportError(m_tokenizer.GetFileName(), m_tokenizer.GetLine(), message);
        }

        void ReportError(const std::string& fileName, const int line, const std::string& message) const
        {
            // The game ignores some failures and continues with default values, those are only warnings
            if (m_tolerated_failure_depth > 0)
                con::warn("{}:{}: {} (ignored like the game does)", fileName, line, message);
            else
                con::error("{}:{}: {}", fileName, line, message);
        }

        template<typename Func> bool WithFailuresTolerated(Func&& func)
        {
            m_tolerated_failure_depth++;
            const auto result = func();
            m_tolerated_failure_depth--;
            return result;
        }

        void Warn(const std::string& message) const
        {
            con::warn("{}:{}: {}", m_tokenizer.GetFileName(), m_tokenizer.GetLine(), message);
        }

        // =========================================================
        // Basic parsing
        // =========================================================

        bool ReadToken(MenuToken& token)
        {
            return m_tokenizer.ReadToken(token);
        }

        // Reads a token on the current line. A backslash allows continuing on the next line.
        bool ReadTokenOnLine(MenuToken& token)
        {
            auto allowedLinesCrossed = 0;
            while (true)
            {
                if (!ReadToken(token))
                    return false;

                if (token.m_lines_crossed > allowedLinesCrossed)
                {
                    m_tokenizer.UnreadToken();
                    return false;
                }

                if (token.m_string != "\\")
                    return true;

                allowedLinesCrossed = 1;
            }
        }

        const char* Dup(const std::string& str) const
        {
            return m_memory.Dup(str.c_str());
        }

        bool ParseString(const char*& out)
        {
            MenuToken token;
            if (!ReadToken(token))
                return false;

            out = Dup(token.m_string);
            return true;
        }

        bool ParseConstantExpression(const bool isFloat, ConstantExpressionEvaluator::Value& value)
        {
            std::vector<MenuToken> tokens;
            auto depth = 0;

            MenuToken token;
            while (true)
            {
                if (!ReadToken(token))
                    return false;

                if (token.m_type == MenuTokenType::PUNCTUATION && token.m_string == ")")
                {
                    if (depth == 0)
                        break;
                    depth--;
                }
                else if (token.m_type == MenuTokenType::PUNCTUATION && token.m_string == "(")
                {
                    if (++depth > MAX_EVAL_PAREN_DEPTH)
                    {
                        Error("too much recursive macro expansion");
                        return false;
                    }
                }

                tokens.emplace_back(std::move(token));
            }

            ConstantExpressionEvaluator evaluator(tokens, isFloat);
            std::string errorMessage;
            const auto result = evaluator.Evaluate(errorMessage);
            if (!result)
            {
                Error(std::format("error evaluating expression: {}", errorMessage));
                return false;
            }

            value = *result;
            return true;
        }

        bool ParseInt(int& out)
        {
            MenuToken token;
            if (!ReadToken(token))
                return false;

            if (FirstChar(token) == '(')
            {
                ConstantExpressionEvaluator::Value value{};
                if (!ParseConstantExpression(false, value))
                    return false;

                if (!value.m_is_int)
                {
                    Error("expected an integer expression");
                    return false;
                }

                out = value.m_int;
                return true;
            }

            auto negative = false;
            if (FirstChar(token) == '-')
            {
                if (!ReadToken(token))
                    return false;
                negative = true;
            }

            if (token.m_type != MenuTokenType::NUMBER)
            {
                Error(std::format("expected integer but found {}", token.m_string));
                return false;
            }

            out = negative ? static_cast<int>(0u - static_cast<unsigned>(token.m_int_value)) : token.m_int_value;
            return true;
        }

        bool ParseIntOnLine(int& out)
        {
            MenuToken token;
            if (!ReadTokenOnLine(token))
                return false;

            auto negative = false;
            if (FirstChar(token) == '-')
            {
                if (!ReadTokenOnLine(token))
                    return false;
                negative = true;
            }

            if (token.m_type != MenuTokenType::NUMBER)
            {
                Error(std::format("expected integer but found {}", token.m_string));
                return false;
            }

            out = negative ? static_cast<int>(0u - static_cast<unsigned>(token.m_int_value)) : token.m_int_value;
            return true;
        }

        // The game uses a default value when the number is missing or cannot be parsed
        bool ParseOptionalIntOnLine(int& out)
        {
            return WithFailuresTolerated(
                [&]
                {
                    return ParseIntOnLine(out);
                });
        }

        bool ParseFloat(float& out)
        {
            MenuToken token;
            if (!ReadToken(token))
                return false;

            if (FirstChar(token) == '(')
            {
                ConstantExpressionEvaluator::Value value{};
                if (!ParseConstantExpression(true, value))
                    return false;

                out = static_cast<float>(value.m_is_int ? static_cast<double>(value.m_int) : value.m_double);
                return true;
            }

            auto negative = false;
            if (FirstChar(token) == '-')
            {
                if (!ReadToken(token))
                    return false;
                negative = true;
            }

            if (token.m_type != MenuTokenType::NUMBER)
            {
                Error(std::format("expected float but found {}", token.m_string));
                return false;
            }

            out = negative ? -token.m_float_value : token.m_float_value;
            return true;
        }

        // Reads an integer if the next token is a number. Leaves other tokens to be read again.
        bool ParseFlagOptional(int& out)
        {
            MenuToken token;
            if (!ReadToken(token))
                return false;

            if (token.m_type != MenuTokenType::NUMBER)
            {
                m_tokenizer.UnreadToken();
                return false;
            }

            out = token.m_int_value;
            return true;
        }

        bool ParseByte(char& out)
        {
            auto value = 0;
            if (!ParseInt(value))
                return false;

            if (value < 0 || value > 255)
            {
                Error(std::format("expect int value between 0 and 255, but got '{}'", value));
                return false;
            }

            out = static_cast<char>(value);
            return true;
        }

        bool ParseColor(float (&color)[4])
        {
            for (auto& component : color)
            {
                auto value = 0.0f;
                if (!ParseFloat(value))
                    return false;
                component = value;
            }

            return true;
        }

        bool ParseRect(rectDef_s& rect)
        {
            if (!ParseFloat(rect.x) || !ParseFloat(rect.y) || !ParseFloat(rect.w) || !ParseFloat(rect.h))
                return false;

            if (!ParseFlagOptional(rect.horzAlign))
                rect.horzAlign = 0;
            if (!ParseFlagOptional(rect.vertAlign))
                rect.vertAlign = 0;

            auto referencePoint = 0;
            if (ParseFlagOptional(referencePoint) && referencePoint)
            {
                if (referencePoint == 1)
                    rect.x = rect.x - rect.w * 0.5f;
                else if (referencePoint == 2)
                    rect.x = rect.x - rect.w;
                else
                    Warn("invalid horizontal reference point");
            }

            if (ParseFlagOptional(referencePoint) && referencePoint)
            {
                if (referencePoint == 1)
                    rect.y = rect.y - rect.h * 0.5f;
                else if (referencePoint == 2)
                    rect.y = rect.y - rect.h;
                else
                    Warn("invalid vertical reference point");
            }

            return true;
        }

        bool ParseMaterial(Material*& out)
        {
            MenuToken token;
            if (!ReadToken(token))
                return false;

            auto name = token.m_string.substr(0, MAX_MATERIAL_NAME_LENGTH);
            utils::MakeStringLowerCase(name);

            XAssetInfo<Material>* materialInfo;
            if (name.starts_with('$'))
            {
                // Materials starting with '$' are created by the engine at runtime (like "$levelbriefing"),
                // zones only reference them
                materialInfo = m_context.LoadAssetReference<AssetMaterial>(name);
            }
            else
                materialInfo = m_context.LoadDependency<AssetMaterial>(name);

            if (!materialInfo)
            {
                Error(std::format("Failed to load material \"{}\"", name));
                return false;
            }

            AddDependency(materialInfo);
            out = materialInfo->Asset();
            return true;
        }

        void AddDependency(XAssetInfoGeneric* dependency)
        {
            if (m_current_dependency_set.emplace(dependency).second)
                m_current_dependencies.emplace_back(dependency);
        }

        // Appends a token to a script the way the engine reassembles scripts from tokens
        static void AppendScriptToken(std::string& script, const MenuToken& token)
        {
            const auto append = [&script](const std::string& str)
            {
                const auto available = MAX_SCRIPT_LENGTH - 1 - std::min(script.size(), MAX_SCRIPT_LENGTH - 1);
                script.append(str, 0, std::min(str.size(), available));
            };

            if (token.m_type == MenuTokenType::STRING || token.m_type == MenuTokenType::LITERAL)
            {
                append(std::format("\"{}\" ", token.m_string));
                return;
            }

            // Hash strings are not part of scripts
            if (token.m_type == MenuTokenType::HASH)
                return;

            append(token.m_string);
            if (token.m_type != MenuTokenType::PUNCTUATION || token.m_subtype != PUNCTUATION_SUBTYPE_MINUS)
                append(" ");
        }

        // A script in braces that is stored as text, like "mouseEnter { play "sound"; }"
        bool ParseScript(const char*& out)
        {
            MenuToken token;
            if (!ReadToken(token) || !token.IsCaseInsensitive("{"))
                return false;

            std::string script;
            while (true)
            {
                if (!ReadToken(token))
                    return false;

                if (token.IsCaseInsensitive("}"))
                {
                    out = Dup(script);
                    return true;
                }

                if (token.m_string.size() + script.size() > MAX_SCRIPT_LENGTH)
                {
                    Error(std::format("action block too long that starts with: {}", script));
                    return false;
                }

                AppendScriptToken(script, token);
            }
        }

        // =========================================================
        // Expressions
        // =========================================================

        bool ReadExpression(ExpressionStatement& statement)
        {
            const auto fileName = m_tokenizer.GetFileName();
            const auto line = m_tokenizer.GetLine();

            std::string text;
            const auto append = [&text](const std::string& str)
            {
                const auto available = MAX_EXPRESSION_TEXT_LENGTH - 1 - std::min(text.size(), MAX_EXPRESSION_TEXT_LENGTH - 1);
                text.append(str, 0, std::min(str.size(), available));
            };

            auto numOpenLeftParens = 0;
            MenuToken token;
            while (ReadToken(token))
            {
                if (token.m_type == MenuTokenType::STRING)
                    append(std::format("\"{}\" ", token.m_string));
                else
                    append(std::format("{} ", token.m_string));

                if (token.m_string == ";")
                    break;

                if (token.m_type != MenuTokenType::STRING)
                {
                    if (token.m_string == "(")
                        numOpenLeftParens++;
                    else if (token.m_string == ")" && --numOpenLeftParens == 0)
                        break;
                }
            }

            statement.line = line;
            statement.filename = DebugFileName(fileName);

            std::string errorMessage;
            std::string warningMessage;
            const auto compiled = m_expression_compiler.Compile(text, statement, errorMessage, warningMessage);
            if (!warningMessage.empty())
                con::warn("{}:{}: Expression warning: {}", fileName, line, warningMessage);
            if (!compiled)
            {
                ReportError(fileName, line, std::format("Expression error: {}", errorMessage));
                return false;
            }

            return true;
        }

        // The file name expressions keep for debugging, shared by all expressions of the file
        char* DebugFileName(const std::string& fileName)
        {
            const auto [entry, inserted] = m_debug_file_names.try_emplace(fileName, nullptr);
            if (inserted)
            {
                // Like the game's PC_ConvertPath, included files are named with single backslashes
                auto name = fileName;
                if (fileName != m_root_file_name)
                {
                    const auto isSeparator = [](const char c)
                    {
                        return c == '/' || c == '\\';
                    };
                    std::string converted;
                    for (const auto c : name)
                    {
                        if (isSeparator(c) && !converted.empty() && converted.back() == '\\')
                            continue;
                        converted += isSeparator(c) ? '\\' : c;
                    }
                    name = std::move(converted);
                }

                entry->second = m_memory.Dup(name.c_str());
            }

            return entry->second;
        }

        // =========================================================
        // Event scripts
        // =========================================================

        [[nodiscard]] const ConditionStackMember& ConditionStackTop() const
        {
            static const ConditionStackMember EMPTY_MEMBER{};
            if (m_condition_stack_size == 0)
            {
                // The engine reads in front of its stack here, which holds no meaningful values
                return EMPTY_MEMBER;
            }

            return m_load_state.m_condition_stack[m_condition_stack_size - 1];
        }

        bool ConditionStackPush(
            const ExpressionStatement& condition, const bool fireOnTrue, const bool incrementLevel, const int blockId, const int constructId, const int type)
        {
            if (m_condition_stack_size >= m_load_state.m_condition_stack.size())
            {
                Error("Condition parsing encountered a stack overflow. Too many nested ifs?");
                return false;
            }

            auto& member = m_load_state.m_condition_stack[m_condition_stack_size++];

            // The engine leaves the condition of else blocks untouched
            if (type != CONDITION_TYPE_ELSE)
                member.m_condition = condition;

            member.m_fire_on_true = fireOnTrue;
            member.m_block_id = blockId;
            member.m_construct_id = constructId;
            member.m_type = type;

            const auto previousLevel = m_condition_stack_size >= 2 ? m_load_state.m_condition_stack[m_condition_stack_size - 2].m_level : 0;
            member.m_level = incrementLevel ? previousLevel + 1 : previousLevel;

            return true;
        }

        void ConditionStackModifyTop()
        {
            if (m_condition_stack_size > 0)
                m_load_state.m_condition_stack[m_condition_stack_size - 1].m_fire_on_true = false;
        }

        bool ConditionStackPopLevel()
        {
            if (m_condition_stack_size == 0)
                return false;

            const auto levelToPop = m_load_state.m_condition_stack[m_condition_stack_size - 1].m_level;
            const auto currentSize = m_condition_stack_size;
            for (auto i = currentSize; i > 0; i--)
            {
                if (m_load_state.m_condition_stack[i - 1].m_level == levelToPop)
                    m_condition_stack_size--;
            }

            return true;
        }

        void AddConditionsToScript(GenericEventScript*& baseScript, std::string& accumulatedCommands)
        {
            auto* newScript = m_memory.Alloc<GenericEventScript>();

            // The engine drops the last character of the commands, which is the trailing space
            if (!accumulatedCommands.empty())
                newScript->action = Dup(accumulatedCommands.substr(0, accumulatedCommands.size() - 1));
            else
                newScript->action = nullptr;

            ScriptCondition* lastPrerequisite = nullptr;
            for (auto i = 0uz; i + 1 < m_condition_stack_size; i++)
            {
                const auto& member = m_load_state.m_condition_stack[i];
                if (member.m_type == CONDITION_TYPE_ELSE)
                    continue;

                auto* condition = m_memory.Alloc<ScriptCondition>();
                condition->fireOnTrue = member.m_fire_on_true;
                condition->constructID = member.m_construct_id;
                condition->blockID = member.m_block_id;

                if (lastPrerequisite)
                    lastPrerequisite->next = condition;
                else
                    newScript->prerequisites = condition;
                lastPrerequisite = condition;
            }

            const auto& top = ConditionStackTop();
            newScript->condition = top.m_condition;
            newScript->fireOnTrue = top.m_fire_on_true;
            newScript->blockID = top.m_block_id;
            newScript->constructID = top.m_construct_id;
            newScript->type = top.m_type;

            if (baseScript)
            {
                auto* last = baseScript;
                while (last->next)
                    last = last->next;
                last->next = newScript;
            }
            else
                baseScript = newScript;

            accumulatedCommands.clear();
        }

        bool ExpectOpeningBrace(const char* keyword)
        {
            MenuToken token;
            if (!ReadToken(token))
                return false;

            if (FirstChar(token) != '{')
            {
                Error(std::format("Expected '{{' after '{}'.", keyword));
                return false;
            }

            return true;
        }

        bool ParseEventScript(GenericEventScript*& baseScript)
        {
            MenuToken token;
            if (!ReadToken(token) || !token.IsCaseInsensitive("{"))
                return false;

            std::string accumulatedCommands;
            m_condition_stack_size = 0;
            auto canStartCondition = true;
            auto bracketNestingLevel = 0;
            auto ifNestingLevel = 0;
            auto constructUniqueId = 0;
            auto blockUniqueId = 0;

            while (true)
            {
                while (true)
                {
                    if (!ReadToken(token))
                        return false;

                    if (FirstChar(token) == '}')
                        break;

                    if (canStartCondition && token.IsCaseInsensitive("if"))
                    {
                        AddConditionsToScript(baseScript, accumulatedCommands);

                        ExpressionStatement statement{};
                        if (!ReadExpression(statement))
                        {
                            Error("Could not read condition expression.");
                            return false;
                        }

                        if (!ExpectOpeningBrace("if"))
                            return false;

                        if (!ConditionStackPush(statement, true, true, ++blockUniqueId, ++constructUniqueId, CONDITION_TYPE_IF))
                        {
                            Error("Could not push onto condition stack.");
                            return false;
                        }

                        ifNestingLevel++;
                        bracketNestingLevel++;
                    }
                    else if (canStartCondition && token.IsCaseInsensitive("elseif"))
                    {
                        if (bracketNestingLevel == ifNestingLevel)
                        {
                            Error("Misplaced 'elseif'.");
                            return false;
                        }

                        ExpressionStatement statement{};
                        if (!ReadExpression(statement))
                        {
                            Error("Could not read condition expression.");
                            return false;
                        }

                        if (!ExpectOpeningBrace("elseif"))
                            return false;

                        ConditionStackModifyTop();
                        if (!ConditionStackPush(statement, true, false, ++blockUniqueId, ConditionStackTop().m_construct_id, CONDITION_TYPE_ELSEIF))
                        {
                            Error("Could not push onto condition stack.");
                            return false;
                        }

                        bracketNestingLevel++;
                    }
                    else if (canStartCondition && token.IsCaseInsensitive("else"))
                    {
                        if (bracketNestingLevel == ifNestingLevel)
                        {
                            Error("Misplaced 'else'.");
                            return false;
                        }

                        if (!ExpectOpeningBrace("else"))
                            return false;

                        ++blockUniqueId;
                        ConditionStackModifyTop();
                        const auto top = ConditionStackTop();
                        if (!ConditionStackPush(top.m_condition, false, false, blockUniqueId, top.m_construct_id, CONDITION_TYPE_ELSE))
                        {
                            Error("Could not push onto condition stack.");
                            return false;
                        }

                        bracketNestingLevel++;
                    }
                    else
                    {
                        AppendScriptToken(accumulatedCommands, token);
                        if (accumulatedCommands.size() + 1 >= MAX_SCRIPT_LENGTH)
                        {
                            Error(std::format("action block too long that starts with: {}", accumulatedCommands));
                            return false;
                        }

                        canStartCondition = token.IsCaseInsensitive("}") || token.IsCaseInsensitive(";");
                    }
                }

                if (m_condition_stack_size == 0)
                    break;

                AddConditionsToScript(baseScript, accumulatedCommands);

                if (!ReadToken(token))
                    return false;

                const auto isElse = token.IsCaseInsensitive("else") || token.IsCaseInsensitive("elseif");
                if (!isElse)
                {
                    if (!ConditionStackPopLevel())
                    {
                        Error("Condition stack encountered an error while popping nested if levels.");
                        return false;
                    }

                    ifNestingLevel--;
                }
                else if (!ConditionStackTop().m_fire_on_true)
                {
                    Error(std::format("Misplaced '{}'.", token.m_string));
                    return false;
                }

                m_tokenizer.UnreadToken();
                bracketNestingLevel--;
            }

            AddConditionsToScript(baseScript, accumulatedCommands);

            if (bracketNestingLevel != 0 || ifNestingLevel != 0)
            {
                Error("Malformed condition structure. Are all brackets well placed?");
                return false;
            }

            return true;
        }

        bool ParseEventHandler(GenericEventHandler*& handlers, const char* name)
        {
            auto* handler = m_memory.Alloc<GenericEventHandler>();
            handler->name = name ? m_memory.Dup(name) : nullptr;
            handler->next = handlers;
            handlers = handler;

            if (!name && !ParseString(handler->name))
                return false;

            return ParseEventScript(handler->eventScript);
        }

        bool ParseKeyHandler(ItemKeyHandler*& handlers, const int key)
        {
            auto* handler = m_memory.Alloc<ItemKeyHandler>();
            handler->key = key;
            if (!ParseEventScript(handler->keyScript))
                return false;

            handler->next = handlers;
            handlers = handler;
            return true;
        }

        bool ParseKeyChar(int& key)
        {
            MenuToken token;
            if (!ReadToken(token))
                return false;

            key = static_cast<unsigned char>(FirstChar(token));
            return true;
        }

        bool ParseVisibilityBits(windowDef_t& window, uint64_t& showBits, uint64_t& hideBits)
        {
            MenuToken token;
            if (!ReadToken(token))
                return false;

            if (!token.IsCaseInsensitive("bits"))
            {
                Error("Expected 'bits( ' after visibilityBits.");
                return false;
            }

            if (!ReadToken(token))
                return false;

            if (token.m_string != "(")
            {
                Error("Expected '(' after 'bits' .");
                return false;
            }

            showBits = 0;
            hideBits = std::numeric_limits<uint64_t>::max();
            auto setNextBitAsHideBit = false;

            while (true)
            {
                if (!ReadToken(token))
                {
                    window.dynamicFlags[0] |= WINDOW_FLAG_VISIBLE;
                    return true;
                }

                if (token.m_type == MenuTokenType::NUMBER)
                {
                    // The engine shifts by the low byte of the number without a range check, which either fails with a confusing
                    // message or sets an unrelated bit, so out of range bits are an error here
                    if (token.m_int_value < 0 || token.m_int_value >= 64)
                    {
                        Error(std::format("visibility bit {} is out of range, bits must be from 0 to 63", token.m_int_value));
                        return false;
                    }
                    const auto bit = 1ull << token.m_int_value;
                    if (setNextBitAsHideBit)
                    {
                        if (showBits & bit)
                        {
                            Error(std::format("Cannot have bit {} set and reset at the same time.", token.m_int_value));
                            return false;
                        }

                        hideBits &= ~bit;
                        setNextBitAsHideBit = false;
                    }
                    else
                    {
                        if (!(hideBits & bit))
                        {
                            Error(std::format("Cannot have bit {} set and reset at the same time.", token.m_int_value));
                            return false;
                        }

                        showBits |= bit;
                    }
                }
                else if (token.m_string == "!")
                {
                    if (setNextBitAsHideBit)
                    {
                        Error("Expected an integer after '!' but found another '!' .");
                        return false;
                    }

                    setNextBitAsHideBit = true;
                }
                else if (token.m_string == ")")
                {
                    if (setNextBitAsHideBit)
                    {
                        Error("Expected an integer after '!' but found ')' .");
                        return false;
                    }

                    if (!showBits && hideBits == std::numeric_limits<uint64_t>::max())
                    {
                        Error("No bits specified.");
                        return false;
                    }

                    window.dynamicFlags[0] |= WINDOW_FLAG_VISIBLE;
                    return true;
                }
                else
                {
                    if (setNextBitAsHideBit)
                        Error(std::format("Expected an integer after '!' but found {}", token.m_string));
                    else if (showBits || hideBits != std::numeric_limits<uint64_t>::max())
                        Error(std::format("Expected an integer or a closing ')' but found {}", token.m_string));
                    else
                        Error(std::format("Expected an integer but found {}", token.m_string));
                    return false;
                }
            }
        }

        bool ParseVisible(windowDef_t& window, ExpressionStatement& visibleExp)
        {
            MenuToken token;
            if (!ReadToken(token))
                return false;

            if (token.IsCaseInsensitive("when") || token.IsCaseInsensitive("if"))
            {
                window.dynamicFlags[0] |= WINDOW_FLAG_VISIBLE;

                // When the expression cannot be compiled the game uses the number value of the keyword instead
                if (WithFailuresTolerated(
                        [&]
                        {
                            return ReadExpression(visibleExp);
                        }))
                {
                    return true;
                }
            }

            if (std::atoi(token.m_string.c_str()))
                window.dynamicFlags[0] |= WINDOW_FLAG_VISIBLE;

            return true;
        }

        bool ParseFrame(windowDef_t& window)
        {
            window.frameTexSize = 0.5f;
            window.frameSize = 0.0f;
            if (!ParseFloat(window.frameSize) || !ParseFloat(window.frameTexSize))
                return false;

            auto sides = 0;
            while (ParseFlagOptional(sides))
            {
                if (sides < 0 || sides > 255)
                {
                    Error(std::format("frame side value out of range '{}'", sides));
                    return false;
                }

                window.frameSides = static_cast<char>(static_cast<unsigned char>(window.frameSides) | sides);
            }

            if (!window.frameSides)
                window.frameSides = static_cast<char>(-1);

            return true;
        }

        // =========================================================
        // Asset global def
        // =========================================================

        bool ParseAssetGlobalDef()
        {
            MenuToken token;
            if (!ReadToken(token) || !token.IsCaseInsensitive("{"))
                return false;

            while (true)
            {
                if (!ReadToken(token))
                    return false;

                if (token.IsCaseInsensitive(";"))
                    continue;

                if (token.IsCaseInsensitive("}"))
                    return true;

                if (token.IsCaseInsensitive("fadeClamp"))
                {
                    if (!ParseFloat(m_load_state.m_global_values.m_fade_clamp))
                        return false;
                    m_load_state.m_file_overrides.m_fade_clamp = m_load_state.m_global_values.m_fade_clamp;
                }
                else if (token.IsCaseInsensitive("fadeCycle"))
                {
                    if (!ParseInt(m_load_state.m_global_values.m_fade_cycle))
                        return false;
                    m_load_state.m_file_overrides.m_fade_cycle = m_load_state.m_global_values.m_fade_cycle;
                }
                else if (token.IsCaseInsensitive("fadeAmount"))
                {
                    if (!ParseFloat(m_load_state.m_global_values.m_fade_amount))
                        return false;
                    m_load_state.m_file_overrides.m_fade_amount = m_load_state.m_global_values.m_fade_amount;
                }
                else if (token.IsCaseInsensitive("fadeInAmount"))
                {
                    if (!ParseFloat(m_load_state.m_global_values.m_fade_in_amount))
                        return false;
                    m_load_state.m_file_overrides.m_fade_in_amount = m_load_state.m_global_values.m_fade_in_amount;
                }
                else
                {
                    Warn(std::format("Unknown token {} in assetGlobalDef. Valid commands are 'fadeClamp', 'fadeCycle', 'fadeAmount', and 'fadeInAmount'",
                                     token.m_string));
                }
            }
        }

        // =========================================================
        // Menus
        // =========================================================

        using MenuKeywordFunc = bool (MenuFileParser::*)(menuDef_t& menu);
        using ItemKeywordFunc = bool (MenuFileParser::*)(itemDef_s& item);

        static const std::unordered_map<std::string, MenuKeywordFunc>& MenuKeywords();
        static const std::unordered_map<std::string, ItemKeywordFunc>& ItemKeywords();

        void InitMenu(menuDef_t& menu) const
        {
            menu = {};
            menu.cursorItem[0] = -1;
            menu.fadeAmount = m_load_state.m_global_values.m_fade_amount;
            menu.fadeInAmount = m_load_state.m_global_values.m_fade_in_amount;
            menu.fadeClamp = m_load_state.m_global_values.m_fade_clamp;
            menu.fadeCycle = m_load_state.m_global_values.m_fade_cycle;
            menu.imageTrack = 0;
            menu.ui3dWindowId = -1;
            menu.priority = 2;
            menu.openSlideSpeed = -1;
            menu.closeSlideSpeed = -1;
            menu.openSlideDirection = -1;
            menu.closeSlideDirection = -1;
            menu.openFadingTime = -1;
            menu.closeFadingTime = -1;
            menu.slideTimeCounter = -1;
            menu.fadeTimeCounter = -1;
            menu.showBits = 0;
            menu.hideBits = std::numeric_limits<uint64_t>::max();
            WindowInit(menu.window);
        }

        bool ParseMenuDef(std::vector<ParsedMenu>& menus)
        {
            auto* menu = m_memory.Alloc<menuDef_t>();
            InitMenu(*menu);

            m_current_items.clear();
            m_current_dependencies.clear();
            m_current_dependency_set.clear();

            if (!ParseMenuBody(*menu))
                return false;

            if (!menu->window.name)
            {
                Error("menu has no name");
                return false;
            }

            // Menu_PostParse
            menu->itemCount = static_cast<int>(m_current_items.size());
            if (!m_current_items.empty())
            {
                menu->items = m_memory.Alloc<itemDef_s*>(m_current_items.size());
                std::ranges::copy(m_current_items, menu->items);
            }

            if (menu->fullScreen)
            {
                menu->window.rect.x = 0.0f;
                menu->window.rect.y = 0.0f;
                menu->window.rect.w = 640.0f;
                menu->window.rect.h = 480.0f;
            }

            UpdateMenuPosition(*menu);

            menus.emplace_back(ParsedMenu{.m_menu = menu, .m_dependencies = std::move(m_current_dependencies)});
            m_current_dependencies = {};
            m_current_dependency_set.clear();
            return true;
        }

        static void UpdateMenuPosition(menuDef_t& menu)
        {
            auto x = menu.window.rect.x;
            auto y = menu.window.rect.y;
            if (menu.window.border)
            {
                x += menu.window.borderSize;
                y += menu.window.borderSize;
            }

            for (auto i = 0; i < menu.itemCount; i++)
            {
                auto& item = *menu.items[i];
                auto itemX = x;
                auto itemY = y;
                if (item.window.border)
                {
                    itemX += item.window.borderSize;
                    itemY += item.window.borderSize;
                }

                item.window.rect = item.window.rectClient;
                item.window.rect.x += itemX;
                item.window.rect.y += itemY;
                if (!item.window.rect.horzAlign && !item.window.rect.vertAlign)
                {
                    item.window.rect.horzAlign = menu.window.rect.horzAlign;
                    item.window.rect.vertAlign = menu.window.rect.vertAlign;
                }

                if (IsTextDefType(item.dataType) && item.typeData.textDef)
                {
                    auto& textRect = item.typeData.textDef->textRect[0];
                    textRect.w = 0.0f;
                    textRect.h = 0.0f;
                    textRect.horzAlign = 0;
                    textRect.vertAlign = 0;
                }
            }
        }

        bool ParseMenuBody(menuDef_t& menu)
        {
            MenuToken token;
            if (!ReadToken(token) || FirstChar(token) != '{')
                return false;

            const auto& keywords = MenuKeywords();
            while (true)
            {
                if (!ReadToken(token))
                {
                    Error("end of file inside menu");
                    return false;
                }

                if (FirstChar(token) == '}')
                    return true;

                if (FirstChar(token) == ';')
                    continue;

                auto keyword = token.m_string;
                utils::MakeStringLowerCase(keyword);
                const auto foundKeyword = keywords.find(keyword);
                if (foundKeyword == keywords.end())
                {
                    Warn(std::format("unknown menu keyword {}", token.m_string));
                    continue;
                }

                if (!(this->*foundKeyword->second)(menu))
                {
                    Error(std::format("couldn't parse menu keyword {}", token.m_string));
                    return false;
                }
            }
        }

        bool MenuName(menuDef_t& menu)
        {
            if (!ParseString(menu.window.name))
                return false;

            auto* name = const_cast<char*>(menu.window.name);
            utils::MakeStringLowerCase(name);
            return true;
        }

        bool MenuFullscreen(menuDef_t& menu)
        {
            return ParseInt(menu.fullScreen);
        }

        bool MenuRect(menuDef_t& menu)
        {
            const auto result = ParseRect(menu.window.rect);
            menu.initialRectInfo = menu.window.rect;
            return result;
        }

        bool MenuStyle(menuDef_t& menu)
        {
            return ParseByte(menu.window.style);
        }

        bool MenuVisible(menuDef_t& menu)
        {
            return ParseVisible(menu.window, menu.visibleExp);
        }

        bool MenuVisibilityBits(menuDef_t& menu)
        {
            return ParseVisibilityBits(menu.window, menu.showBits, menu.hideBits);
        }

        bool MenuOnOpen(menuDef_t& menu)
        {
            return ParseEventHandler(menu.onEvent, "onOpen");
        }

        bool MenuOnFocus(menuDef_t& menu)
        {
            return ParseEventHandler(menu.onEvent, "onFocus");
        }

        bool MenuLeaveFocus(menuDef_t& menu)
        {
            return ParseEventHandler(menu.onEvent, "leaveFocus");
        }

        bool MenuOnClose(menuDef_t& menu)
        {
            return ParseEventHandler(menu.onEvent, "onClose");
        }

        bool MenuOnEsc(menuDef_t& menu)
        {
            return ParseEventHandler(menu.onEvent, "onESC");
        }

        bool MenuBorder(menuDef_t& menu)
        {
            return ParseByte(menu.window.border);
        }

        bool MenuBorderSize(menuDef_t& menu)
        {
            return ParseFloat(menu.window.borderSize);
        }

        bool MenuBackColor(menuDef_t& menu)
        {
            return ParseColor(menu.window.backColor);
        }

        bool MenuForeColor(menuDef_t& menu)
        {
            if (!ParseColor(menu.window.foreColor))
                return false;

            menu.window.dynamicFlags[0] |= WINDOW_FLAG_FORECOLOR_SET;
            return true;
        }

        bool MenuBorderColor(menuDef_t& menu)
        {
            return ParseColor(menu.window.borderColor);
        }

        bool MenuFocusColor(menuDef_t& menu)
        {
            return ParseColor(menu.focusColor);
        }

        bool MenuDisableColor(menuDef_t& menu)
        {
            return ParseColor(menu.disableColor);
        }

        bool MenuOutlineColor(menuDef_t& menu)
        {
            return ParseColor(menu.window.outlineColor);
        }

        bool MenuBackground(menuDef_t& menu)
        {
            return ParseMaterial(menu.window.background);
        }

        bool MenuOwnerDraw(menuDef_t& menu)
        {
            return ParseInt(menu.window.ownerDraw);
        }

        bool MenuOwnerDrawFlag(menuDef_t& menu)
        {
            auto flag = 0;
            if (!ParseInt(flag))
                return false;

            menu.window.ownerDrawFlags |= flag;
            return true;
        }

        bool MenuOutOfBoundsClick(menuDef_t& menu)
        {
            menu.window.staticFlags |= WINDOW_FLAG_OUT_OF_BOUNDS_CLICK;
            return true;
        }

        bool MenuSoundLoop(menuDef_t& menu)
        {
            MenuToken token;
            if (!ReadToken(token))
                return false;

            if (!token.m_string.empty())
                menu.soundName = Dup(token.m_string);

            return true;
        }

        bool MenuItemDef(menuDef_t& menu)
        {
            if (m_current_items.size() >= MAX_ITEMS_PER_MENU)
            {
                Error(std::format("Menu {} has too many items, the maximum is {}", menu.window.name ? menu.window.name : "", MAX_ITEMS_PER_MENU));
                return false;
            }

            auto* item = m_memory.Alloc<itemDef_s>();
            InitItem(*item, menu.imageTrack);
            ValidateTypeData(*item);

            std::vector<animParamsDef_t*> animStates;
            auto* previousAnimStates = m_current_anim_states;
            m_current_anim_states = &animStates;

            const auto success = ParseItemBody(*item);

            m_current_anim_states = previousAnimStates;

            if (!success)
                return false;

            // Item_PostParse
            if (item->animInfo)
            {
                const auto stateCount = static_cast<size_t>(item->animInfo->animStateCount);
                item->animInfo->animStates = m_memory.Alloc<animParamsDef_t*>(stateCount);
                for (auto i = 0uz; i < stateCount && i < animStates.size(); i++)
                    item->animInfo->animStates[i] = animStates[i];
            }

            FinalizeItemTypeData(*item);

            // The parent is not set: the game sets it when loading the menu (Load_MenuAsset) and the zone writer would write
            // the address, which makes the output differ between runs
            m_current_items.emplace_back(item);
            return true;
        }

        bool MenuExp(menuDef_t& menu)
        {
            MenuToken token;
            if (!ReadToken(token))
                return false;

            if (token.IsCaseInsensitive("visible"))
            {
                if (!ReadToken(token))
                {
                    Error("line ended early after \"visible\"");
                    return false;
                }

                if (!token.IsCaseInsensitive("when"))
                {
                    Error(std::format("Expected 'when' after \"visible\" but found \"{}\"", token.m_string));
                    return false;
                }

                menu.window.dynamicFlags[0] |= WINDOW_FLAG_VISIBLE;
                return ReadExpression(menu.visibleExp);
            }

            if (token.IsCaseInsensitive("rect"))
            {
                if (!ReadToken(token))
                {
                    Error("line ended early after \"exp rect\"");
                    return false;
                }

                if (token.IsCaseInsensitive("X"))
                    return ReadExpression(menu.rectXExp);
                if (token.IsCaseInsensitive("Y"))
                    return ReadExpression(menu.rectYExp);

                Error(std::format("Expected 'X' or 'Y' after \"exp rect\" but found \"{}\"", token.m_string));
                return false;
            }

            return false;
        }

        bool MenuPopup(menuDef_t& menu)
        {
            menu.window.staticFlags |= WINDOW_FLAG_POPUP;
            return true;
        }

        bool MenuFadeClamp(menuDef_t& menu)
        {
            return ParseFloat(menu.fadeClamp);
        }

        bool MenuFadeCycle(menuDef_t& menu)
        {
            return ParseInt(menu.fadeCycle);
        }

        bool MenuFadeAmount(menuDef_t& menu)
        {
            return ParseFloat(menu.fadeAmount);
        }

        bool MenuFadeInAmount(menuDef_t& menu)
        {
            return ParseFloat(menu.fadeInAmount);
        }

        bool MenuExecKey(menuDef_t& menu)
        {
            auto key = 0;
            return ParseKeyChar(key) && ParseKeyHandler(menu.onKey, key);
        }

        bool MenuExecKeyInt(menuDef_t& menu)
        {
            auto key = 0;
            return ParseInt(key) && ParseKeyHandler(menu.onKey, key);
        }

        bool MenuBlurWorld(menuDef_t& menu)
        {
            if (!ParseFloat(menu.blurRadius))
                return false;

            if (menu.blurRadius >= 0.0f)
                return true;

            Error(std::format("blur must be >= 0; {} is invalid", menu.blurRadius));
            return false;
        }

        bool MenuLegacySplitScreenScale(menuDef_t& menu)
        {
            menu.window.staticFlags |= WINDOW_FLAG_LEGACY_SPLIT_SCREEN_SCALE;
            return true;
        }

        bool MenuHiddenDuringScope(menuDef_t& menu)
        {
            menu.window.staticFlags |= WINDOW_FLAG_HIDDEN_DURING_SCOPE;
            return true;
        }

        bool MenuHiddenDuringFlashbang(menuDef_t& menu)
        {
            menu.window.staticFlags |= WINDOW_FLAG_HIDDEN_DURING_FLASHBANG;
            return true;
        }

        bool MenuHiddenDuringUi(menuDef_t& menu)
        {
            menu.window.staticFlags |= WINDOW_FLAG_HIDDEN_DURING_UI;
            return true;
        }

        bool MenuAllowedBinding(menuDef_t& menu)
        {
            if (menu.allowedBinding)
                Warn("Only one 'allowedBinding' is supported");

            return ParseString(menu.allowedBinding);
        }

        bool MenuAllowSignIn(menuDef_t& menu)
        {
            menu.window.staticFlags |= WINDOW_FLAG_ALLOW_SIGN_IN;
            return true;
        }

        bool MenuUi3dWindowId(menuDef_t& menu)
        {
            return ParseInt(menu.ui3dWindowId);
        }

        bool MenuPriority(menuDef_t& menu)
        {
            return ParseInt(menu.priority);
        }

        bool ParsePositiveInt(int& out, const char* name)
        {
            auto value = 0;
            if (!ParseInt(value))
                return false;

            if (value <= 0)
            {
                Error(std::format("{} cannot be negative or zero; {} is invalid", name, value));
                return false;
            }

            out = value;
            return true;
        }

        bool ParseSlideDirection(int& out, const char* name)
        {
            auto value = 0;
            if (!ParseInt(value))
                return false;

            if (value < 0 || value > 3)
            {
                Error(std::format("{} must be between 0 and 3. {} is invalid", name, value));
                return false;
            }

            out = value;
            return true;
        }

        bool MenuOpenSlideSpeed(menuDef_t& menu)
        {
            return ParsePositiveInt(menu.openSlideSpeed, "openSlideSpeed");
        }

        bool MenuCloseSlideSpeed(menuDef_t& menu)
        {
            return ParsePositiveInt(menu.closeSlideSpeed, "closeSlideSpeed");
        }

        bool MenuOpenSlideDirection(menuDef_t& menu)
        {
            return ParseSlideDirection(menu.openSlideDirection, "openSlideDirection");
        }

        bool MenuCloseSlideDirection(menuDef_t& menu)
        {
            return ParseSlideDirection(menu.closeSlideDirection, "closeSlideDirection");
        }

        bool MenuOpenFadingTime(menuDef_t& menu)
        {
            return ParsePositiveInt(menu.openFadingTime, "openFadingTime");
        }

        bool MenuCloseFadingTime(menuDef_t& menu)
        {
            return ParsePositiveInt(menu.closeFadingTime, "closeFadingTime");
        }

        bool MenuControl(menuDef_t& menu)
        {
            return ParseInt(menu.control);
        }

        bool MenuFrame(menuDef_t& menu)
        {
            return ParseFrame(menu.window);
        }

        // =========================================================
        // Items
        // =========================================================

        static void InitItem(itemDef_s& item, const int imageTrack)
        {
            item = {};
            item.imageTrack = imageTrack;
            item.ui3dWindowId = -1;
            item.showBits = 0;
            item.hideBits = std::numeric_limits<uint64_t>::max();
            WindowInit(item.window);
        }

        template<typename... T> void* AllocLargest()
        {
            constexpr auto size = std::max({sizeof(T)...});
            return m_memory.AllocRaw(size);
        }

        textDef_s* AllocTextDef()
        {
            auto* textDef = static_cast<textDef_s*>(AllocLargest<textDef_s, imageDef_s, ownerDrawDef_s, focusItemDef_s>());
            textDef->textscale = DEFAULT_TEXT_SCALE;
            return textDef;
        }

        focusItemDef_s* AllocFocusItemDef()
        {
            return static_cast<focusItemDef_s*>(AllocLargest<focusItemDef_s, gameMsgDef_s>());
        }

        void* AllocFocusTypeData()
        {
            return AllocLargest<listBoxDef_s, multiDef_s, editFieldDef_s, enumDvarDef_s>();
        }

        // Item_ValidateTypeData. Type data is always allocated at the size of its largest union member.
        // Changing the type after the type data exists is rejected by ItemType.
        void ValidateTypeData(itemDef_s& item)
        {
            if (item.typeData.data)
                return;

            item.dataType = item.type;
            switch (item.type)
            {
            case ITEM_TYPE_EDITFIELD:
            case ITEM_TYPE_NUMERICFIELD:
            case ITEM_TYPE_VALIDFILEFIELD:
            case ITEM_TYPE_UPREDITFIELD:
            case ITEM_TYPE_YESNO:
            case ITEM_TYPE_BIND:
            case ITEM_TYPE_BIND2:
            case ITEM_TYPE_DECIMALFIELD:
            case ITEM_TYPE_SLIDER:
            case ITEM_TYPE_ALPHANUMERICFIELD:
            {
                auto* textDef = AllocTextDef();
                item.typeData.textDef = textDef;
                textDef->textTypeData.focusItemDef = AllocFocusItemDef();
                textDef->textTypeData.focusItemDef->focusTypeData.data = AllocFocusTypeData();

                if (item.type == ITEM_TYPE_EDITFIELD || item.type == ITEM_TYPE_VALIDFILEFIELD || item.type == ITEM_TYPE_NUMERICFIELD
                    || item.type == ITEM_TYPE_UPREDITFIELD || item.type == ITEM_TYPE_DECIMALFIELD || item.type == ITEM_TYPE_ALPHANUMERICFIELD)
                {
                    auto* editField = textDef->textTypeData.focusItemDef->focusTypeData.editField;
                    if (!editField->maxPaintChars)
                        editField->maxPaintChars = DEFAULT_MAX_PAINT_CHARS;
                }
                break;
            }

            case ITEM_TYPE_DVARENUM:
            case ITEM_TYPE_MULTI:
            case ITEM_TYPE_LISTBOX:
            {
                auto* textDef = AllocTextDef();
                item.typeData.textDef = textDef;
                textDef->textTypeData.focusItemDef = AllocFocusItemDef();
                textDef->textTypeData.focusItemDef->focusTypeData.data = AllocFocusTypeData();
                break;
            }

            case ITEM_TYPE_IMAGE:
            case ITEM_TYPE_OWNERDRAW:
            case ITEM_TYPE_OD_BUTTON:
            case ITEM_TYPE_BUTTON_NO_TEXT:
                item.typeData.data = AllocLargest<textDef_s, imageDef_s, ownerDrawDef_s, focusItemDef_s>();
                break;

            case ITEM_TYPE_TEXT:
            case ITEM_TYPE_OWNERDRAW_TEXT:
                item.typeData.textDef = AllocTextDef();
                break;

            case ITEM_TYPE_BUTTON:
            case ITEM_TYPE_OD_TEXT_BUTTON:
            {
                auto* textDef = AllocTextDef();
                item.typeData.textDef = textDef;
                textDef->textTypeData.focusItemDef = AllocFocusItemDef();
                break;
            }

            case ITEM_TYPE_GAME_MESSAGE_WINDOW:
            {
                auto* textDef = AllocTextDef();
                item.typeData.textDef = textDef;
                textDef->textTypeData.data = AllocFocusItemDef();
                break;
            }

            default:
                break;
            }
        }

        // Neither the engine nor the zone format can load the type data of some types, do not write it
        void FinalizeItemTypeData(itemDef_s& item) const
        {
            if (item.type == ITEM_TYPE_DECIMALFIELD && item.typeData.data)
            {
                Warn(std::format("Item \"{}\" uses ITEM_TYPE_DECIMALFIELD which the game cannot load from fastfiles, its type data is dropped",
                                 item.window.name ? item.window.name : ""));
                item.typeData.data = nullptr;
            }
        }

        textDef_s* GetTextDef(const itemDef_s& item) const
        {
            if (IsTextDefType(item.dataType) && item.typeData.textDef)
                return item.typeData.textDef;

            Error(std::format("Item type {} does not support text properties", item.type));
            return nullptr;
        }

        focusItemDef_s* GetFocusItemDef(const itemDef_s& item) const
        {
            if (item.dataType == ITEM_TYPE_BUTTON_NO_TEXT || item.dataType == ITEM_TYPE_OD_BUTTON)
                return item.typeData.blankButtonDef;

            if (IsFocusDefType(item.dataType) && item.typeData.textDef && item.typeData.textDef->textTypeData.focusItemDef)
                return item.typeData.textDef->textTypeData.focusItemDef;

            Error(std::format("Item type {} does not support focus properties", item.type));
            return nullptr;
        }

        listBoxDef_s* GetListBoxDef(const itemDef_s& item) const
        {
            if (item.dataType == ITEM_TYPE_LISTBOX && item.typeData.textDef && item.typeData.textDef->textTypeData.focusItemDef)
                return item.typeData.textDef->textTypeData.focusItemDef->focusTypeData.listBox;

            Error("Menu Error: Expecting type: ITEM_TYPE_LISTBOX");
            return nullptr;
        }

        editFieldDef_s* GetEditFieldDef(const itemDef_s& item) const
        {
            if (IsEditFieldType(item.dataType) && item.typeData.textDef && item.typeData.textDef->textTypeData.focusItemDef)
                return item.typeData.textDef->textTypeData.focusItemDef->focusTypeData.editField;

            Error("Menu Error: Expecting type: ITEM_TYPE_EDITFIELD, ITEM_TYPE_NUMERICFIELD, ITEM_TYPE_DECIMALFIELD, ITEM_TYPE_VALIDFILEFIELD, "
                  "ITEM_TYPE_UPREDITFIELD, ITEM_TYPE_YESNO, ITEM_TYPE_BIND, ITEM_TYPE_SLIDER, ITEM_TYPE_ALPHANUMERICFIELD");
            return nullptr;
        }

        multiDef_s* GetMultiDef(const itemDef_s& item) const
        {
            if (item.dataType == ITEM_TYPE_MULTI && item.typeData.textDef && item.typeData.textDef->textTypeData.focusItemDef)
                return item.typeData.textDef->textTypeData.focusItemDef->focusTypeData.multi;

            Error("Menu Error: Expecting type: ITEM_TYPE_MULTI");
            return nullptr;
        }

        enumDvarDef_s* GetEnumDvarDef(const itemDef_s& item) const
        {
            if (item.dataType == ITEM_TYPE_DVARENUM && item.typeData.textDef && item.typeData.textDef->textTypeData.focusItemDef)
                return item.typeData.textDef->textTypeData.focusItemDef->focusTypeData.enumDvar;

            Error("Menu Error: Expecting type: ITEM_TYPE_DVARENUM");
            return nullptr;
        }

        gameMsgDef_s* GetGameMsgDef(const itemDef_s& item) const
        {
            if (item.dataType == ITEM_TYPE_GAME_MESSAGE_WINDOW && item.typeData.textDef)
                return item.typeData.textDef->textTypeData.gameMsgDef;

            Error("Menu Error: Expecting type: ITEM_TYPE_GAME_MESSAGE_WINDOW");
            return nullptr;
        }

        ownerDrawDef_s* GetOwnerDrawDef(const itemDef_s& item) const
        {
            if (item.dataType == ITEM_TYPE_OWNERDRAW && item.typeData.ownerDrawDef)
                return item.typeData.ownerDrawDef;

            Error("Menu Error: Expecting type: ITEM_TYPE_OWNERDRAW");
            return nullptr;
        }

        bool ParseItemBody(itemDef_s& item)
        {
            MenuToken token;
            if (!ReadToken(token) || FirstChar(token) != '{')
                return false;

            const auto& keywords = ItemKeywords();
            while (true)
            {
                if (!ReadToken(token))
                {
                    Error("end of file inside menu item");
                    return false;
                }

                if (FirstChar(token) == '}')
                    return true;

                if (FirstChar(token) == ';')
                    continue;

                auto keyword = token.m_string;
                utils::MakeStringLowerCase(keyword);
                const auto foundKeyword = keywords.find(keyword);
                if (foundKeyword == keywords.end())
                {
                    Warn(std::format("unknown menu item keyword {}", token.m_string));
                    continue;
                }

                if (!(this->*foundKeyword->second)(item))
                {
                    Error(std::format("couldn't parse menu item keyword {}", token.m_string));
                    return false;
                }
            }
        }

        bool ItemName(itemDef_s& item)
        {
            return ParseString(item.window.name);
        }

        bool ItemText(itemDef_s& item)
        {
            auto* textDef = GetTextDef(item);
            return textDef && ParseString(textDef->text);
        }

        bool ItemTextFile([[maybe_unused]] itemDef_s& item)
        {
            Error("textfile is not supported when building fastfiles");
            return false;
        }

        bool ItemTextSaveGame(itemDef_s& item)
        {
            auto* textDef = GetTextDef(item);
            if (!textDef)
                return false;

            textDef->text = m_memory.Dup("savegameinfo");
            textDef->itemFlags |= ITEM_FLAG_SAVE_GAME_INFO;
            return true;
        }

        bool ItemTextCinematicSubtitle(itemDef_s& item)
        {
            auto* textDef = GetTextDef(item);
            if (!textDef)
                return false;

            textDef->text = m_memory.Dup("cinematicsubtitle");
            textDef->itemFlags |= ITEM_FLAG_CINEMATIC_SUBTITLE;
            return true;
        }

        bool ItemGroup(itemDef_s& item)
        {
            return ParseString(item.window.group);
        }

        bool ItemRect(itemDef_s& item)
        {
            return ParseRect(item.window.rectClient);
        }

        bool ItemOrigin(itemDef_s& item)
        {
            auto x = 0;
            auto y = 0;
            if (!ParseInt(x) || !ParseInt(y))
                return false;

            item.window.rectClient.x += static_cast<float>(x);
            item.window.rectClient.y += static_cast<float>(y);
            return true;
        }

        bool ItemStyle(itemDef_s& item)
        {
            return ParseByte(item.window.style);
        }

        bool ItemDecoration(itemDef_s& item)
        {
            item.window.staticFlags |= WINDOW_FLAG_DECORATION;
            return true;
        }

        bool SetListBoxFlag(itemDef_s& item, int listBoxDef_s::* member)
        {
            ValidateTypeData(item);
            auto* listBox = GetListBoxDef(item);
            if (!listBox)
                return false;

            listBox->*member = 1;
            return true;
        }

        bool ItemNotSelectable(itemDef_s& item)
        {
            return SetListBoxFlag(item, &listBoxDef_s::notselectable);
        }

        bool ItemNoScrollBars(itemDef_s& item)
        {
            return SetListBoxFlag(item, &listBoxDef_s::noScrollBars);
        }

        bool ItemModal(itemDef_s& item)
        {
            item.window.modal = 1;
            return true;
        }

        bool ItemFrame(itemDef_s& item)
        {
            return ParseFrame(item.window);
        }

        bool ItemNoBlinkingHighlight(itemDef_s& item)
        {
            return SetListBoxFlag(item, &listBoxDef_s::noBlinkingHighlight);
        }

        bool ItemUsePaging(itemDef_s& item)
        {
            return SetListBoxFlag(item, &listBoxDef_s::usePaging);
        }

        bool ItemAutoWrapped(itemDef_s& item)
        {
            item.window.staticFlags |= WINDOW_FLAG_AUTO_WRAPPED;
            return true;
        }

        bool ItemHorizontalScroll(itemDef_s& item)
        {
            item.window.staticFlags |= WINDOW_FLAG_HORIZONTAL_SCROLL;
            return true;
        }

        bool ItemType(itemDef_s& item)
        {
            if (!ParseInt(item.type))
                return false;

            if (item.typeData.data && item.dataType != item.type)
            {
                // The engine only warns about this, but the type data would be written as the data of a different type
                Error(std::format("Attempting to change type from {} to {}. Move the type definition higher up in the itemDef.", item.dataType, item.type));
                return false;
            }

            ValidateTypeData(item);
            return true;
        }

        bool ItemElementWidth(itemDef_s& item)
        {
            ValidateTypeData(item);
            auto* listBox = GetListBoxDef(item);
            return listBox && ParseFloat(listBox->elementWidth);
        }

        bool ItemElementHeight(itemDef_s& item)
        {
            ValidateTypeData(item);
            auto* listBox = GetListBoxDef(item);
            return listBox && ParseFloat(listBox->elementHeight);
        }

        bool ItemSpecial(itemDef_s& item)
        {
            auto* listBox = GetListBoxDef(item);
            return listBox && ParseFloat(listBox->special);
        }

        bool ItemElementType(itemDef_s& item)
        {
            ValidateTypeData(item);
            if (!item.typeData.data)
                return false;

            auto* listBox = GetListBoxDef(item);
            if (!listBox)
                return false;

            // The game ignores values it cannot parse
            const auto parseElementStyle = [this](int& elementStyle)
            {
                return WithFailuresTolerated(
                    [&]
                    {
                        return ParseInt(elementStyle);
                    });
            };

            parseElementStyle(listBox->columnInfo[0].elementStyle);
            for (auto i = 1; i < MAX_LISTBOX_COLUMNS; i++)
                listBox->columnInfo[i].elementStyle = listBox->columnInfo[0].elementStyle;

            for (auto i = 1; i < listBox->numColumns && i < MAX_LISTBOX_COLUMNS; i++)
            {
                listBox->columnInfo[i].elementStyle = 0;
                parseElementStyle(listBox->columnInfo[i].elementStyle);
            }

            return true;
        }

        bool ItemColumns(itemDef_s& item)
        {
            ValidateTypeData(item);
            if (!item.typeData.data)
                return false;

            auto* listBox = GetListBoxDef(item);
            if (!listBox)
                return false;

            auto count = 0;
            if (!ParseInt(count))
                return false;

            count = std::min(count, MAX_LISTBOX_COLUMNS);
            if (!CanSetColumnCount(*listBox, count, "columns"))
                return false;

            listBox->numColumns = count;
            for (auto i = 0; i < count; i++)
            {
                auto pos = 0;
                auto width = 0;
                auto maxChars = 0;
                if (!ParseInt(pos) || !ParseInt(width) || !ParseInt(maxChars))
                    return false;

                auto& column = listBox->columnInfo[i];
                column.rect.x = static_cast<float>(pos);
                column.rect.w = static_cast<float>(width);
                column.rect.h = listBox->elementHeight;
                column.maxChars = maxChars;

                auto align = 0;
                column.rect.horzAlign = ParseOptionalIntOnLine(align) ? align : 0;
            }

            return true;
        }

        void AllocMenuRows(listBoxDef_s& listBox, const int cellCount) const
        {
            listBox.rows = listBox.maxRows > 0 ? m_memory.Alloc<MenuRow>(static_cast<size_t>(listBox.maxRows)) : nullptr;
            for (auto i = 0; i < listBox.maxRows; i++)
                listBox.rows[i].cells = cellCount > 0 ? m_memory.Alloc<MenuCell>(static_cast<size_t>(cellCount)) : nullptr;
        }

        char* AllocCellString(const int maxChars) const
        {
            return maxChars > 0 ? static_cast<char*>(m_memory.AllocRaw(static_cast<size_t>(maxChars))) : nullptr;
        }

        // The cells of list box rows are written with the number of columns, so it must match the cells that were allocated
        bool CanSetColumnCount(const listBoxDef_s& listBox, const int count, const char* keyword) const
        {
            if (count < 0)
            {
                Error(std::format("{} has a negative number of columns", keyword));
                return false;
            }

            if (listBox.rows && listBox.maxRows > 0 && count != listBox.numColumns)
            {
                Error(std::format("{} cannot change the number of columns after menuarea or menuitemsdef created the rows", keyword));
                return false;
            }

            return true;
        }

        bool CheckRowMemory(const int maxRows, const std::vector<int>& cellMaxChars, const size_t extraBytesPerRow) const
        {
            // 64 bit arithmetic so the sum cannot overflow like size_t on x86, compared by division so the product cannot either
            auto bytesPerRow = static_cast<uint64_t>(sizeof(MenuRow) + cellMaxChars.size() * sizeof(MenuCell) + extraBytesPerRow);
            for (const auto maxChars : cellMaxChars)
            {
                if (maxChars < 0)
                {
                    Error(std::format("list box cells cannot have a negative maxChars ({})", maxChars));
                    return false;
                }
                bytesPerRow += static_cast<uint64_t>(maxChars);
            }

            if (maxRows > 0 && bytesPerRow > MAX_LISTBOX_ROWS_MEMORY / static_cast<uint64_t>(maxRows))
            {
                Error(std::format("list box with {} rows of {} bytes needs more memory than the game can provide", maxRows, bytesPerRow));
                return false;
            }

            return true;
        }

        bool ItemUserArea(itemDef_s& item)
        {
            ValidateTypeData(item);
            if (!item.typeData.data)
                return false;

            auto* listBox = GetListBoxDef(item);
            if (!listBox)
                return false;

            auto count = 0;
            if (!ParseInt(count))
                return false;

            count = std::min(count, MAX_LISTBOX_COLUMNS);
            if (!CanSetColumnCount(*listBox, count, "userarea"))
                return false;

            listBox->numColumns = count;
            for (auto i = 0; i < count; i++)
            {
                auto x = 0.0f;
                auto y = 0.0f;
                auto w = 0.0f;
                auto h = 0.0f;
                auto maxChars = 0;
                if (!ParseFloat(x) || !ParseFloat(y) || !ParseFloat(w) || !ParseFloat(h) || !ParseInt(maxChars))
                    return false;

                auto& column = listBox->columnInfo[i];
                column.rect.x = x;
                column.rect.y = y;
                column.rect.w = w;
                column.rect.h = h;
                column.maxChars = maxChars;

                auto align = 0;
                column.rect.horzAlign = ParseOptionalIntOnLine(align) ? align : 0;
                column.rect.vertAlign = ParseOptionalIntOnLine(align) ? align : 4;
            }

            return true;
        }

        bool ItemMenuArea(itemDef_s& item)
        {
            ValidateTypeData(item);
            if (!item.typeData.data)
                return false;

            auto* listBox = GetListBoxDef(item);
            if (!listBox)
                return false;

            auto maxRows = 0;
            auto numColumns = 0;
            if (!ParseInt(maxRows) || !ParseInt(numColumns))
                return false;

            if (numColumns < 0 || numColumns > MAX_LISTBOX_COLUMNS || maxRows < 0)
            {
                Error("menuarea has an invalid number of rows or columns");
                return false;
            }

            struct MenuAreaColumn
            {
                rectDef_s m_rect;
                int m_max_chars;
                int m_cell_type;
            };

            std::vector<MenuAreaColumn> columns(static_cast<size_t>(numColumns));
            std::vector<int> cellMaxChars;
            for (auto& column : columns)
            {
                column = {};
                if (!ParseFloat(column.m_rect.x) || !ParseFloat(column.m_rect.y) || !ParseFloat(column.m_rect.w) || !ParseFloat(column.m_rect.h)
                    || !ParseInt(column.m_max_chars) || !ParseIntOnLine(column.m_rect.horzAlign) || !ParseIntOnLine(column.m_rect.vertAlign)
                    || !ParseIntOnLine(column.m_cell_type))
                {
                    return false;
                }

                cellMaxChars.emplace_back(column.m_max_chars);
            }

            if (!CheckRowMemory(maxRows, cellMaxChars, 0))
                return false;

            listBox->maxRows = maxRows;
            listBox->numColumns = numColumns;
            listBox->rowCount = 0;
            AllocMenuRows(*listBox, numColumns);

            for (auto k = 0; k < numColumns; k++)
            {
                const auto& column = columns[k];
                listBox->columnInfo[k].rect = column.m_rect;
                listBox->columnInfo[k].maxChars = column.m_max_chars;

                for (auto j = 0; j < maxRows; j++)
                {
                    auto& cell = listBox->rows[j].cells[k];
                    cell.maxChars = column.m_max_chars;
                    cell.stringValue = AllocCellString(column.m_max_chars);
                    cell.type = column.m_cell_type;
                }
            }

            return true;
        }

        bool ParseMenuColDef(listBoxDef_s& listBox, std::vector<MenuCell>& cells)
        {
            auto columnType = 0;
            auto maxChars = 50;
            rectDef_s rect{};
            rect.vertAlign = 4;

            MenuToken token;
            if (!ReadToken(token) || !token.IsCaseInsensitive("{"))
            {
                Error("menuColDef Error: Expected '{'");
                return false;
            }

            // The engine accepts any key here but only reads a type after "type"
            if (ReadToken(token) && token.IsCaseInsensitive("type") && !ParseInt(columnType))
            {
                Error("menuColDef Error: Expected 'type'.");
                return false;
            }

            if (columnType >= 0 && columnType <= 5 && ReadToken(token) && token.IsCaseInsensitive("rect") && !ParseRect(rect))
            {
                Error("menuColDef Error: Expected 'rect'");
                return false;
            }

            if (ReadToken(token) && token.IsCaseInsensitive("maxChars") && !ParseInt(maxChars))
            {
                Error("menuColDef Error: Expected 'maxChars'");
                return false;
            }

            if (!ReadToken(token) || !token.IsCaseInsensitive("}"))
            {
                Error("menuColDef Error: Expected '}'");
                return false;
            }

            MenuCell cell{};
            cell.maxChars = maxChars;
            cell.type = columnType;
            cells.emplace_back(cell);

            if (listBox.maxRows > 0 && listBox.numColumns < MAX_LISTBOX_COLUMNS)
            {
                auto& column = listBox.columnInfo[listBox.numColumns];
                column.maxChars = maxChars;
                column.rect = rect;
            }

            listBox.numColumns++;
            return true;
        }

        bool ItemMenuItemsDef(itemDef_s& item)
        {
            ValidateTypeData(item);
            if (!item.typeData.data)
            {
                Error("menuItemDef Error: Validate Type Data Failed.");
                return false;
            }

            auto* listBox = GetListBoxDef(item);
            if (!listBox)
            {
                Error("menuItemDef Error: No listBoxDef found in itemDef.");
                return false;
            }

            MenuToken token;
            if (!ReadToken(token) || !token.IsCaseInsensitive("{") || !ReadToken(token) || !token.IsCaseInsensitive("maxRows") || !ParseInt(listBox->maxRows))
            {
                Error("menuItemDef Error: Expected 'maxRows' <maxRows>");
                return false;
            }

            if (listBox->maxRows < 0)
            {
                Error("menuItemsDef has a negative number of rows");
                return false;
            }

            listBox->rowCount = 0;
            listBox->numColumns = 0;

            std::vector<MenuCell> cells;
            if (!ReadToken(token))
            {
                Error("menuItemDef Error: end of file inside menuitemsdef");
                return false;
            }

            while (token.IsCaseInsensitive("menuColDef") && cells.size() < MAX_LISTBOX_COLUMNS)
            {
                if (!ParseMenuColDef(*listBox, cells))
                {
                    Error("menuItemDef Error: Failed parsing menuColDef");
                    return false;
                }

                if (!ReadToken(token))
                {
                    Error("menuItemDef Error: Could not parse key.");
                    return false;
                }
            }

            if (!token.IsCaseInsensitive("}"))
            {
                Error("menuItemDef Error: Expected '}'");
                return false;
            }

            std::vector<int> cellMaxChars;
            for (const auto& cell : cells)
                cellMaxChars.emplace_back(cell.maxChars);
            if (!CheckRowMemory(listBox->maxRows, cellMaxChars, 64))
                return false;

            const auto cellCount = static_cast<int>(cells.size());
            AllocMenuRows(*listBox, cellCount);
            for (auto i = 0; i < listBox->maxRows; i++)
            {
                auto& row = listBox->rows[i];
                row.eventName = static_cast<char*>(m_memory.AllocRaw(32));
                row.onFocusEventName = static_cast<char*>(m_memory.AllocRaw(32));
                for (auto j = 0; j < cellCount; j++)
                {
                    row.cells[j].maxChars = cells[j].maxChars;
                    row.cells[j].type = cells[j].type;
                    row.cells[j].stringValue = AllocCellString(cells[j].maxChars);
                }
            }

            return true;
        }

        bool ItemBorder(itemDef_s& item)
        {
            return ParseByte(item.window.border);
        }

        bool ItemBorderSize(itemDef_s& item)
        {
            return ParseFloat(item.window.borderSize);
        }

        bool ItemVisible(itemDef_s& item)
        {
            return ParseVisible(item.window, item.visibleExp);
        }

        bool ItemVisibilityBits(itemDef_s& item)
        {
            return ParseVisibilityBits(item.window, item.showBits, item.hideBits);
        }

        bool ItemOwnerDraw(itemDef_s& item)
        {
            if (!IsOwnerDrawType(item.dataType))
                Warn("ownerdraw does not have a type set");

            return ParseInt(item.window.ownerDraw);
        }

        bool ItemAlign(itemDef_s& item)
        {
            auto* textDef = GetTextDef(item);
            return textDef && ParseInt(textDef->alignment);
        }

        bool ItemTextAlign(itemDef_s& item)
        {
            auto* textDef = GetTextDef(item);
            if (!textDef || !ParseInt(textDef->textAlignMode))
                return false;

            const auto mode = textDef->textAlignMode;
            if (mode >= 0 && mode <= 15 && (mode & 3) != 3)
                return true;

            Error("expected ITEM_ALIGN_* value");
            return false;
        }

        bool ItemTextAlignX(itemDef_s& item)
        {
            auto* textDef = GetTextDef(item);
            return textDef && ParseFloat(textDef->textalignx);
        }

        bool ItemTextAlignY(itemDef_s& item)
        {
            auto* textDef = GetTextDef(item);
            return textDef && ParseFloat(textDef->textaligny);
        }

        bool ItemTextScale(itemDef_s& item)
        {
            auto* textDef = GetTextDef(item);
            return textDef && ParseFloat(textDef->textscale);
        }

        bool ItemTextStyle(itemDef_s& item)
        {
            auto* textDef = GetTextDef(item);
            return textDef && ParseInt(textDef->textStyle);
        }

        bool ItemTextFont(itemDef_s& item)
        {
            auto* textDef = GetTextDef(item);
            return textDef && ParseInt(textDef->fontEnum);
        }

        bool ItemBackColor(itemDef_s& item)
        {
            return ParseColor(item.window.backColor);
        }

        bool ItemForeColor(itemDef_s& item)
        {
            if (!ParseColor(item.window.foreColor))
                return false;

            item.window.dynamicFlags[0] |= WINDOW_FLAG_FORECOLOR_SET;
            return true;
        }

        bool ItemBorderColor(itemDef_s& item)
        {
            return ParseColor(item.window.borderColor);
        }

        bool ItemOutlineColor(itemDef_s& item)
        {
            return ParseColor(item.window.outlineColor);
        }

        bool ItemRotation(itemDef_s& item)
        {
            return ParseFloat(item.window.rotation);
        }

        bool ItemBackground(itemDef_s& item)
        {
            return ParseMaterial(item.window.background);
        }

        bool ItemOnFocus(itemDef_s& item)
        {
            return ParseEventHandler(item.onEvent, "onFocus");
        }

        bool ItemLeaveFocus(itemDef_s& item)
        {
            return ParseEventHandler(item.onEvent, "leaveFocus");
        }

        bool ItemFocusScript(itemDef_s& item, const char* focusItemDef_s::* member)
        {
            auto* focusItemDef = GetFocusItemDef(item);
            return focusItemDef && ParseScript(focusItemDef->*member);
        }

        bool ItemMouseEnter(itemDef_s& item)
        {
            return ItemFocusScript(item, &focusItemDef_s::mouseEnter);
        }

        bool ItemMouseExit(itemDef_s& item)
        {
            return ItemFocusScript(item, &focusItemDef_s::mouseExit);
        }

        bool ItemMouseEnterText(itemDef_s& item)
        {
            return ItemFocusScript(item, &focusItemDef_s::mouseEnterText);
        }

        bool ItemMouseExitText(itemDef_s& item)
        {
            return ItemFocusScript(item, &focusItemDef_s::mouseExitText);
        }

        bool ItemAction(itemDef_s& item)
        {
            return ParseEventHandler(item.onEvent, "action");
        }

        bool ItemAccept(itemDef_s& item)
        {
            return ParseEventHandler(item.onEvent, "onAccept");
        }

        bool ItemDvar(itemDef_s& item)
        {
            ValidateTypeData(item);
            if (!ParseString(item.dvar))
                return false;

            if (item.typeData.data && IsEditFieldType(item.dataType))
            {
                auto* editField = GetEditFieldDef(item);
                if (editField)
                {
                    editField->minVal = -1.0f;
                    editField->maxVal = -1.0f;
                    editField->defVal = -1.0f;
                }
            }

            return true;
        }

        bool ItemMaxChars(itemDef_s& item)
        {
            ValidateTypeData(item);
            if (!item.typeData.data)
                return false;

            auto maxChars = 0;
            if (!ParseInt(maxChars))
                return false;

            auto* editField = GetEditFieldDef(item);
            if (!editField)
                return false;

            editField->maxChars = maxChars;
            return true;
        }

        bool ItemMaxCharsGotoNext(itemDef_s& item)
        {
            ValidateTypeData(item);
            if (!item.typeData.data)
                return false;

            auto* editField = GetEditFieldDef(item);
            if (!editField)
                return false;

            editField->maxCharsGotoNext = 1;
            return true;
        }

        bool ItemMaxPaintChars(itemDef_s& item)
        {
            ValidateTypeData(item);
            if (!item.typeData.data)
                return false;

            auto maxPaintChars = 0;
            if (!ParseInt(maxPaintChars))
                return false;

            auto* editField = GetEditFieldDef(item);
            if (!editField)
                return false;

            editField->maxPaintChars = maxPaintChars;
            return true;
        }

        bool ItemFocusSound(itemDef_s& item)
        {
            return ParseEventHandler(item.onEvent, "focusSound");
        }

        bool ItemDvarFloat(itemDef_s& item)
        {
            ValidateTypeData(item);
            if (!item.typeData.data)
                return false;

            auto* editField = GetEditFieldDef(item);
            if (!editField)
                return false;

            return ParseString(item.dvar) && ParseFloat(editField->defVal) && ParseFloat(editField->minVal) && ParseFloat(editField->maxVal);
        }

        multiDef_s* PrepareMulti(itemDef_s& item)
        {
            ValidateTypeData(item);
            if (!item.typeData.data || item.type != ITEM_TYPE_MULTI)
                return nullptr;

            return GetMultiDef(item);
        }

        bool ItemDvarStrList(itemDef_s& item)
        {
            auto* multi = PrepareMulti(item);
            if (!multi)
                return false;

            multi->count = 0;
            multi->strDef = 1;
            multi->actionOnEnterPressOnly = 0;

            MenuToken token;
            if (!ReadToken(token) || FirstChar(token) != '{')
                return false;

            auto pass = 0;
            while (multi->count < MAX_MULTI_VALUES)
            {
                if (!ReadToken(token))
                {
                    Error("end of file inside menu item");
                    return false;
                }

                if (FirstChar(token) == '}')
                    return true;

                if (FirstChar(token) == ',' || FirstChar(token) == ';')
                    continue;

                if (pass == 0)
                {
                    multi->dvarList[multi->count] = Dup(token.m_string);
                    pass = 1;
                }
                else
                {
                    multi->dvarStr[multi->count] = Dup(token.m_string);
                    pass = 0;
                    multi->count++;
                }
            }

            // Like ItemParse_dvarStrList, which fails when the list is full before it reads the closing "}"
            Error(std::format("dvarStrList can have at most {} pairs of text and value", MAX_MULTI_VALUES - 1));
            return false;
        }

        bool ItemDvarFloatList(itemDef_s& item)
        {
            auto* multi = PrepareMulti(item);
            if (!multi)
                return false;

            multi->count = 0;
            multi->strDef = 0;
            multi->actionOnEnterPressOnly = 0;

            MenuToken token;
            if (!ReadToken(token) || FirstChar(token) != '{')
                return false;

            while (multi->count < MAX_MULTI_VALUES)
            {
                if (!ReadToken(token))
                {
                    Error("end of file inside menu item");
                    return false;
                }

                if (FirstChar(token) == '}')
                    return true;

                if (FirstChar(token) == ',' || FirstChar(token) == ';')
                    continue;

                multi->dvarList[multi->count] = Dup(token.m_string);
                if (!ParseFloat(multi->dvarValue[multi->count]))
                    return false;

                multi->count++;
            }

            // Like ItemParse_dvarFloatList, which fails when the list is full before it reads the closing "}"
            Error(std::format("dvarFloatList can have at most {} entries", MAX_MULTI_VALUES - 1));
            return false;
        }

        bool ItemDvarEnumList(itemDef_s& item)
        {
            ValidateTypeData(item);
            if (item.type != ITEM_TYPE_DVARENUM)
                return false;

            auto* enumDvar = GetEnumDvarDef(item);
            if (!enumDvar)
                return false;

            if (!enumDvar->enumDvarName)
                return ParseString(enumDvar->enumDvarName);

            Error("enumDvarList already given");
            return false;
        }

        bool ItemActionOnEnterPressOnly(itemDef_s& item)
        {
            auto* multi = PrepareMulti(item);
            if (!multi)
                return false;

            multi->actionOnEnterPressOnly = 1;
            return true;
        }

        bool ItemOwnerDrawFlag(itemDef_s& item)
        {
            auto flag = 0;
            if (!ParseInt(flag))
                return false;

            item.window.ownerDrawFlags |= flag;
            return true;
        }

        bool ItemDvarScript(itemDef_s& item, const int flag)
        {
            if (!ParseScript(item.enableDvar))
                return false;

            item.dvarFlags |= flag;
            return true;
        }

        bool ItemEnableDvar(itemDef_s& item)
        {
            return ItemDvarScript(item, ITEM_DVAR_FLAG_ENABLE);
        }

        bool ItemDvarTest(itemDef_s& item)
        {
            return ParseString(item.dvarTest);
        }

        bool ItemDisableDvar(itemDef_s& item)
        {
            return ItemDvarScript(item, ITEM_DVAR_FLAG_DISABLE);
        }

        bool ItemShowDvar(itemDef_s& item)
        {
            return ItemDvarScript(item, ITEM_DVAR_FLAG_SHOW);
        }

        bool ItemHideDvar(itemDef_s& item)
        {
            return ItemDvarScript(item, ITEM_DVAR_FLAG_HIDE);
        }

        bool ItemFocusDvar(itemDef_s& item)
        {
            return ItemDvarScript(item, ITEM_DVAR_FLAG_FOCUS);
        }

        bool ItemListBoxEvent(itemDef_s& item, const char* name)
        {
            ValidateTypeData(item);
            if (!item.typeData.data || !GetListBoxDef(item))
                return false;

            return ParseEventHandler(item.onEvent, name);
        }

        bool ItemDoubleClick(itemDef_s& item)
        {
            return ItemListBoxEvent(item, "doubleClick");
        }

        bool ItemRightClick(itemDef_s& item)
        {
            return ItemListBoxEvent(item, "RightClick");
        }

        bool ItemExecKey(itemDef_s& item)
        {
            auto key = 0;
            if (!ParseKeyChar(key))
                return false;

            auto* focusItemDef = GetFocusItemDef(item);
            return focusItemDef && ParseKeyHandler(focusItemDef->onKey, key);
        }

        bool ItemExecKeyInt(itemDef_s& item)
        {
            auto key = 0;
            if (!ParseInt(key))
                return false;

            auto* focusItemDef = GetFocusItemDef(item);
            return focusItemDef && ParseKeyHandler(focusItemDef->onKey, key);
        }

        bool ItemOnEvent(itemDef_s& item)
        {
            return ParseEventHandler(item.onEvent, nullptr);
        }

        bool ItemExp(itemDef_s& item)
        {
            MenuToken token;
            if (!ReadToken(token))
                return false;

            if (token.IsCaseInsensitive("visible"))
            {
                item.window.dynamicFlags[0] |= WINDOW_FLAG_VISIBLE;
                return ReadExpression(item.visibleExp);
            }

            if (token.IsCaseInsensitive("text"))
            {
                auto* textDef = GetTextDef(item);
                if (!textDef)
                    return false;

                if (!textDef->textExpData)
                    textDef->textExpData = m_memory.Alloc<textExp_s>();

                return ReadExpression(textDef->textExpData->textExp);
            }

            if (token.IsCaseInsensitive("material"))
            {
                if (item.type != ITEM_TYPE_IMAGE || !item.typeData.imageDef)
                {
                    Error("set type to ITEM_TYPE_IMAGE if using keyword \"material\"");
                    return false;
                }

                return ReadExpression(item.typeData.imageDef->materialExp);
            }

            if (token.IsCaseInsensitive("rect"))
            {
                if (!ReadToken(token))
                {
                    Error("line ended early after \"exp rect\"");
                    return false;
                }

                if (!item.rectExpData)
                    item.rectExpData = m_memory.Alloc<rectData_s>();

                if (token.IsCaseInsensitive("X"))
                    return ReadExpression(item.rectExpData->rectXExp);
                if (token.IsCaseInsensitive("Y"))
                    return ReadExpression(item.rectExpData->rectYExp);
                if (token.IsCaseInsensitive("W"))
                    return ReadExpression(item.rectExpData->rectWExp);
                if (token.IsCaseInsensitive("H"))
                    return ReadExpression(item.rectExpData->rectHExp);

                Error(std::format("Expected 'X', 'Y', 'W', or 'H' after \"exp rect\" but found \"{}\"", token.m_string));
                return false;
            }

            if (token.IsCaseInsensitive("forecolor"))
            {
                if (!ReadToken(token))
                {
                    Error("line ended early after \"exp forecolor\"");
                    return false;
                }

                if (!token.IsCaseInsensitive("A"))
                {
                    Error(std::format("Expected 'A' after \"exp forecolor\" but found \"{}\"", token.m_string));
                    return false;
                }

                return ReadExpression(item.forecolorAExp);
            }

            if (token.IsCaseInsensitive("ownerdata"))
            {
                auto* ownerDrawDef = GetOwnerDrawDef(item);
                return ownerDrawDef && ReadExpression(ownerDrawDef->dataExp);
            }

            return false;
        }

        bool ItemGameMsgWindowIndex(itemDef_s& item)
        {
            auto* gameMsgDef = GetGameMsgDef(item);
            return gameMsgDef && ParseInt(gameMsgDef->gameMsgWindowIndex);
        }

        bool ItemGameMsgWindowMode(itemDef_s& item)
        {
            auto* gameMsgDef = GetGameMsgDef(item);
            return gameMsgDef && ParseInt(gameMsgDef->gameMsgWindowMode);
        }

        bool ItemListBoxColor(itemDef_s& item, float (listBoxDef_s::*member)[4])
        {
            ValidateTypeData(item);
            auto* listBox = GetListBoxDef(item);
            return listBox && ParseColor(listBox->*member);
        }

        bool ItemSelectBorder(itemDef_s& item)
        {
            return ItemListBoxColor(item, &listBoxDef_s::selectBorder);
        }

        bool ItemElementHighlightColor(itemDef_s& item)
        {
            return ItemListBoxColor(item, &listBoxDef_s::elementHighlightColor);
        }

        bool ItemElementBackgroundColor(itemDef_s& item)
        {
            return ItemListBoxColor(item, &listBoxDef_s::elementBackgroundColor);
        }

        bool ItemDisableColor(itemDef_s& item)
        {
            return ItemListBoxColor(item, &listBoxDef_s::disableColor);
        }

        bool ItemFocusColor(itemDef_s& item)
        {
            return ItemListBoxColor(item, &listBoxDef_s::focusColor);
        }

        // The engine reads the material name but never assigns it
        bool ItemSelectIcon(itemDef_s& item)
        {
            ValidateTypeData(item);
            if (!GetListBoxDef(item))
                return false;

            MenuToken token;
            return ReadToken(token);
        }

        bool ItemBackgroundItemListbox(itemDef_s& item)
        {
            ValidateTypeData(item);
            auto* listBox = GetListBoxDef(item);
            return listBox && ParseMaterial(listBox->backgroundItemListbox);
        }

        bool ItemHighlightTexture(itemDef_s& item)
        {
            ValidateTypeData(item);
            auto* listBox = GetListBoxDef(item);
            return listBox && ParseMaterial(listBox->highlightTexture);
        }

        bool ItemOnListboxSelectionChange(itemDef_s& item)
        {
            return ItemListBoxEvent(item, "onListboxSelectionChange");
        }

        bool ItemUi3dWindowId(itemDef_s& item)
        {
            return ParseInt(item.ui3dWindowId);
        }

        bool ItemState(itemDef_s& item)
        {
            if (m_in_state)
            {
                Error("state blocks cannot be nested");
                return false;
            }

            auto& animStates = *m_current_anim_states;
            const auto setState = [&animStates](const size_t index, animParamsDef_t* state)
            {
                if (animStates.size() <= index)
                    animStates.resize(index + 1, nullptr);
                animStates[index] = state;
            };

            if (!item.animInfo)
            {
                item.animInfo = m_memory.Alloc<UIAnimInfo>();
                auto* defaultState = m_memory.Alloc<animParamsDef_t>();
                PropertiesToAnimState(item, *defaultState);
                defaultState->name = m_memory.Dup("Default");
                setState(0, defaultState);
                item.animInfo->animStateCount++;
            }

            const auto stateIndex = static_cast<size_t>(item.animInfo->animStateCount);
            auto* state = m_memory.Alloc<animParamsDef_t>();
            PropertiesToAnimState(item, *state);
            setState(stateIndex, state);

            m_in_state = true;
            const auto success = ParseItemBody(item);
            m_in_state = false;
            if (!success)
                Error("Error parsing state!");

            const auto originalProperties = *state;
            PropertiesToAnimState(item, *state);
            AnimStateToProperties(originalProperties, item);
            item.animInfo->animStateCount++;

            return success;
        }

        bool ItemOnEnter(itemDef_s& item)
        {
            if (!item.animInfo || !m_current_anim_states || m_current_anim_states->size() <= static_cast<size_t>(item.animInfo->animStateCount)
                || !(*m_current_anim_states)[item.animInfo->animStateCount])
            {
                Error("onEnter can only be used inside of a state");
                return false;
            }

            auto* state = (*m_current_anim_states)[item.animInfo->animStateCount];
            return ParseEventHandler(state->onEvent, "onEnter");
        }

        MemoryManager& m_memory;
        AssetCreationContext& m_context;
        MenuLoadState& m_load_state;
        std::string m_root_file_name;
        std::unordered_map<std::string, char*> m_debug_file_names;
        MenuTokenizer m_tokenizer;
        MenuExpressionCompiler m_expression_compiler;

        size_t m_condition_stack_size;

        std::vector<itemDef_s*> m_current_items;
        std::vector<animParamsDef_t*>* m_current_anim_states = nullptr;
        bool m_in_state = false;
        int m_tolerated_failure_depth = 0;
        std::vector<XAssetInfoGeneric*> m_current_dependencies;
        std::unordered_set<XAssetInfoGeneric*> m_current_dependency_set;
    };

    const std::unordered_map<std::string, MenuFileParser::MenuKeywordFunc>& MenuFileParser::MenuKeywords()
    {
        static const std::unordered_map<std::string, MenuKeywordFunc> KEYWORDS{
            {"name",                   &MenuFileParser::MenuName                  },
            {"fullscreen",             &MenuFileParser::MenuFullscreen            },
            {"rect",                   &MenuFileParser::MenuRect                  },
            {"style",                  &MenuFileParser::MenuStyle                 },
            {"visible",                &MenuFileParser::MenuVisible               },
            {"visibilitybits",         &MenuFileParser::MenuVisibilityBits        },
            {"onopen",                 &MenuFileParser::MenuOnOpen                },
            {"onfocus",                &MenuFileParser::MenuOnFocus               },
            {"leavefocus",             &MenuFileParser::MenuLeaveFocus            },
            {"onclose",                &MenuFileParser::MenuOnClose               },
            {"onesc",                  &MenuFileParser::MenuOnEsc                 },
            {"border",                 &MenuFileParser::MenuBorder                },
            {"bordersize",             &MenuFileParser::MenuBorderSize            },
            {"backcolor",              &MenuFileParser::MenuBackColor             },
            {"forecolor",              &MenuFileParser::MenuForeColor             },
            {"bordercolor",            &MenuFileParser::MenuBorderColor           },
            {"focuscolor",             &MenuFileParser::MenuFocusColor            },
            {"disablecolor",           &MenuFileParser::MenuDisableColor          },
            {"outlinecolor",           &MenuFileParser::MenuOutlineColor          },
            {"background",             &MenuFileParser::MenuBackground            },
            {"ownerdraw",              &MenuFileParser::MenuOwnerDraw             },
            {"ownerdrawflag",          &MenuFileParser::MenuOwnerDrawFlag         },
            {"outofboundsclick",       &MenuFileParser::MenuOutOfBoundsClick      },
            {"soundloop",              &MenuFileParser::MenuSoundLoop             },
            {"itemdef",                &MenuFileParser::MenuItemDef               },
            {"exp",                    &MenuFileParser::MenuExp                   },
            {"popup",                  &MenuFileParser::MenuPopup                 },
            {"fadeclamp",              &MenuFileParser::MenuFadeClamp             },
            {"fadecycle",              &MenuFileParser::MenuFadeCycle             },
            {"fadeamount",             &MenuFileParser::MenuFadeAmount            },
            {"fadeinamount",           &MenuFileParser::MenuFadeInAmount          },
            {"execkey",                &MenuFileParser::MenuExecKey               },
            {"execkeyint",             &MenuFileParser::MenuExecKeyInt            },
            {"blurworld",              &MenuFileParser::MenuBlurWorld             },
            {"legacysplitscreenscale", &MenuFileParser::MenuLegacySplitScreenScale},
            {"hiddenduringscope",      &MenuFileParser::MenuHiddenDuringScope     },
            {"hiddenduringflashbang",  &MenuFileParser::MenuHiddenDuringFlashbang },
            {"hiddenduringui",         &MenuFileParser::MenuHiddenDuringUi        },
            {"allowedbinding",         &MenuFileParser::MenuAllowedBinding        },
            {"allowsignin",            &MenuFileParser::MenuAllowSignIn           },
            {"ui3dwindowid",           &MenuFileParser::MenuUi3dWindowId          },
            {"priority",               &MenuFileParser::MenuPriority              },
            {"openslidespeed",         &MenuFileParser::MenuOpenSlideSpeed        },
            {"closeslidespeed",        &MenuFileParser::MenuCloseSlideSpeed       },
            {"openslidedirection",     &MenuFileParser::MenuOpenSlideDirection    },
            {"closeslidedirection",    &MenuFileParser::MenuCloseSlideDirection   },
            {"openfadingtime",         &MenuFileParser::MenuOpenFadingTime        },
            {"closefadingtime",        &MenuFileParser::MenuCloseFadingTime       },
            {"control",                &MenuFileParser::MenuControl               },
            {"frame",                  &MenuFileParser::MenuFrame                 },
        };

        return KEYWORDS;
    }

    const std::unordered_map<std::string, MenuFileParser::ItemKeywordFunc>& MenuFileParser::ItemKeywords()
    {
        static const std::unordered_map<std::string, ItemKeywordFunc> KEYWORDS{
            {"name",                     &MenuFileParser::ItemName                    },
            {"text",                     &MenuFileParser::ItemText                    },
            {"textfile",                 &MenuFileParser::ItemTextFile                },
            {"textsavegame",             &MenuFileParser::ItemTextSaveGame            },
            {"textcinematicsubtitle",    &MenuFileParser::ItemTextCinematicSubtitle   },
            {"group",                    &MenuFileParser::ItemGroup                   },
            {"rect",                     &MenuFileParser::ItemRect                    },
            {"origin",                   &MenuFileParser::ItemOrigin                  },
            {"style",                    &MenuFileParser::ItemStyle                   },
            {"decoration",               &MenuFileParser::ItemDecoration              },
            {"notselectable",            &MenuFileParser::ItemNotSelectable           },
            {"noscrollbars",             &MenuFileParser::ItemNoScrollBars            },
            {"modal",                    &MenuFileParser::ItemModal                   },
            {"frame",                    &MenuFileParser::ItemFrame                   },
            {"noblinkinghighlight",      &MenuFileParser::ItemNoBlinkingHighlight     },
            {"usepaging",                &MenuFileParser::ItemUsePaging               },
            {"autowrapped",              &MenuFileParser::ItemAutoWrapped             },
            {"horizontalscroll",         &MenuFileParser::ItemHorizontalScroll        },
            {"type",                     &MenuFileParser::ItemType                    },
            {"elementwidth",             &MenuFileParser::ItemElementWidth            },
            {"elementheight",            &MenuFileParser::ItemElementHeight           },
            {"feeder",                   &MenuFileParser::ItemSpecial                 },
            {"elementtype",              &MenuFileParser::ItemElementType             },
            {"columns",                  &MenuFileParser::ItemColumns                 },
            {"userarea",                 &MenuFileParser::ItemUserArea                },
            {"menuarea",                 &MenuFileParser::ItemMenuArea                },
            {"menuitemsdef",             &MenuFileParser::ItemMenuItemsDef            },
            {"border",                   &MenuFileParser::ItemBorder                  },
            {"bordersize",               &MenuFileParser::ItemBorderSize              },
            {"visible",                  &MenuFileParser::ItemVisible                 },
            {"visibilitybits",           &MenuFileParser::ItemVisibilityBits          },
            {"ownerdraw",                &MenuFileParser::ItemOwnerDraw               },
            {"align",                    &MenuFileParser::ItemAlign                   },
            {"textalign",                &MenuFileParser::ItemTextAlign               },
            {"textalignx",               &MenuFileParser::ItemTextAlignX              },
            {"textaligny",               &MenuFileParser::ItemTextAlignY              },
            {"textscale",                &MenuFileParser::ItemTextScale               },
            {"textstyle",                &MenuFileParser::ItemTextStyle               },
            {"textfont",                 &MenuFileParser::ItemTextFont                },
            {"backcolor",                &MenuFileParser::ItemBackColor               },
            {"forecolor",                &MenuFileParser::ItemForeColor               },
            {"bordercolor",              &MenuFileParser::ItemBorderColor             },
            {"outlinecolor",             &MenuFileParser::ItemOutlineColor            },
            {"rotation",                 &MenuFileParser::ItemRotation                },
            {"background",               &MenuFileParser::ItemBackground              },
            {"onfocus",                  &MenuFileParser::ItemOnFocus                 },
            {"leavefocus",               &MenuFileParser::ItemLeaveFocus              },
            {"mouseenter",               &MenuFileParser::ItemMouseEnter              },
            {"mouseexit",                &MenuFileParser::ItemMouseExit               },
            {"mouseentertext",           &MenuFileParser::ItemMouseEnterText          },
            {"mouseexittext",            &MenuFileParser::ItemMouseExitText           },
            {"action",                   &MenuFileParser::ItemAction                  },
            {"accept",                   &MenuFileParser::ItemAccept                  },
            {"special",                  &MenuFileParser::ItemSpecial                 },
            {"dvar",                     &MenuFileParser::ItemDvar                    },
            {"maxchars",                 &MenuFileParser::ItemMaxChars                },
            {"maxcharsgotonext",         &MenuFileParser::ItemMaxCharsGotoNext        },
            {"maxpaintchars",            &MenuFileParser::ItemMaxPaintChars           },
            {"focussound",               &MenuFileParser::ItemFocusSound              },
            {"dvarfloat",                &MenuFileParser::ItemDvarFloat               },
            {"dvarstrlist",              &MenuFileParser::ItemDvarStrList             },
            {"dvarfloatlist",            &MenuFileParser::ItemDvarFloatList           },
            {"dvarenumlist",             &MenuFileParser::ItemDvarEnumList            },
            {"actiononenterpressonly",   &MenuFileParser::ItemActionOnEnterPressOnly  },
            {"ownerdrawflag",            &MenuFileParser::ItemOwnerDrawFlag           },
            {"enabledvar",               &MenuFileParser::ItemEnableDvar              },
            {"dvartest",                 &MenuFileParser::ItemDvarTest                },
            {"disabledvar",              &MenuFileParser::ItemDisableDvar             },
            {"showdvar",                 &MenuFileParser::ItemShowDvar                },
            {"hidedvar",                 &MenuFileParser::ItemHideDvar                },
            {"focusdvar",                &MenuFileParser::ItemFocusDvar               },
            {"doubleclick",              &MenuFileParser::ItemDoubleClick             },
            {"rightclick",               &MenuFileParser::ItemRightClick              },
            {"execkey",                  &MenuFileParser::ItemExecKey                 },
            {"execkeyint",               &MenuFileParser::ItemExecKeyInt              },
            {"onevent",                  &MenuFileParser::ItemOnEvent                 },
            {"exp",                      &MenuFileParser::ItemExp                     },
            {"gamemsgwindowindex",       &MenuFileParser::ItemGameMsgWindowIndex      },
            {"gamemsgwindowmode",        &MenuFileParser::ItemGameMsgWindowMode       },
            {"selectborder",             &MenuFileParser::ItemSelectBorder            },
            {"elementhighlightcolor",    &MenuFileParser::ItemElementHighlightColor   },
            {"elementbackgroundcolor",   &MenuFileParser::ItemElementBackgroundColor  },
            {"disablecolor",             &MenuFileParser::ItemDisableColor            },
            {"focuscolor",               &MenuFileParser::ItemFocusColor              },
            {"selecticon",               &MenuFileParser::ItemSelectIcon              },
            {"backgrounditemlistbox",    &MenuFileParser::ItemBackgroundItemListbox   },
            {"highlighttexture",         &MenuFileParser::ItemHighlightTexture        },
            {"onlistboxselectionchange", &MenuFileParser::ItemOnListboxSelectionChange},
            {"ui3dwindowid",             &MenuFileParser::ItemUi3dWindowId            },
            {"state",                    &MenuFileParser::ItemState                   },
            {"onenter",                  &MenuFileParser::ItemOnEnter                 },
        };

        return KEYWORDS;
    }
} // namespace

MenuParser::MenuParser(MemoryManager& memory, AssetCreationContext& context, MenuLoadState& loadState)
    : m_memory(memory),
      m_context(context),
      m_load_state(loadState)
{
}

bool MenuParser::ParseMenuFile(IParserLineStream& stream, const std::string& fileName, std::vector<ParsedMenu>& menus)
{
    try
    {
        MenuFileParser parser(m_memory, m_context, m_load_state, stream, fileName);
        return parser.Parse(menus);
    }
    catch (const ParsingException& e)
    {
        // The preprocessor reports errors like unbalanced macro parameters with exceptions
        con::error("{}", e.FullMessage());
        return false;
    }
}
