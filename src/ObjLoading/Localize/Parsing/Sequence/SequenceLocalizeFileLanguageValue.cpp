#include "SequenceLocalizeFileLanguageValue.h"

#include "Parsing/Simple/Matcher/SimpleMatcherFactory.h"
#include "Utils/Logging/Log.h"
#include "Utils/StringUtils.h"

#include <sstream>

SequenceLocalizeFileLanguageValue::SequenceLocalizeFileLanguageValue()
{
    const SimpleMatcherFactory create(this);

    AddMatchers({
        // StringEd takes the keyword without case, the prefix is checked when the line matched
        create.Identifier().Capture(CAPTURE_LANGUAGE_NAME),
        create.String().Capture(CAPTURE_ENTRY_VALUE),
        create.Type(SimpleParserValueType::NEW_LINE),
    });
}

void SequenceLocalizeFileLanguageValue::ProcessMatch(LocalizeFileParserState* state, SequenceResult<SimpleParserValue>& result) const
{
    const auto& langToken = result.NextCapture(CAPTURE_LANGUAGE_NAME);
    const auto& valueToken = result.NextCapture(CAPTURE_ENTRY_VALUE);

    // StringEd compares the keyword and the language name without case
    auto langName = langToken.IdentifierValue();
    utils::MakeStringUpperCase(langName);
    if (!langName.starts_with("LANG_"))
        throw ParsingException(langToken.GetPos(), std::format("Could not parse expression: {}", langToken.IdentifierValue()));
    langName = langName.substr(std::char_traits<char>::length("LANG_"));

    const auto& currentReference = state->m_current_reference;
    if (currentReference.empty())
        throw ParsingException(langToken.GetPos(), std::format("Unexpected \"{}\" before the first REFERENCE", langToken.IdentifierValue()));

    const auto useLastValue = state->m_options.m_use_last_value;
    if (!state->IsKnownLanguageName(langName))
    {
        con::warn("Localize: reference \"{}\" has a value for the unknown language \"{}\", which is {}",
                  currentReference,
                  langToken.IdentifierValue(),
                  useLastValue ? "used like the Mod Tools linker does" : "ignored");
    }

    if (useLastValue)
    {
        // The Mod Tools linker uses the last value of a reference, whatever language it is given for
        if (state->m_current_entry_index)
        {
            con::warn("Localize: reference \"{}\" has more than one value, the last one ({}) is used like the Mod Tools linker does",
                      currentReference,
                      langToken.IdentifierValue());
            state->m_entries[*state->m_current_entry_index].m_value = valueToken.StringValue();
            return;
        }

        if (!state->m_duplication_checker.CheckLocalizeEntryForDuplicates(currentReference))
            con::warn("Localize: a value for reference \"{}\" was already defined", currentReference);

        state->m_current_entry_index = state->m_entries.size();
        state->m_entries.emplace_back(currentReference, valueToken.StringValue());
        return;
    }

    const auto alreadyDefinedLanguage = state->m_current_reference_languages.find(langName);
    if (alreadyDefinedLanguage != state->m_current_reference_languages.end())
    {
        throw ParsingException(
            langToken.GetPos(),
            std::format("Value for reference \"{}\" already defined for language \"{}\"", state->m_current_reference, langToken.IdentifierValue()));
    }
    state->m_current_reference_languages.emplace(langName);

    if (langName == state->m_language_name_caps)
    {
        if (!state->m_duplication_checker.CheckLocalizeEntryForDuplicates(currentReference))
        {
            con::warn("Localize: a value for reference \"{}\" was already defined", currentReference);
        }

        state->m_entries.emplace_back(currentReference, valueToken.StringValue());
    }
}
