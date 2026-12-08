#pragma once

#include <cstdint>
#include <string>

namespace menu::t5
{
    // Token types of the game's script lexer. The numeric values are part of the behaviour:
    // event scripts quote STRING and LITERAL tokens and drop HASH tokens.
    enum class MenuTokenType : std::uint8_t
    {
        NONE = 0,
        STRING = 1,
        LITERAL = 2,
        NUMBER = 3,
        NAME = 4,
        PUNCTUATION = 5,
        HASH = 6,
    };

    // Punctuation subtypes of the game's default punctuation table that the precompiler and the menu parser look at
    namespace punctuation
    {
        inline constexpr int LOGIC_AND = 5;
        inline constexpr int LOGIC_OR = 6;
        inline constexpr int LOGIC_GEQ = 7;
        inline constexpr int LOGIC_LEQ = 8;
        inline constexpr int LOGIC_EQ = 9;
        inline constexpr int LOGIC_UNEQ = 10;
        inline constexpr int INC = 16;
        inline constexpr int DEC = 17;
        inline constexpr int RSHIFT = 21;
        inline constexpr int LSHIFT = 22;
        inline constexpr int MUL = 26;
        inline constexpr int DIV = 27;
        inline constexpr int MOD = 28;
        inline constexpr int ADD = 29;
        inline constexpr int SUB = 30;
        inline constexpr int BIN_AND = 32;
        inline constexpr int BIN_OR = 33;
        inline constexpr int BIN_XOR = 34;
        inline constexpr int BIN_NOT = 35;
        inline constexpr int LOGIC_NOT = 36;
        inline constexpr int LOGIC_GREATER = 37;
        inline constexpr int LOGIC_LESS = 38;
        inline constexpr int COLON = 42;
        inline constexpr int QUESTION_MARK = 43;
        inline constexpr int PARENTHESES_OPEN = 44;
        inline constexpr int PARENTHESES_CLOSE = 45;
    } // namespace punctuation

    // Subtype the engine gives the single character "-" punctuation.
    // Event scripts do not put a space after it so that "- 1" stays "-1".
    inline constexpr int PUNCTUATION_SUBTYPE_MINUS = punctuation::SUB;

    // Number subtype flags of the game's script lexer
    namespace number
    {
        inline constexpr int DECIMAL = 0x8;
        inline constexpr int HEX = 0x100;
        inline constexpr int OCTAL = 0x200;
        inline constexpr int BINARY = 0x400;
        inline constexpr int FLOAT = 0x800;
        inline constexpr int INTEGER = 0x1000;
        inline constexpr int LONG = 0x2000;
        inline constexpr int UNSIGNED = 0x4000;
    } // namespace number

    // The size of the token buffer of the game's script lexer, including the terminating NUL
    inline constexpr size_t MAX_TOKEN = 1024u;

    // A token like the game's precompiler keeps it: strings keep their quotes
    struct ScriptToken
    {
        MenuTokenType m_type = MenuTokenType::NONE;
        int m_subtype = 0;
        std::uint32_t m_int_value = 0u;
        double m_float_value = 0.0;
        std::string m_string;

        // The line of the script the token starts on and the number of line breaks between it and the token before
        int m_line = 0;
        int m_lines_crossed = 0;

        // Whether white space separates the token from the text before it (PC_WhiteSpaceBeforeToken)
        bool m_white_space_before = false;

        [[nodiscard]] bool Is(const char* str) const
        {
            return m_string == str;
        }
    };

    /**
     * \brief Removes comments like the game's Com_Compress does before a script is read: quotes do not protect them,
     * line breaks inside block comments are kept and an unclosed block comment hides the rest of the text.
     */
    std::string RemoveComments(const std::string& text, bool& unclosedBlockComment);

    /**
     * \brief The game's script lexer for one file (LoadScriptFile and PS_ReadToken).
     *
     * Comments are removed from the whole file first like the game's Com_Compress does, without regard for quotes.
     * Tokens are then read with the game's rules for white space, names, numbers, strings and punctuation.
     */
    class MenuScript
    {
    public:
        MenuScript(std::string fileName, const std::string& text);

        // Reads the next token. False at the end of the script or on an error.
        bool ReadToken(ScriptToken& token);

        // Whether the read position reached the end of the file as it was before comments were removed (EndOfScript).
        // The game only closes conditional blocks a file left open when this is true.
        [[nodiscard]] bool EndOfScript() const;

        [[nodiscard]] bool HasError() const;
        [[nodiscard]] const std::string& GetFileName() const;
        [[nodiscard]] int GetLine() const;

    private:
        [[nodiscard]] char At(size_t offset = 0) const;
        bool ReadWhiteSpace();
        bool ReadString(ScriptToken& token, char quote);
        bool ReadEscapeCharacter(char& out);
        bool ReadNumber(ScriptToken& token);
        bool ReadName(ScriptToken& token);
        bool ReadPunctuation(ScriptToken& token);
        void Error(const std::string& message);
        void Warning(const std::string& message) const;

        std::string m_file_name;
        std::string m_buffer;
        size_t m_original_length;
        size_t m_pos;
        int m_line;

        // The line of a NUL character in the file, where the game stops reading it. 0 without one.
        int m_nul_line;
        bool m_error;
    };

    // Converts like the game's x86 code does: values beyond the range of a float become infinite
    [[nodiscard]] float NarrowToFloat(double value);
} // namespace menu::t5
