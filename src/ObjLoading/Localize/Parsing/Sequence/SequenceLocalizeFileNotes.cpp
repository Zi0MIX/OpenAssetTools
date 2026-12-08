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
        create.OptionalLoop(create.Or({
            create.String(),
            create.Identifier(),
            create.Integer(),
            create.FloatingPoint(),
        })),
        create.Type(SimpleParserValueType::NEW_LINE),
    });
}

void SequenceLocalizeFileNotes::ProcessMatch(LocalizeFileParserState* state, SequenceResult<SimpleParserValue>& result) const {}
