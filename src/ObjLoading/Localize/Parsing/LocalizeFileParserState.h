#pragma once

#include "Game/GameLanguage.h"
#include "ILocalizeFileDuplicationChecker.h"
#include "Localize/CommonLocalizeEntry.h"

#include <cstddef>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

class LocalizeFileOptions
{
public:
    // Prepended to the name of every reference, like the Mod Tools prepend the upper case name of the file
    std::string m_key_prefix;

    // Like the Mod Tools linker, use the last value of every reference whatever language it is given for
    bool m_use_last_value = false;
};

class LocalizeFileParserState
{
public:
    LocalizeFileParserState(GameLanguage language, ILocalizeFileDuplicationChecker& duplicationChecker, LocalizeFileOptions options);

    [[nodiscard]] bool IsKnownLanguageName(const std::string& languageNameCaps) const;

    bool m_end;

    std::vector<CommonLocalizeEntry> m_entries;

    GameLanguage m_language;
    ILocalizeFileDuplicationChecker& m_duplication_checker;
    std::string m_language_name_caps;
    LocalizeFileOptions m_options;

    std::string m_current_reference;
    std::unordered_set<std::string> m_current_reference_languages;

    // The entry of the current reference when it already has one
    std::optional<size_t> m_current_entry_index;

private:
    std::unordered_set<std::string> m_known_language_names_caps;
};
