#include "IncludingStreamProxy.h"

#include "Parsing/ParsingException.h"

#include <algorithm>
#include <filesystem>
#include <format>

namespace fs = std::filesystem;

IncludingStreamProxy::IncludingStreamProxy(IParserLineStream* stream)
    : m_stream(stream),
      m_game_precompiler_semantics(false)
{
}

void IncludingStreamProxy::SetGamePrecompilerSemantics(const bool value)
{
    m_game_precompiler_semantics = value;
}

bool IncludingStreamProxy::ExtractIncludeFilename(const ParserLine& line,
                                                  const size_t includeDirectivePosition,
                                                  size_t& filenameStartPosition,
                                                  size_t& filenameEndPosition)
{
    auto currentPos = includeDirectivePosition;
    bool isDoubleQuotes;

    while (isspace(static_cast<unsigned char>(line.m_line[currentPos])))
    {
        if (currentPos++ >= line.m_line.size())
            throw ParsingException(CreatePos(line, currentPos - 1), INCLUDE_QUOTES_ERROR);
    }

    if (line.m_line[currentPos] == '"')
        isDoubleQuotes = true;
    else if (line.m_line[currentPos] == '<')
        isDoubleQuotes = false;
    else
        throw ParsingException(CreatePos(line, currentPos - 1), INCLUDE_QUOTES_ERROR);

    filenameStartPosition = ++currentPos;
    filenameEndPosition = 0;

    for (; currentPos < line.m_line.size(); currentPos++)
    {
        const auto c = line.m_line[currentPos];

        if (c == '"')
        {
            if (!isDoubleQuotes)
                throw ParsingException(CreatePos(line, currentPos - 1), "");
            filenameEndPosition = currentPos;
            return true;
        }

        if (c == '>')
        {
            if (isDoubleQuotes)
                throw ParsingException(CreatePos(line, currentPos - 1), INCLUDE_QUOTES_ERROR);
            filenameEndPosition = currentPos;
            return true;
        }
    }

    return false;
}

bool IncludingStreamProxy::MatchIncludeDirective(const ParserLine& line, const size_t directiveStartPos, const size_t directiveEndPos)
{
    auto currentPos = directiveStartPos;

    if (directiveEndPos - directiveStartPos != std::char_traits<char>::length(INCLUDE_DIRECTIVE)
        || !MatchString(line, currentPos, INCLUDE_DIRECTIVE, std::char_traits<char>::length(INCLUDE_DIRECTIVE)))
    {
        return false;
    }

    size_t filenameStart, filenameEnd;

    if (!ExtractIncludeFilename(line, currentPos, filenameStart, filenameEnd))
        throw ParsingException(TokenPos(*line.m_filename, line.m_line_number, static_cast<int>(currentPos)), INCLUDE_QUOTES_ERROR);

    if (filenameEnd <= filenameStart)
        throw ParsingException(CreatePos(line, currentPos), "No filename specified");

    const auto filename = line.m_line.substr(filenameStart, filenameEnd - filenameStart);

    if (!m_stream->IncludeFile(filename))
        throw ParsingException(CreatePos(line, currentPos), std::format("Could not include file \"{}\"", filename));

    // The games read the tokens after the file name once the included file ended
    if (m_game_precompiler_semantics)
    {
        const auto textStart = filenameEnd + 1;
        if (line.m_line.find_first_not_of(" \t\r\n\v\f", textStart) != std::string::npos)
        {
            ParserLine textAfterInclude = line;
            textAfterInclude.m_line.replace(0, textStart, textStart, ' ');
            m_text_after_includes.emplace_back(std::move(textAfterInclude));
        }
    }

    return true;
}

bool IncludingStreamProxy::MatchPragmaOnceDirective(const ParserLine& line, const size_t directiveStartPos, const size_t directiveEndPos)
{
    auto currentPos = directiveStartPos;

    if (directiveEndPos - directiveStartPos != std::char_traits<char>::length(PRAGMA_DIRECTIVE)
        || !MatchString(line, currentPos, PRAGMA_DIRECTIVE, std::char_traits<char>::length(PRAGMA_DIRECTIVE)))
    {
        return false;
    }

    if (!SkipWhitespace(line, currentPos))
        return false;

    if (!MatchString(line, currentPos, ONCE_PRAGMA_COMMAND, std::char_traits<char>::length(ONCE_PRAGMA_COMMAND)))
        return false;

    // The games ignore every pragma
    if (m_game_precompiler_semantics)
        return false;

    const auto absolutePath = absolute(fs::path(*line.m_filename));
    const auto absolutePathStr = absolutePath.string();

    const auto existingPath = m_included_files.find(absolutePathStr);
    if (existingPath != m_included_files.end())
        m_stream->PopCurrentFile();
    else
        m_included_files.emplace(absolutePathStr);

    return true;
}

void IncludingStreamProxy::SetConditionalBlockState(std::function<bool(const ParserLine& line)> isInActiveBlock)
{
    m_is_in_active_block = std::move(isInActiveBlock);
}

bool IncludingStreamProxy::MatchDirectives(const ParserLine& line)
{
    if (m_is_in_active_block && !m_is_in_active_block(line))
        return false;

    size_t directiveStartPos, directiveEndPos;

    if (!FindDirective(line, directiveStartPos, directiveEndPos, m_game_precompiler_semantics))
        return false;

    if (m_game_precompiler_semantics)
        RejectTextBeforeDirective(line, directiveStartPos);

    directiveStartPos++;
    return MatchIncludeDirective(line, directiveStartPos, directiveEndPos) || MatchPragmaOnceDirective(line, directiveStartPos, directiveEndPos);
}

ParserLine IncludingStreamProxy::NextLine()
{
    while (true)
    {
        ParserLine line;
        if (m_next_line)
        {
            line = std::move(*m_next_line);
            m_next_line.reset();
        }
        else
            line = m_stream->NextLine();

        // A line of a file that included others or the end of all files means the included files ended,
        // so the text after their include directives comes first
        if (!m_text_after_includes.empty()
            && (line.IsEof()
                || std::ranges::any_of(m_text_after_includes,
                                       [&line](const ParserLine& textAfterInclude)
                                       {
                                           return *textAfterInclude.m_filename == *line.m_filename;
                                       })))
        {
            // The end of the input is read again from the stream
            if (!line.IsEof())
                m_next_line = std::move(line);
            line = std::move(m_text_after_includes.back());
            m_text_after_includes.pop_back();
        }

        const auto textAfterIncludesBefore = m_text_after_includes.size();
        if (!MatchDirectives(line))
            return line;

        // The text after an include can include another file. The line that was read ahead belongs after that file
        // and after the rest of the text, so it waits with the text after the includes.
        if (m_next_line)
        {
            m_text_after_includes.insert(m_text_after_includes.begin() + static_cast<std::ptrdiff_t>(textAfterIncludesBefore), std::move(*m_next_line));
            m_next_line.reset();
        }

        // In game mode only an include directive matches. Passing on its emptied line before the lines of the included file
        // lets the following streams tell the included file apart from the file that included it.
        if (m_game_precompiler_semantics)
        {
            line.m_line.clear();
            return line;
        }
    }
}

bool IncludingStreamProxy::IncludeFile(const std::string& filename)
{
    return m_stream->IncludeFile(filename);
}

void IncludingStreamProxy::PopCurrentFile()
{
    m_stream->PopCurrentFile();
}

bool IncludingStreamProxy::IsOpen() const
{
    return m_stream->IsOpen();
}

bool IncludingStreamProxy::Eof() const
{
    return m_stream->Eof() && m_text_after_includes.empty() && !m_next_line;
}
