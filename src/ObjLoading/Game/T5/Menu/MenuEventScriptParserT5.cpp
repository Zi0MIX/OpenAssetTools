#include "MenuFileParserT5.h"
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

using namespace T5;

namespace menu::t5::parser
{
    const ConditionStackMember& MenuFileParser::ConditionStackTop() const
    {
        static const ConditionStackMember EMPTY_MEMBER{};
        if (m_condition_stack_size == 0)
        {
            // The engine reads in front of its stack here, which holds no meaningful values
            return EMPTY_MEMBER;
        }

        return m_load_state.m_condition_stack[m_condition_stack_size - 1];
    }

    bool MenuFileParser::ConditionStackPush(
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

    void MenuFileParser::ConditionStackModifyTop()
    {
        if (m_condition_stack_size > 0)
            m_load_state.m_condition_stack[m_condition_stack_size - 1].m_fire_on_true = false;
    }

    bool MenuFileParser::ConditionStackPopLevel()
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

    void MenuFileParser::AddConditionsToScript(GenericEventScript*& baseScript, std::string& accumulatedCommands)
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

    bool MenuFileParser::ExpectOpeningBrace(const char* keyword)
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

    bool MenuFileParser::ParseEventScript(GenericEventScript*& baseScript)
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

            m_precompiler.UnreadLastToken();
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

    bool MenuFileParser::ParseEventHandler(GenericEventHandler*& handlers, const char* name)
    {
        auto* handler = m_memory.Alloc<GenericEventHandler>();
        handler->name = name ? m_memory.Dup(name) : nullptr;
        handler->next = handlers;
        handlers = handler;

        if (!name && !ParseString(handler->name))
            return false;

        return ParseEventScript(handler->eventScript);
    }

    bool MenuFileParser::ParseKeyHandler(ItemKeyHandler*& handlers, const int key)
    {
        auto* handler = m_memory.Alloc<ItemKeyHandler>();
        handler->key = key;
        if (!ParseEventScript(handler->keyScript))
            return false;

        handler->next = handlers;
        handlers = handler;
        return true;
    }

    bool MenuFileParser::ParseKeyChar(int& key)
    {
        MenuToken token;
        if (!ReadToken(token))
            return false;

        key = static_cast<unsigned char>(FirstChar(token));
        return true;
    }

    bool MenuFileParser::ParseVisibilityBits(windowDef_t& window, uint64_t& showBits, uint64_t& hideBits)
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

    bool MenuFileParser::ParseVisible(windowDef_t& window, ExpressionStatement& visibleExp)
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

    bool MenuFileParser::ParseFrame(windowDef_t& window)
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
} // namespace menu::t5::parser
