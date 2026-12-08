#pragma once

#include "Parsing/IParserLineStream.h"

class CommentRemovingStreamProxy final : public IParserLineStream
{
    IParserLineStream* const m_stream;
    const bool m_single_quote_literals;
    bool m_inside_multi_line_comment;
    bool m_next_line_is_comment;
    ParserLine m_multi_line_comment_start_line;
    size_t m_multi_line_comment_pos_in_start_line;

public:
    /**
     * \param stream The stream to remove comments from.
     * \param singleQuoteLiterals Whether text in single quotes is a literal that cannot contain comments, like text in double quotes.
     */
    explicit CommentRemovingStreamProxy(IParserLineStream* stream, bool singleQuoteLiterals = false);

    ParserLine NextLine() override;
    bool IncludeFile(const std::string& filename) override;
    void PopCurrentFile() override;
    [[nodiscard]] bool IsOpen() const override;
    [[nodiscard]] bool Eof() const override;
};
