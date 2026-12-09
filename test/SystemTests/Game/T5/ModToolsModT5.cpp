#include "Game/T5/T5.h"
#include "Linker.h"
#include "OatTestPaths.h"
#include "SystemTestsPaths.h"
#include "ZoneLoading.h"

#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <memory>
#include <string>

namespace fs = std::filesystem;
using namespace T5;
using namespace std::literals;

namespace
{
    const char* GetLocalizedValue(const Zone& zone, const std::string& key)
    {
        const auto* assetInfo = zone.m_pools.GetAsset<AssetLocalize>(key);
        return assetInfo ? assetInfo->Asset()->value : nullptr;
    }

    // A mod laid out like a Mod Tools mod, built the way docs/ModdingT5.md describes
    TEST_CASE("Mod Tools mod (T5)", "[t5][menu][localize][system]")
    {
        const auto testDataPath = oat::paths::GetSystemTestsDirectory() / "Game/T5/ModToolsMod";
        const auto modPath = (testDataPath / "mod").string();
        const auto stockPath = (testDataPath / "stock").string();
        const auto assetSearchPath = modPath + ";" + stockPath;
        const auto sourceSearchPath = (testDataPath / "zone_source").string();
        const auto outputPath = oat::paths::GetTempDirectory("ModToolsModT5");
        const auto outputPathString = outputPath.string();

        const char* arguments[]{
            "SystemTests",
            "--verbose",
            "--base-folder",
            outputPathString.c_str(),
            "--asset-search-path",
            assetSearchPath.c_str(),
            "--source-search-path",
            sourceSearchPath.c_str(),
            "--output-folder",
            outputPathString.c_str(),
            "--localize-mod-tools",
            "ModToolsModT5",
        };

        LinkerArgs linkerArgs;
        auto shouldContinue = true;
        REQUIRE(linkerArgs.ParseArgs(std::size(arguments), arguments, shouldContinue));
        REQUIRE(shouldContinue);

        const auto linker = Linker::Create(std::move(linkerArgs));
        REQUIRE(linker->Start());

        const auto zonePath = outputPath / "ModToolsModT5.ff";
        auto maybeZone = ZoneLoading::LoadZone(zonePath.string(), std::nullopt);
        REQUIRE(maybeZone);
        const auto zone = std::move(*maybeZone);

        // "menufile" rows: a menu file, a menu list and a file of macros, which is a menu list without menus like in the Mod Tools
        const auto* optionsList = zone->m_pools.GetAsset<AssetMenuList>("ui/mod_options.menu");
        const auto* menusList = zone->m_pools.GetAsset<AssetMenuList>("ui/mod_menus.txt");
        const auto* macrosList = zone->m_pools.GetAsset<AssetMenuList>("ui_mp/mod_macros.inc");
        REQUIRE(optionsList);
        REQUIRE(menusList);
        REQUIRE(macrosList);
        CHECK(optionsList->Asset()->menuCount == 1);
        CHECK(menusList->Asset()->menuCount == 1);
        CHECK(macrosList->Asset()->menuCount == 0);

        const auto* optionsMenu = zone->m_pools.GetAsset<AssetMenu>("mod_options");
        const auto* hudMenu = zone->m_pools.GetAsset<AssetMenu>("mod_hud");
        REQUIRE(optionsMenu);
        REQUIRE(hudMenu);

        // The mod's version of a file comes before the stock version, because the mod is first in the asset search path
        REQUIRE(optionsMenu->Asset()->itemCount == 1);
        const auto* optionsItem = optionsMenu->Asset()->items[0];
        CHECK(optionsItem->window.rect.w == 200.0f);
        REQUIRE(optionsItem->typeData.textDef);
        CHECK(optionsItem->typeData.textDef->text == "@MOD_HELLO"s);

        // Keys are prefixed with the name of their file, so the references of the menus are found
        REQUIRE(GetLocalizedValue(*zone, "MOD_HELLO"));
        CHECK(GetLocalizedValue(*zone, "MOD_HELLO") == "Hello"s);
        REQUIRE(GetLocalizedValue(*zone, "MOD_GOODBYE"));
        CHECK(GetLocalizedValue(*zone, "MOD_GOODBYE") == "Goodbye"s);
        CHECK_FALSE(GetLocalizedValue(*zone, "HELLO"));
    }
} // namespace
