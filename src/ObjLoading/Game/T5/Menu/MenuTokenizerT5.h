#pragma once

#include "Parsing/IParserLineStream.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace menu::t5
{
    // Token types of the engine's script lexer. The numeric values are part of the behaviour:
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

    // Subtype the engine gives the single character "-" punctuation.
    // Event scripts do not put a space after it so that "- 1" stays "-1".
    inline constexpr int PUNCTUATION_SUBTYPE_MINUS = 30;

    struct MenuToken
    {
        MenuTokenType m_type = MenuTokenType::NONE;
        int m_subtype = 0;
        int m_int_value = 0;
        float m_float_value = 0.0f;
        std::string m_string;

        std::shared_ptr<std::string> m_file_name;
        int m_line = 0;
        int m_lines_crossed = 0;

        [[nodiscard]] bool Is(const char* str) const;
        [[nodiscard]] bool IsCaseInsensitive(const char* str) const;
    };

    /**
     * \brief Splits preprocessed menu source into tokens the way the engine's script lexer (botlib precompiler) does.
     *
     * Preprocessing (comments, includes and defines) is done by the line stream.
     * The tokenizer reproduces the lexer details that end up in compiled menus:
     * how numbers are evaluated, which characters form names and punctuation,
     * string escape sequences and the merging of adjacent string literals.
     */
    class MenuTokenizer
    {
    public:
        explicit MenuTokenizer(IParserLineStream& stream);

        // Reads the next token. Double quotes of strings are removed. False at the end of input or on a lexer error.
        bool ReadToken(MenuToken& token);

        // Like ReadToken, but only succeeds when the token is on the same line as the previous one.
        bool ReadTokenOnSameLine(MenuToken& token);

        // Makes the last read token be read again by the next read.
        void UnreadToken();

        [[nodiscard]] bool HasError() const;
        [[nodiscard]] const std::string& GetFileName() const;
        [[nodiscard]] int GetLine() const;

    private:
        struct Position
        {
            size_t m_line_index;
            size_t m_column;
        };

        [[nodiscard]] char CharAt(const Position& position) const;
        [[nodiscard]] char PeekChar(size_t offset = 0) const;
        void Advance(size_t count = 1);
        bool SkipWhiteSpace(int& linesCrossed);

        bool ReadRawToken(MenuToken& token);
        bool ReadString(MenuToken& token, char quote);
        bool ReadEscapeCharacter(char& out);
        void ReadNumber(MenuToken& token);
        void ReadName(MenuToken& token);
        bool ReadPunctuation(MenuToken& token);
        void ReportError(const std::string& message);

        std::vector<ParserLine> m_lines;
        Position m_position;

        MenuToken m_last_token;
        bool m_token_available;
        bool m_has_last_token;
        bool m_error;
    };
} // namespace menu::t5
