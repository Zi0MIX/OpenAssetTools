#pragma once

#include "AbstractDirectiveStreamProxy.h"
#include "Parsing/IParserLineStream.h"
#include "Parsing/Simple/Expression/ISimpleExpression.h"
#include "Parsing/TokenPos.h"

#include <cstddef>
#include <map>
#include <set>
#include <sstream>
#include <stack>
#include <vector>

class DefinesStreamProxy final : public AbstractDirectiveStreamProxy
{
public:
    class DefineParameterPosition
    {
    public:
        DefineParameterPosition();
        DefineParameterPosition(unsigned index, unsigned position, bool stringize);

        unsigned m_parameter_index;
        unsigned m_parameter_position;
        bool m_stringize;
        bool m_token_pasting;
    };

    class Define
    {
    public:
        Define();
        Define(std::string name, std::string value);
        Define(std::string name, std::string value, bool parameterized);
        /**
         * \param parameterNames The names of the parameters of the macro.
         * \param gamePrecompilerSemantics Whether to read tokens like the games' precompiler: quoted text is not searched for parameters
         * and numbers end like the games read them.
         */
        void IdentifyParameters(const std::vector<std::string>& parameterNames, bool gamePrecompilerSemantics = false);

        std::string m_name;
        std::string m_value;
        std::vector<DefineParameterPosition> m_parameter_positions;
        unsigned m_parameter_count;
        bool m_parameterized;
        bool m_contains_token_pasting_operators;

    private:
        void IdentifyTokenPasteOperatorOnly();
        void IdentifyTokenPastingParameters();
    };

    enum class ParameterState : uint8_t
    {
        NOT_IN_PARAMETERS,
        AFTER_OPEN,
        AFTER_PARAM,
        AFTER_COMMA
    };

    class MacroParameterState
    {
    public:
        MacroParameterState();

        ParameterState m_parameter_state;
        std::ostringstream m_current_parameter;
        std::vector<std::string> m_parameters;
        std::stack<char> m_bracket_depth;
        bool m_in_string;
        char m_string_quote;
        bool m_after_escape;
    };

    explicit DefinesStreamProxy(IParserLineStream* stream, bool skipDirectiveLines = false);

    /**
     * \brief Expands macros like the precompiler of the games (botlib's PC_ExpandDefine) instead of like a C preprocessor.
     * Arguments are substituted without being expanded first, stringizing joins the tokens of an argument without whitespace and the result of an
     * expansion is read again together with the text that follows it. Single quoted text is a literal like double quoted text.
     * A macro can be used again inside of its own expansion. Expansions that never end are an error (the games hang on them).
     */
    void SetGamePrecompilerSemantics(bool value);

    void AddDefine(Define define);
    void Undefine(const std::string& name);

    /**
     * \brief Whether lines are currently passed on, that is no conditional block (#if, #ifdef, ...) is inactive.
     */
    [[nodiscard]] bool IsInActiveBlock() const;

    /**
     * \brief Whether the next line continues a macro definition. Its directives are part of the macro value.
     */
    [[nodiscard]] bool IsInDefine() const;

    /**
     * \brief Whether the next line continues the usage of a function-like macro: its parameters or, with game precompiler semantics,
     * the opening parenthesis of its parameters. Its directives are part of the parameters.
     */
    [[nodiscard]] bool IsInMacroUsage() const;

    /**
     * \brief With game precompiler semantics, ends the conditional blocks of files that ended before the given line, which is read next.
     * An earlier proxy calls this before it decides whether the directives of the line apply.
     */
    void PrepareForLine(const ParserLine& line);

    [[nodiscard]] std::unique_ptr<ISimpleExpression> ParseExpression(std::shared_ptr<std::string> fileName, int lineNumber, std::string expressionString);

    ParserLine NextLine() override;
    bool IncludeFile(const std::string& filename) override;
    void PopCurrentFile() override;
    [[nodiscard]] bool IsOpen() const override;
    [[nodiscard]] bool Eof() const override;

private:
    enum class BlockMode : uint8_t

    {
        NOT_IN_BLOCK,
        IN_BLOCK,
        BLOCK_BLOCKED
    };

