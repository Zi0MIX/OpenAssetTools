#include "CommonLocalizeLoader.h"

#include "Localize/LocalizeCommon.h"
#include "Localize/LocalizeReferenceZoneState.h"
#include "Localize/Parsing/LocalizeFileReader.h"
#include "ObjLoading.h"
#include "Utils/Logging/Log.h"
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

    if (!ObjLoading::Configuration.LocalizePrefixKeys)
    {
        UnprefixedFile unprefixedFile{.m_name = assetName, .m_key_prefix = GetKeyPrefix(assetName), .m_keys = {}};
        for (const auto& entry : localizeEntries)
        {
            auto key = entry.m_key;
            utils::MakeStringUpperCase(key);
            unprefixedFile.m_keys.emplace(std::move(key));
        }

        m_unprefixed_files.emplace_back(std::move(unprefixedFile));
    }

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

void CommonLocalizeLoader::ReportReferencesMissingFilePrefix(AssetCreationContext& context) const
{
    if (m_unprefixed_files.empty())
        return;

    std::unordered_set<std::string> existingKeys;
    for (const auto& key : m_keys)
    {
        auto upperCaseKey = key;
        utils::MakeStringUpperCase(upperCaseKey);
        existingKeys.emplace(std::move(upperCaseKey));
    }

    const auto& references = context.GetZoneAssetCreationState<LocalizeReferenceZoneState>().m_references;
    for (const auto& file : m_unprefixed_files)
    {
        if (file.m_key_prefix.empty())
            continue;

        const std::pair<const std::string, std::string>* firstReference = nullptr;
        auto referenceCount = 0u;
        for (const auto& reference : references)
        {
            auto key = reference.first;
            utils::MakeStringUpperCase(key);

            // The game looks up the key as it is written, so only keys that are found when prefixing the keys of the file are reported
            if (!key.starts_with(file.m_key_prefix) || existingKeys.contains(key) || !file.m_keys.contains(key.substr(file.m_key_prefix.size())))
                continue;

            if (!firstReference)
                firstReference = &reference;
            referenceCount++;
        }

        if (!firstReference)
            continue;

        con::warn("Localize: {} reference(s) like \"@{}\" ({}) are only found in \"{}\" when its keys are prefixed with \"{}\" like the Mod Tools linker does. "
                  "Without the prefix these strings are missing in game. Use --localize-mod-tools for the .str files of Mod Tools mods.",
                  referenceCount,
                  firstReference->first,
                  firstReference->second,
                  file.m_name,
                  file.m_key_prefix);
    }
}
