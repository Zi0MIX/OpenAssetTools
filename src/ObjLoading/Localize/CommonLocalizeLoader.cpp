#include "CommonLocalizeLoader.h"

#include "Localize/LocalizeCommon.h"
#include "Localize/Parsing/LocalizeFileReader.h"
#include "ObjLoading.h"
#include "Utils/StringUtils.h"

#include <format>

CommonLocalizeLoader::CommonLocalizeLoader(ISearchPath& searchPath, Zone& zone)
    : m_search_path(searchPath),
      m_zone(zone)
{
}

namespace
{
    // Keys of localized strings are prefixed with the upper case name of their file, e.g. "YES" in "menu.str" becomes "MENU_YES"
    std::string GetKeyPrefix(const std::string& assetName)
    {
        const auto lastSeparator = assetName.find_last_of("/\\");
        auto prefix = lastSeparator == std::string::npos ? assetName : assetName.substr(lastSeparator + 1);
        if (prefix.empty())
            return prefix;

        utils::MakeStringUpperCase(prefix);
        prefix += '_';

        return prefix;
    }
} // namespace

AssetCreationResult CommonLocalizeLoader::CreateLocalizeAsset(const std::string& assetName, AssetCreationContext& context)
{
    // Localize files contain the values of all languages, so they may also be placed outside of a language folder
    auto file = m_search_path.Open(std::format("{}/localizedstrings/{}.str", LocalizeCommon::GetNameOfLanguage(m_zone.m_language), assetName));
    if (!file.IsOpen())
        file = m_search_path.Open(std::format("localizedstrings/{}.str", assetName));
    if (!file.IsOpen())
        return AssetCreationResult::NoAction();

    LocalizeFileReader reader(*file.m_stream, assetName, m_zone.m_language, *this);
    LocalizeFileOptions options;
    if (ObjLoading::Configuration.LocalizePrefixKeys)
        options.m_key_prefix = GetKeyPrefix(assetName);
    options.m_use_last_value = ObjLoading::Configuration.LocalizeUseLastValue;
    reader.SetOptions(std::move(options));

    std::vector<CommonLocalizeEntry> localizeEntries;
    if (!reader.ReadLocalizeFile(localizeEntries))
        return AssetCreationResult::Failure();

    auto lastResult = AssetCreationResult::Failure();
    for (const auto& entry : localizeEntries)
    {
        lastResult = CreateAssetFromCommonAsset(entry, context);
        if (!lastResult.HasBeenSuccessful())
            return lastResult;
    }

    return lastResult;
}

bool CommonLocalizeLoader::CheckLocalizeEntryForDuplicates(const std::string& key)
{
    const auto existingEntry = m_keys.find(key);
    if (existingEntry != m_keys.end())
        return false;

    m_keys.emplace(key);
    return true;
}
