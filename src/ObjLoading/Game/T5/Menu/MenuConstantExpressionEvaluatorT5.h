#pragma once

#include "MenuPrecompilerT5.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace menu::t5::parser
{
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

        ConstantExpressionEvaluator(const std::vector<MenuToken>& tokens, const bool isFloat);
        std::optional<Value> Evaluate(std::string& errorMessage);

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
        bool Fail(std::string message);
        static Value MakeInt(const int value);
        static Value MakeDouble(const double value);
        static bool IsTrue(const Value& value);

        // Converts like the x86 instruction the engine uses: values out of range become INT_MIN
        static int TruncateToInt(const double value);

        static Value ToInteger(const Value& value);
        static std::optional<Operator> OperatorForToken(const std::string& text);
        bool EvaluateTokens();
        [[nodiscard]] bool CanPushValue() const;
        bool PushValue(const Value& value);
        bool PushOperator(Operator op);

        // Converts both operands to double unless both are integers
        static void MakeSameTypes(Value& lhs, Value& rhs);

        bool EvaluationStep();
        std::optional<Value> Binary(const Operator op, Value lhs, Value rhs);
        const std::vector<MenuToken>& m_tokens;
        bool m_is_float;
        std::vector<Operator> m_operators;
        std::vector<Value> m_values;
        int m_paren_count;
        bool m_pushed_operator;
        std::string m_error;
    };
} // namespace menu::t5::parser
