#pragma once

#include "Asset/IAssetCreator.h"
#include "Localize/CommonLocalizeEntry.h"
#include "Localize/Parsing/ILocalizeFileDuplicationChecker.h"
#include "SearchPath/ISearchPath.h"
#include "Zone/Zone.h"

#include <string>
#include <unordered_set>
#include <vector>

class CommonLocalizeLoader : ILocalizeFileDuplicationChecker
{
public:
    CommonLocalizeLoader(ISearchPath& searchPath, Zone& zone);

    AssetCreationResult CreateLocalizeAsset(const std::string& assetName, AssetCreationContext& context);

    /**
     * \brief Warns about references of other assets, like the text of menus, that are only found when the keys of a localize file
     * are prefixed with the name of the file like the Mod Tools linker does.
     */
    void ReportReferencesMissingFilePrefix(AssetCreationContext& context) const;

protected:
    virtual AssetCreationResult CreateAssetFromCommonAsset(const CommonLocalizeEntry& localizeEntry, AssetCreationContext& context) = 0;

private:
    bool CheckLocalizeEntryForDuplicates(const std::string& key) override;

    ISearchPath& m_search_path;
    Zone& m_zone;

    std::unordered_set<std::string> m_keys;

    // A localize file that was read without prefixing its keys
    struct UnprefixedFile
    {
        std::string m_name;
        std::string m_key_prefix;

        // Upper case keys of the file
        std::unordered_set<std::string> m_keys;
    };

    std::vector<UnprefixedFile> m_unprefixed_files;
};
