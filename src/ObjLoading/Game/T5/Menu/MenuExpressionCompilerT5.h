#pragma once

#include "Game/T5/T5.h"
#include "Utils/MemoryManager.h"

#include <string>

namespace menu::t5
{
    /**
     * \brief Compiles menu expressions into the RPN programs T5 evaluates at runtime.
     *
     * Follows the engine's own expression compiler: the source is the expression text the
     * menu parser reassembles from its tokens, which is tokenized again, mapped to operators,
     * function calls and operands, and converted with the engine's operator precedence.
     */
    class MenuExpressionCompiler
    {
    public:
        explicit MenuExpressionCompiler(MemoryManager& memory);

        /**
         * \brief Compiles an expression.
         * \param text The expression text as reassembled from menu tokens, including a closing ")" or ";".
         * \param statement The statement to fill. Its filename and line are not touched.
         * \param errorMessage Receives a description of the problem when compilation fails.
         * \param warningMessage Receives a description of a malformed expression the game compiles anyway, for example a missing operand.
         * \return \c true on success.
         */
        bool Compile(const std::string& text, T5::ExpressionStatement& statement, std::string& errorMessage, std::string& warningMessage) const;

        // Returns the operator code for a function name or 0 if the name is no function the game knows.
        static int GetFunctionOperatorCode(const std::string& name);

    private:
        MemoryManager& m_memory;
    };
} // namespace menu::t5
