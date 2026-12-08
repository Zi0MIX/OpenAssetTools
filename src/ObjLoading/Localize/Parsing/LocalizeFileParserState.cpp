#include "LocalizeFileParserState.h"

#include "Localize/LocalizeCommon.h"
#include "Utils/StringUtils.h"

LocalizeFileParserState::LocalizeFileParserState(const GameLanguage language, ILocalizeFileDuplicationChecker& duplicationChecker, std::string keyPrefix)
    : m_end(false),
      m_language(language),
      m_duplication_checker(duplicationChecker),
      m_key_prefix(std::move(keyPrefix))
{
    m_language_name_caps = LocalizeCommon::GetNameOfLanguage(m_language);
    utils::MakeStringUpperCase(m_language_name_caps);
}
