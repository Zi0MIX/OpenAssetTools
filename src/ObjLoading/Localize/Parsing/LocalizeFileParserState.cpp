#include "LocalizeFileParserState.h"

#include "Localize/LocalizeCommon.h"
#include "Utils/StringUtils.h"

LocalizeFileParserState::LocalizeFileParserState(const GameLanguage language, ILocalizeFileDuplicationChecker& duplicationChecker, LocalizeFileOptions options)
    : m_end(false),
      m_language(language),
      m_duplication_checker(duplicationChecker),
      m_options(std::move(options))
{
    m_language_name_caps = LocalizeCommon::GetNameOfLanguage(m_language);
    utils::MakeStringUpperCase(m_language_name_caps);

    for (auto knownLanguage = static_cast<int>(GameLanguage::LANGUAGE_ENGLISH); knownLanguage <= static_cast<int>(GameLanguage::LANGUAGE_FULL_JAPANESE);
         knownLanguage++)
    {
        auto name = LocalizeCommon::GetNameOfLanguage(static_cast<GameLanguage>(knownLanguage));
        utils::MakeStringUpperCase(name);
        m_known_language_names_caps.emplace(std::move(name));
    }
}

bool LocalizeFileParserState::IsKnownLanguageName(const std::string& languageNameCaps) const
{
    return m_known_language_names_caps.contains(languageNameCaps);
}
