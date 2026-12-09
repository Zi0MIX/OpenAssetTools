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
    MenuFileParser::MenuFileParser(MemoryManager& memory, AssetCreationContext& context, MenuLoadState& loadState, MenuPrecompiler& precompiler)
        : m_memory(memory),
          m_context(context),
          m_load_state(loadState),
          m_precompiler(precompiler),
          m_localize_references(context.GetZoneAssetCreationState<LocalizeReferenceZoneState>()),
          m_expression_compiler(memory),
          m_condition_stack_size(0)
    {
    }

    bool MenuFileParser::Parse(std::vector<ParsedMenu>& menus)
    {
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
            else
                ErrorAndContinue(std::format("Unknown token {} in menu file. Expected \"menudef\" or \"assetglobaldef\"", token.m_string));
        }

        return !m_precompiler.HasError() && !m_continued_after_error;
    }

    void MenuFileParser::Error(const std::string& message) const
    {
        ReportError(m_precompiler.GetFileName(), m_precompiler.GetLine(), message);
    }

    void MenuFileParser::ReportError(const std::string& fileName, const int line, const std::string& message) const
    {
        // The game ignores some failures and continues with default values, those are only warnings
        if (m_tolerated_failure_depth > 0)
            con::warn("{}:{}: {} (ignored like the game does)", fileName, line, message);
        else
            con::error("{}:{}: {}", fileName, line, message);
    }

    void MenuFileParser::ErrorAndContinue(const std::string& message)
    {
        if (m_tolerated_failure_depth > 0)
        {
            ReportError(m_precompiler.GetFileName(), m_precompiler.GetLine(), message);
            return;
        }

        m_continued_after_error = true;

        // A file with an error in a macro that is used everywhere would otherwise print it for every use
        constexpr auto MAX_REPORTED_ERRORS = 100u;
        if (m_continued_error_count < MAX_REPORTED_ERRORS)
            ReportError(m_precompiler.GetFileName(), m_precompiler.GetLine(), message);
        else if (m_continued_error_count == MAX_REPORTED_ERRORS)
            con::error("{}: more than {} errors, not reporting the rest of this file", m_precompiler.GetFileName(), MAX_REPORTED_ERRORS);

        m_continued_error_count++;
    }

    void MenuFileParser::Warn(const std::string& message) const
    {
        con::warn("{}:{}: {}", m_precompiler.GetFileName(), m_precompiler.GetLine(), message);
    }

    bool MenuFileParser::ReadToken(MenuToken& token)
    {
        if (!m_precompiler.ReadToken(token))
            return false;

        RememberLocalizeReference(token);
        return true;
    }

    bool MenuFileParser::ReadTokenOnLine(MenuToken& token)
    {
        if (!m_precompiler.ReadLine(token))
            return false;

        RememberLocalizeReference(token);
        return true;
    }

    void MenuFileParser::RememberLocalizeReference(const MenuToken& token)
    {
        // Strings starting with '@' are the keys of localized strings, like "@MENU_YES"
        if (token.m_type != MenuTokenType::STRING || token.m_string.size() < 2 || token.m_string[0] != '@')
            return;

        m_localize_references.AddReference(token.m_string.substr(1), std::format("{}:{}", m_precompiler.GetFileName(), m_precompiler.GetLine()));
    }

    const char* MenuFileParser::Dup(const std::string& str) const
    {
        return m_memory.Dup(str.c_str());
    }

    bool MenuFileParser::ParseString(const char*& out)
    {
        MenuToken token;
        if (!ReadToken(token))
            return false;

        out = Dup(token.m_string);
        return true;
    }

    bool MenuFileParser::ParseConstantExpression(const bool isFloat, ConstantExpressionEvaluator::Value& value)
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

    bool MenuFileParser::ParseInt(int& out)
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

    bool MenuFileParser::ParseIntOnLine(int& out)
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

    bool MenuFileParser::ParseOptionalIntOnLine(int& out)
    {
        return WithFailuresTolerated(
            [&]
            {
                return ParseIntOnLine(out);
            });
    }

    bool MenuFileParser::ParseFloat(float& out)
    {
        MenuToken token;
        if (!ReadToken(token))
            return false;

        if (FirstChar(token) == '(')
        {
            ConstantExpressionEvaluator::Value value{};
            if (!ParseConstantExpression(true, value))
                return false;

            // Numbers are floats here, only comparisons, logical and bitwise operators give integers. The game asserts that the
            // result is a float and reads the integer's memory as one.
            if (value.m_is_int)
            {
                Error("expected a float expression but the expression gives an integer, the game reads it as a broken float. Add 0.0 to "
                      "the result of comparisons");
                return false;
            }

            out = NarrowToFloat(value.m_double);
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

    bool MenuFileParser::ParseFlagOptional(int& out)
    {
        MenuToken token;
        if (!ReadToken(token))
            return false;

        if (token.m_type != MenuTokenType::NUMBER)
        {
            m_precompiler.UnreadLastToken();
            return false;
        }

        out = token.m_int_value;
        return true;
    }

    bool MenuFileParser::ParseByte(char& out)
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

    bool MenuFileParser::ParseColor(float (&color)[4])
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

    bool MenuFileParser::ParseRect(rectDef_s& rect)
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
                ErrorAndContinue("invalid horizontal reference point");
        }

        if (ParseFlagOptional(referencePoint) && referencePoint)
        {
            if (referencePoint == 1)
                rect.y = rect.y - rect.h * 0.5f;
            else if (referencePoint == 2)
                rect.y = rect.y - rect.h;
            else
                ErrorAndContinue("invalid vertical reference point");
        }

        return true;
    }

    bool MenuFileParser::ParseMaterial(Material*& out)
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
            auto message = std::format("Failed to load material \"{}\"", name);
            if (!m_load_state.m_reported_missing_material)
            {
                // Explained once, the menus of a mod usually use many materials of the game
                m_load_state.m_reported_missing_material = true;
                message += ". Materials of the game are only found in zones loaded with --load, such as code_post_gfx.ff, common.ff and "
                           "frontend.ff of the game's zone/Common folder, and plutonium_ui.ff of Plutonium for the menus of Plutonium";
            }

            Error(message);
            return false;
        }

        AddDependency(materialInfo);
        out = materialInfo->Asset();
        return true;
    }

    void MenuFileParser::AddDependency(XAssetInfoGeneric* dependency)
    {
        if (m_current_dependency_set.emplace(dependency).second)
            m_current_dependencies.emplace_back(dependency);
    }

    void MenuFileParser::AppendScriptToken(std::string& script, const MenuToken& token)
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

    bool MenuFileParser::ParseScript(const char*& out)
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

    bool MenuFileParser::ReadExpression(ExpressionStatement& statement)
    {
        const auto fileName = m_precompiler.GetFileName();
        const auto line = m_precompiler.GetLine();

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

        // The precompiler already reported why it stopped, the tokens read until then are no expression
        if (m_precompiler.HasError())
            return false;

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

    char* MenuFileParser::DebugFileName(const std::string& fileName)
    {
        // The precompiler names included files like the game's PC_ConvertPath does
        const auto [entry, inserted] = m_debug_file_names.try_emplace(fileName, nullptr);
        if (inserted)
            entry->second = m_memory.Dup(fileName.c_str());

        return entry->second;
    }

    bool MenuFileParser::ParseAssetGlobalDef()
    {
        // Asset_Parse: without the brace the game silently stops reading the file
        MenuToken token;
        if (!ReadToken(token) || !token.IsCaseInsensitive("{"))
        {
            if (!m_precompiler.HasError())
                Error("expected '{' after assetGlobalDef, the game stops reading the file here");
            return false;
        }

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
                ErrorAndContinue(std::format(
                    "Unknown token {} in assetGlobalDef. Valid commands are 'fadeClamp', 'fadeCycle', 'fadeAmount', and 'fadeInAmount'", token.m_string));
            }
        }
    }
} // namespace menu::t5::parser
