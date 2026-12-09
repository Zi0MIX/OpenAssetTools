#pragma once

#include "Asset/IZoneAssetCreationState.h"

#include <map>
#include <string>

/**
 * \brief The localized strings that assets of the zone refer to, like \c "@MENU_YES" in the text of a menu item.
 * Loaders of localize files use them to find references that their keys do not match.
 */
class LocalizeReferenceZoneState final : public IZoneAssetCreationState
{
public:
    /**
     * \brief Remembers a reference to a localized string.
     * \param key The key of the localized string, without the leading \c '@'
     * \param location Where the reference was found, only the first location of each key is kept
     */
    void AddReference(const std::string& key, const std::string& location);

    // The first location of each referenced key, by key
    std::map<std::string, std::string> m_references;
};
