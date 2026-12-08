#include "MenuConstantExpressionEvaluatorT5.h"

#include "MenuScriptT5.h"

#include <cmath>
#include <cstdlib>
#include <format>
#include <limits>

namespace menu::t5::parser
{
    ConstantExpressionEvaluator::ConstantExpressionEvaluator(const std::vector<MenuToken>& tokens, const bool isFloat)
        : m_tokens(tokens),
          m_is_float(isFloat),
          m_paren_count(0),
          m_pushed_operator(false)
    {
    }

    std::optional<ConstantExpressionEvaluator::Value> ConstantExpressionEvaluator::Evaluate(std::string& errorMessage)
    {
        if (!EvaluateTokens())
        {
            errorMessage = m_error;
            return std::nullopt;
        }

        return m_values[0];
    }

    bool ConstantExpressionEvaluator::Fail(std::string message)
    {
        if (m_error.empty())
            m_error = std::move(message);
        return false;
    }

    ConstantExpressionEvaluator::Value ConstantExpressionEvaluator::MakeInt(const int value)
    {
        return Value{.m_is_int = true, .m_int = value, .m_double = 0.0};
    }

    ConstantExpressionEvaluator::Value ConstantExpressionEvaluator::MakeDouble(const double value)
    {
        return Value{.m_is_int = false, .m_int = 0, .m_double = value};
    }

    bool ConstantExpressionEvaluator::IsTrue(const Value& value)
    {
        return value.m_is_int ? value.m_int != 0 : value.m_double != 0.0;
    }

    int ConstantExpressionEvaluator::TruncateToInt(const double value)
    {
        if (!(value > static_cast<double>(std::numeric_limits<int>::min()) - 1.0 && value < static_cast<double>(std::numeric_limits<int>::max()) + 1.0))
            return std::numeric_limits<int>::min();
        return static_cast<int>(value);
    }

    ConstantExpressionEvaluator::Value ConstantExpressionEvaluator::ToInteger(const Value& value)
    {
        return value.m_is_int ? value : MakeInt(TruncateToInt(value.m_double));
    }

    std::optional<ConstantExpressionEvaluator::Operator> ConstantExpressionEvaluator::OperatorForToken(const std::string& text)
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

    bool ConstantExpressionEvaluator::EvaluateTokens()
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

    bool ConstantExpressionEvaluator::CanPushValue() const
    {
        return m_values.empty() || m_pushed_operator;
    }

    bool ConstantExpressionEvaluator::PushValue(const Value& value)
    {
        if (m_values.size() >= MAX_STACK_SIZE)
            return Fail("evaluation stack overflow - expression is too complex");
        if (!CanPushValue())
            return Fail("missing operator between two operands");

        m_values.emplace_back(value);
        m_pushed_operator = false;
        return true;
    }

    bool ConstantExpressionEvaluator::PushOperator(Operator op)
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

    void ConstantExpressionEvaluator::MakeSameTypes(Value& lhs, Value& rhs)
    {
        if (lhs.m_is_int == rhs.m_is_int)
            return;

        if (lhs.m_is_int)
            lhs = MakeDouble(static_cast<double>(lhs.m_int));
        else
            rhs = MakeDouble(static_cast<double>(rhs.m_int));
    }

    bool ConstantExpressionEvaluator::EvaluationStep()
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

    std::optional<ConstantExpressionEvaluator::Value> ConstantExpressionEvaluator::Binary(const Operator op, Value lhs, Value rhs)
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
} // namespace menu::t5::parser
