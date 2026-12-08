#include "AbstractDirectiveStreamProxy.h"

#include "Parsing/ParsingException.h"

TokenPos AbstractDirectiveStreamProxy::CreatePos(const ParserLine& line, const size_t position)
{
    // The end of the input does not belong to a file
    if (!line.m_filename)
        return TokenPos();

    return TokenPos(*line.m_filename, line.m_line_number, static_cast<int>(position + 1));
}

bool AbstractDirectiveStreamProxy::SkipWhitespace(const ParserLine& line, size_t& position)
{
    while (true)
    {
        if (position >= line.m_line.size())
            return false;

        if (isspace(static_cast<unsigned char>(line.m_line[position])))
            position++;
        else
            break;
    }

    return true;
}

bool AbstractDirectiveStreamProxy::ExtractInteger(const ParserLine& line, size_t& position, int& value)
{
    if (position >= line.m_line.size())
        return false;

    const auto* startPosition = &line.m_line[position];
    char* endPosition;
    value = strtol(startPosition, &endPosition, 0);
    const auto len = endPosition - startPosition;

    if (len > 0)
    {
        position += len;
        return true;
    }

    return false;
}

bool AbstractDirectiveStreamProxy::ExtractIdentifier(const ParserLine& line, size_t& position)
{
    auto firstChar = true;
    while (true)
    {
        if (position >= line.m_line.size())
            return !firstChar;

        const auto c = line.m_line[position];
        if (isalpha(static_cast<unsigned char>(c)) || c == '_' || !firstChar && isdigit(static_cast<unsigned char>(c)))
        {
            position++;
        }
        else
            return !firstChar;

        firstChar = false;
    }
}

bool AbstractDirectiveStreamProxy::MatchCharacter(const ParserLine& line, size_t& position, char c)
{
    if (position < line.m_line.size() && line.m_line[position] == c)
    {
        position++;
        return true;
    }

    return false;
}

bool AbstractDirectiveStreamProxy::MatchNextCharacter(const ParserLine& line, size_t& position, char c)
{
    return SkipWhitespace(line, position) && MatchCharacter(line, position, c);
}

bool AbstractDirectiveStreamProxy::MatchString(const ParserLine& line, size_t& position, const char* str, size_t len)
{
    if (line.m_line.compare(position, len, str) == 0)
    {
        position += len;
        return true;
    }

    return false;
}

bool AbstractDirectiveStreamProxy::MatchNextString(const ParserLine& line, size_t& position, const char* str, size_t len)
{
    return SkipWhitespace(line, position) && MatchString(line, position, str, len);
}

void AbstractDirectiveStreamProxy::RejectTextBeforeDirective(const ParserLine& line, const size_t directiveStartPosition)
{
    // With game precompiler semantics whitespace may separate the "#" from the directive name
    const auto hashPosition = line.m_line.rfind('#', directiveStartPosition);
    if (hashPosition != std::string::npos && line.m_line.find_first_not_of(" \t\r\n\v\f") < hashPosition)
        throw ParsingException(CreatePos(line, hashPosition), "Text before a precompiler directive on the same line is not supported");
}

bool AbstractDirectiveStreamProxy::FindDirective(const ParserLine& line,
                                                 size_t& directiveStartPosition,
                                                 size_t& directiveEndPos,
                                                 const bool gamePrecompilerSemantics)
{
    directiveStartPosition = 0;
    char stringQuote = 0;
    auto escaped = false;
    for (; directiveStartPosition < line.m_line.size(); directiveStartPosition++)
    {
        const auto c = line.m_line[directiveStartPosition];

        // A "#" inside of a string does not start a directive
        if (stringQuote)
        {
            if (escaped)
                escaped = false;
            else if (c == '\\')
                escaped = true;
            else if (c == stringQuote)
                stringQuote = 0;
            continue;
        }

        if (c == '"' || (c == '\'' && gamePrecompilerSemantics))
        {
            stringQuote = c;
            continue;
        }

        if (isspace(static_cast<unsigned char>(c)))
            continue;

        if (c != '#')
            continue;

        // Neither does the start of a hash string like #"name"
        if (directiveStartPosition + 1 < line.m_line.size() && line.m_line[directiveStartPosition + 1] == '"')
            continue;

        if (gamePrecompilerSemantics)
        {
            // Like PC_ReadDirective, the directive is the name token after the "#": whitespace may come before it and it ends where a name ends
            auto nameStart = directiveStartPosition + 1;
            while (nameStart < line.m_line.size() && (line.m_line[nameStart] == ' ' || line.m_line[nameStart] == '\t'))
                nameStart++;

            directiveStartPosition = nameStart - 1;
            directiveEndPos = nameStart;
            while (directiveEndPos < line.m_line.size()
                   && (isalnum(static_cast<unsigned char>(line.m_line[directiveEndPos])) || line.m_line[directiveEndPos] == '_'))
            {
                directiveEndPos++;
            }

            return true;
        }

        directiveEndPos = directiveStartPosition + 1;
        for (; directiveEndPos < line.m_line.size(); directiveEndPos++)
        {
            const auto c2 = line.m_line[directiveEndPos];

            if (isspace(static_cast<unsigned char>(c2)))
                break;
        }

        return true;
    }

    return false;
}
