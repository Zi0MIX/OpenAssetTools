#pragma once

#include "Parsing/IParserLineStream.h"
#include "Parsing/TokenPos.h"

#include <cstddef>

class AbstractDirectiveStreamProxy : public IParserLineStream
{
protected:
    AbstractDirectiveStreamProxy() = default;

    static TokenPos CreatePos(const ParserLine& line, size_t position);

    // The games run a directive wherever it appears on a line, after the text before it. That is not supported.
    static void RejectTextBeforeDirective(const ParserLine& line, size_t directiveStartPosition);

    static bool SkipWhitespace(const ParserLine& line, size_t& position);
    static bool ExtractInteger(const ParserLine& line, size_t& position, int& value);
    static bool ExtractIdentifier(const ParserLine& line, size_t& position);
    static bool MatchCharacter(const ParserLine& line, size_t& position, char c);
    static bool MatchNextCharacter(const ParserLine& line, size_t& position, char c);
    static bool MatchString(const ParserLine& line, size_t& position, const char* str, size_t len);
    static bool MatchNextString(const ParserLine& line, size_t& position, const char* str, size_t len);

    /**
     * \brief Finds the "#" of a directive outside of strings.
     * \param directiveStartPosition Receives the position of the "#", or with game precompiler semantics the position just before the
     * directive name, which may follow the "#" after whitespace
     * \param directiveEndPos Receives the end of the directive name
     * \param gamePrecompilerSemantics Like the precompiler of the games: text in single quotes is a literal like a string, whitespace may
     * follow the "#" and the directive name ends at the first character that cannot be part of a name, as in "#if(1)"
     */
    static bool FindDirective(const ParserLine& line, size_t& directiveStartPosition, size_t& directiveEndPos, bool gamePrecompilerSemantics = false);
};
