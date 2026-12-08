#pragma once

#include "MenuScriptT5.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace menu::t5
{
    /**
     * \brief FS_SanitizeFilename, which the game's file system applies to every file it opens: leading separators are skipped,
     * repeated separators count as one and a dot before a separator or at the end is dropped. Names with ".." or "::" are never
     * found. Names with a drive are never found either, the game always opens files below its own folder.
     * \return The name to open with forward slashes, nullopt when the game never finds the file.
     */
    [[nodiscard]] std::optional<std::string> SanitizeFileName(const std::string& fileName);

    // A token as the menu parser gets it from the precompiler (pc_token_s): strings without their double quotes
    struct MenuToken
    {
        MenuTokenType m_type = MenuTokenType::NONE;
        int m_subtype = 0;
        int m_int_value = 0;
        float m_float_value = 0.0f;
        std::string m_string;

        [[nodiscard]] bool Is(const char* str) const;
        [[nodiscard]] bool IsCaseInsensitive(const char* str) const;
    };

    /**
     * \brief The game's precompiler for menu files (botlib's PC_* functions as T5 has them), working on tokens like the game does.
     *
     * Every error the game reports while precompiling is an error here, and so is every case where the game stops reading the file
     * or the result would depend on undefined behaviour. Warnings of the game stay warnings.
     */
    class MenuPrecompiler
    {
    public:
        // Returns the content of an included file, nullopt if it does not exist. The path uses forward slashes.
        using IncludeOpener = std::function<std::optional<std::string>(const std::string& path)>;

        MenuPrecompiler(const std::string& fileName, const std::string& text, IncludeOpener includeOpener);
        ~MenuPrecompiler();
        MenuPrecompiler(const MenuPrecompiler& other) = delete;
        MenuPrecompiler(MenuPrecompiler&& other) noexcept = delete;
        MenuPrecompiler& operator=(const MenuPrecompiler& other) = delete;
        MenuPrecompiler& operator=(MenuPrecompiler&& other) noexcept = delete;

        // Adds a define without value like the game does for the defines it passes to PC_LoadSourceHandle ("PC" for menus)
        void AddDefine(const std::string& name);

        // PC_ReadTokenHandle: reads the next token with directives and macros applied. False at the end or on an error.
        bool ReadToken(MenuToken& token);

        // PC_ReadLineHandle: reads the next token if it is on the same line, a backslash continues the line. Expands macros.
        bool ReadLine(MenuToken& token);

        // PC_UnreadLastTokenHandle: the token ReadToken returned last is read again
        void UnreadLastToken();

        // PC_SourceFileAndLine: the file and the line the lexer is currently at
        [[nodiscard]] const std::string& GetFileName() const;
        [[nodiscard]] int GetLine() const;

        [[nodiscard]] bool HasError() const;

        // Opens a file from the search paths like an included file, for keywords that read files (UI_FileText)
        [[nodiscard]] std::optional<std::string> ReadFile(const std::string& path) const;

        // Reports a message at the current position like PC_SourceError and PC_SourceWarning do
        void Error(const std::string& message);
        void Warning(const std::string& message) const;

    private:
        struct Define
        {
            std::vector<std::string> m_parameters;
            std::vector<ScriptToken> m_tokens;
        };

        enum class IndentType : std::uint8_t
        {
            IF = 1,
            ELSE = 2,
            ELIF = 4,
            IFDEF = 8,
            IFNDEF = 16,
        };

        enum class Skip : std::uint8_t
        {
            NO = 0,
            YES = 1,
            ALL_ELIFS = 2,
        };

        struct Indent
        {
            IndentType m_type;
            Skip m_skip;
            unsigned m_script_id;

            // Whether the file that opened the block ended without closing it. The game then keeps a pointer to the freed file,
            // which only a file read later can match again if it is put at the same address.
            bool m_leaked;
            unsigned m_leaked_before_script_id;
        };

        struct Script
        {
            std::unique_ptr<MenuScript> m_script;
            unsigned m_id;
        };

        bool ReadSourceToken(ScriptToken& token);
        void UnreadSourceToken(const ScriptToken& token);
        bool ReadLineTokens(ScriptToken& token, bool expandDefines);
        bool CheckTokenString(const char* str);
        bool ReadPrecompilerToken(ScriptToken& token);

        bool ReadDefineParameters(const std::string& name, const Define& define, std::vector<std::vector<ScriptToken>>& parameters);
        bool ExpandDefine(const ScriptToken& defineToken, const Define& define, std::vector<ScriptToken>& result);
        bool ExpandDefineIntoSource(const ScriptToken& defineToken, const Define& define);
        bool CheckExpansionEnds(const ScriptToken& defineToken);
        void ResetExpansionTracking();
        bool CheckPendingTokenCount(size_t additionalTokens, const std::string& defineName);
        bool StringizeTokens(const std::vector<ScriptToken>& tokens, ScriptToken& result);
        bool MergeTokens(ScriptToken& first, const ScriptToken& second);
        [[nodiscard]] const Define* FindDefine(const std::string& name) const;

        void PushIndent(IndentType type, Skip skip);
        bool PopIndent(std::optional<IndentType>& type, Skip& skip);
        bool CurrentScriptOwnsLastIndent(bool& owns);
        [[nodiscard]] unsigned CurrentScriptId() const;

        bool ReadDirective();
        bool ReadDollarDirective();
        bool DirectiveInclude();
        bool DirectiveDefine();
        bool DirectiveUndef();
        bool DirectiveIfDef(IndentType type);
        bool DirectiveIf();
        bool DirectiveElif();
        bool DirectiveElse();
        bool DirectiveEndif();
        bool DirectiveError();
        bool DirectivePragma();
        bool DollarDirectiveEval(bool integer);

        bool Evaluate(std::int32_t* intValue, double* floatValue, bool integer);
        bool DollarEvaluate(std::int32_t* intValue, double* floatValue, bool integer);
        bool EvaluateTokens(const std::vector<ScriptToken>& tokens, std::int32_t* intValue, double* floatValue, bool integer);
        void PushNumberToken(std::int32_t intValue, double floatValue, bool integer);

        IncludeOpener m_include_opener;
        std::vector<Script> m_scripts;
        unsigned m_next_script_id;

        // The tokens to read before the scripts, the next one at the back
        std::vector<ScriptToken> m_tokens;

        std::unordered_map<std::string, Define> m_defines;
        std::vector<Indent> m_indents;
        int m_skip;

        ScriptToken m_last_token;
        bool m_has_last_token;
        bool m_error;

        // Changes with every directive, which can change macros and conditional blocks
        unsigned m_state_version = 0u;

        // Macro expansions since a token was last read from a file, and the state they are compared with to find
        // expansions that repeat themselves (Brent's cycle detection)
        size_t m_expansions_without_source = 0u;
        bool m_has_cycle_state = false;
        std::string m_cycle_define;
        unsigned m_cycle_state_version = 0u;
        std::vector<ScriptToken> m_cycle_tokens;
        size_t m_cycle_steps = 0u;
        size_t m_cycle_period_limit = 1u;

        // Strings that follow each other are read with recursive calls like the game does
        unsigned m_concatenation_depth = 0u;
    };
} // namespace menu::t5
