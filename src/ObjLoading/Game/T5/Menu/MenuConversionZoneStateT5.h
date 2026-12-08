#pragma once

#include "Asset/IZoneAssetCreationState.h"
#include "Game/T5/Menu/MenuParserT5.h"
#include "Game/T5/T5.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace T5
{
    // A menu file that was already loaded for the zone, which other menu lists reuse
    struct LoadedMenuFile
    {
        // Every menu the file defines in order, a menu with the name of an earlier one is that earlier menu
        std::vector<XAssetInfo<menuDef_t>*> m_menus;

        // The global asset values the menus of the file started with
        menu::t5::MenuGlobalAssetValues m_global_values_before;

        // The global asset values the file sets for the menu files that follow it
        menu::t5::MenuGlobalAssetOverrides m_global_overrides;
    };

    class MenuConversionZoneState final : public IZoneAssetCreationState
    {
    public:
        void AddLoadedFile(std::string loadedFileName, LoadedMenuFile loadedFile);

        // Every menu file that was already loaded for this zone, by normalized file name
        std::unordered_map<std::string, LoadedMenuFile> m_menus_by_filename;

        // All menus of this zone by lower case name
        std::unordered_map<std::string, XAssetInfo<menuDef_t>*> m_menus_by_name;

        menu::t5::MenuLoadState m_load_state;
    };
} // namespace T5
