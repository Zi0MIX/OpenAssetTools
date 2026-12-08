#include "SequenceLocalizeFileNotes.h"

#include "Parsing/Simple/Matcher/SimpleMatcherFactory.h"

SequenceLocalizeFileNotes::SequenceLocalizeFileNotes()
{
    const SimpleMatcherFactory create(this);

    // Like StringEd, which ignores these lines with whatever follows the keyword
    AddMatchers({
        create.Or({
            create.Keyword("FILENOTES"),
            create.Keyword("NOTES"),
            create.Keyword("FLAGS"),
        }),
        // The localize lexer reads no numbers, digits and punctuation are characters
        create.OptionalLoop(create.Or({
            create.String(),
            create.Identifier(),
            create.Type(SimpleParserValueType::CHARACTER),
            create.Type(SimpleParserValueType::MULTI_CHARACTER),
        })),
        create.Type(SimpleParserValueType::NEW_LINE),
    });
}

void SequenceLocalizeFileNotes::ProcessMatch(LocalizeFileParserState* state, SequenceResult<SimpleParserValue>& result) const {}
