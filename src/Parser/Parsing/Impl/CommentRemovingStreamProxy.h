#pragma once

#include "Parsing/IParserLineStream.h"

#include <cstdint>

enum class CommentSyntax : std::uint8_t
{
    // Like C: a line comment ending with a backslash continues on the next line
    C,

    // Like the games' script loader (Com_Compress), which removes comments before the text is tokenized:
    // quotes do not protect comments, a line comment always ends at the end of its line,
    // a block comment cannot continue in another file and a NUL character ends the file
    GAME_SCRIPT
};

class CommentRemovingStreamProxy final : public IParserLineStream
{
    IParserLineStream* const m_stream;
    const CommentSyntax m_syntax;
    bool m_inside_multi_line_comment;
    bool m_next_line_is_comment;
    ParserLine m_multi_line_comment_start_line;
    size_t m_multi_line_comment_pos_in_start_line;

public:
    /**
     * \param stream The stream to remove comments from.
     * \param syntax The comment rules to follow.
     */
    explicit CommentRemovingStreamProxy(IParserLineStream* stream, CommentSyntax syntax = CommentSyntax::C);

    ParserLine NextLine() override;
    bool IncludeFile(const std::string& filename) override;
    void PopCurrentFile() override;
    [[nodiscard]] bool IsOpen() const override;
    [[nodiscard]] bool Eof() const override;
};