    static int GetLineEndEscapePos(const ParserLine& line);
    void MatchDefineParameters(const ParserLine& line, size_t& currentPos);
    void ContinueDefine(const ParserLine& line, size_t currentPos);
    void ContinueParameters(const ParserLine& line, size_t& currentPos);
    [[nodiscard]] bool MatchDefineDirective(const ParserLine& line, size_t directiveStartPosition, size_t directiveEndPosition);
    [[nodiscard]] bool MatchUndefDirective(const ParserLine& line, size_t directiveStartPosition, size_t directiveEndPosition);
    [[nodiscard]] bool MatchIfDirective(const ParserLine& line, size_t directiveStartPosition, size_t directiveEndPosition);
    [[nodiscard]] bool MatchElIfDirective(const ParserLine& line, size_t directiveStartPosition, size_t directiveEndPosition);
    [[nodiscard]] bool MatchIfdefDirective(const ParserLine& line, size_t directiveStartPosition, size_t directiveEndPosition);
    [[nodiscard]] bool MatchElseDirective(const ParserLine& line, size_t directiveStartPosition, size_t directiveEndPosition);
    [[nodiscard]] bool MatchEndifDirective(const ParserLine& line, size_t directiveStartPosition, size_t directiveEndPosition);
    [[nodiscard]] bool MatchDirectives(const ParserLine& line);
    [[nodiscard]] bool MatchGamePrecompilerDirective(const ParserLine& line, size_t directiveStartPosition, size_t directiveEndPosition) const;

    void RejectBlockOfOtherFile(const ParserLine& line, size_t position, const char* directive) const;
    static void SavePosition(const ParserLine& line, size_t position, std::shared_ptr<std::string>& file, TokenPos& pos);
    void PushBlock(BlockMode mode);
    void PopBlock();
    void TrackFileOfLine(const ParserLine& line);
    void CheckParameterCount(const ParserLine& line, unsigned linePos, const Define* macro, const std::vector<std::string>& parameters) const;

    [[nodiscard]] bool IsStringQuote(char c) const;
    bool ExtractParametersFromMacroUsage(
        const ParserLine& line, const unsigned& linePos, MacroParameterState& state, const std::string& input, unsigned& inputPos) const;
    bool FindMacroForIdentifier(const std::string& input, unsigned identifierStart, unsigned identifierEnd, const Define*& value) const;

    static bool MatchDefinedExpression(const ParserLine& line, size_t& pos, std::string& definitionName);
    void ExpandDefinedExpressions(ParserLine& line) const;

    bool FindNextMacro(const std::string& input, unsigned& inputPos, unsigned& defineStart, const DefinesStreamProxy::Define*& define) const;

    static void ProcessTokenPastingOperators(const ParserLine& line, const unsigned& linePos, std::string& input, bool gamePrecompilerSemantics);
    static void InsertMacroParameters(std::ostringstream& out,
                                      const DefinesStreamProxy::Define* macro,
                                      const std::vector<std::string>& parameterValues,
                                      const std::vector<std::string>& expandedParameterValues,
                                      bool gamePrecompilerSemantics);
    void ExpandMacro(ParserLine& line,
                     unsigned& linePos,
                     std::ostringstream& out,
                     std::vector<const Define*>& callstack,
                     const DefinesStreamProxy::Define* macro,
                     const std::vector<std::string>& parameterValues);

    void ContinueMacroParameters(
        const ParserLine& line, const unsigned& linePos, MacroParameterState& state, const std::string& input, unsigned& inputPos) const;
    void ContinueMultiLineMacro(ParserLine& line);
    void CompleteMultiLineMacro(ParserLine& line, unsigned pos);
    void ContinueWaitingForMacroParameters(ParserLine& line);

    void ProcessNestedMacros(ParserLine& line, unsigned& linePos, std::vector<const Define*>& callstack, std::string& input);
    void ProcessMacrosSingleLine(ParserLine& line);
    void ProcessMacrosMultiLine(ParserLine& line);
    void ProcessMacrosLikeGamePrecompiler(ParserLine& line, const Define* firstMacro, size_t firstExpansionLength);

    IParserLineStream* const m_stream;
    const bool m_skip_directive_lines;
    bool m_game_precompiler_semantics;
    std::map<std::string, Define> m_defines;
    std::stack<BlockMode> m_modes;
    // With game precompiler semantics: the depth of the file of each conditional block in the stack of included files
    std::stack<size_t> m_mode_file_depths;
    std::stack<bool> m_mode_had_else;
    std::vector<std::string> m_file_stack;
    unsigned m_ignore_depth;

    bool m_in_define;
    ParameterState m_parameter_state;
    Define m_current_define;
    std::ostringstream m_current_define_value;
    std::vector<std::string> m_current_define_parameters;
    bool m_current_define_parameterized;

    const Define* m_current_macro;
    MacroParameterState m_multi_line_macro_parameters;
    bool m_waiting_for_macro_parameters;
    std::shared_ptr<std::string> m_waiting_macro_file;
    TokenPos m_waiting_macro_pos;
    std::shared_ptr<std::string> m_define_file;
    TokenPos m_define_pos;
};
