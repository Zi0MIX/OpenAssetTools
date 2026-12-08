#include "CommentRemovingStreamProxy.h"

#include "Parsing/ParsingException.h"

CommentRemovingStreamProxy::CommentRemovingStreamProxy(IParserLineStream* stream, const CommentSyntax syntax)
    : m_stream(stream),
      m_syntax(syntax),
      m_inside_multi_line_comment(false),
      m_next_line_is_comment(false),
      m_multi_line_comment_pos_in_start_line(0u)
{
}

ParserLine CommentRemovingStreamProxy::NextLine()
{
    auto line = m_stream->NextLine();

    if (line.IsEof() && m_inside_multi_line_comment)
    {
        throw ParsingException(
            TokenPos(*m_multi_line_comment_start_line.m_filename, m_multi_line_comment_start_line.m_line_number, m_multi_line_comment_pos_in_start_line + 1u),
            "Unclosed multi-line comment");
    }

    if (m_syntax == CommentSyntax::GAME_SCRIPT)
    {
        // The game removes comments of each file separately, so a block comment ends with its file
        if (m_inside_multi_line_comment && !line.IsEof() && *line.m_filename != *m_multi_line_comment_start_line.m_filename)
        {
            throw ParsingException(TokenPos(*m_multi_line_comment_start_line.m_filename,
                                            m_multi_line_comment_start_line.m_line_number,
                                            m_multi_line_comment_pos_in_start_line + 1u),
                                   "Unclosed multi-line comment");
        }

        // The game stops reading a file at a NUL character, even inside of a comment
        if (const auto nul = line.m_line.find('\0'); nul != std::string::npos)
        {
            throw ParsingException(TokenPos(*line.m_filename, line.m_line_number, nul + 1u), "Unexpected NUL character, the game stops reading the file here");
        }
    }

    if (m_next_line_is_comment)
    {
        m_next_line_is_comment = !line.m_line.empty() && line.m_line[line.m_line.size() - 1] == '\\';
        return ParserLine(line.m_filename, line.m_line_number, std::string());
    }

    auto multiLineCommentStartInCurrentLine = 0u;
    auto inString = false;
    auto stringQuote = '"';
    auto isEscaped = false;
    for (auto i = 0u; i < line.m_line.size(); i++)
    {
        const auto c = line.m_line[i];

        if (m_inside_multi_line_comment)
        {
            if (c == '*' && i + 1 < line.m_line.size() && line.m_line[i + 1] == '/')
            {
                line.m_line.erase(multiLineCommentStartInCurrentLine, i + 2 - multiLineCommentStartInCurrentLine);
                i = multiLineCommentStartInCurrentLine - 1;
                multiLineCommentStartInCurrentLine = 0;
                m_inside_multi_line_comment = false;
            }
        }
        else if (inString)
        {
            if (isEscaped)
                isEscaped = false;
            else if (c == '\\')
                isEscaped = true;
            else if (c == stringQuote)
                inString = false;
        }
        else
        {
            if (c == '"' && m_syntax == CommentSyntax::C)
            {
                inString = true;
                stringQuote = c;
            }
            else if (c == '/' && i + 1 < line.m_line.size())
            {
                const auto c1 = line.m_line[i + 1];

                if (c1 == '*')
                {
                    multiLineCommentStartInCurrentLine = i;
                    m_inside_multi_line_comment = true;
                    m_multi_line_comment_start_line = line;
                    m_multi_line_comment_pos_in_start_line = i;
                }
                else if (c1 == '/')
                {
                    m_next_line_is_comment = m_syntax == CommentSyntax::C && line.m_line[line.m_line.size() - 1] == '\\';
                    line.m_line.erase(i);
                    return line;
                }
            }
        }
    }

    if (m_inside_multi_line_comment)
        line.m_line.erase(multiLineCommentStartInCurrentLine);

    return line;
}

bool CommentRemovingStreamProxy::IncludeFile(const std::string& filename)
{
    return m_stream->IncludeFile(filename);
}

void CommentRemovingStreamProxy::PopCurrentFile()
{
    m_stream->PopCurrentFile();
}

bool CommentRemovingStreamProxy::IsOpen() const
{
    return m_stream->IsOpen();
}

bool CommentRemovingStreamProxy::Eof() const
{
    return m_stream->Eof();
}
