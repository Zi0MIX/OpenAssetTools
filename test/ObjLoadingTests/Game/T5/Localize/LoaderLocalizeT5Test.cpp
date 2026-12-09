#include "Game/T5/Localize/LoaderLocalizeT5.h"

#include "Game/T5/GameT5.h"
#include "Localize/LocalizeReferenceZoneState.h"
#include "ObjLoading.h"
#include "SearchPath/MockSearchPath.h"
#include "Utils/Logging/Log.h"
#include "Utils/MemoryManager.h"

#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>

using namespace T5;
using namespace std::literals;

namespace
{
    constexpr auto LOCALIZE_FILE = "VERSION \"1\"\n"
                                   "CONFIG \"C:\\cod\\bin\\StringEd.cfg\"\n"
                                   "FILENOTES \"\"\n"
                                   "\n"
                                   "REFERENCE ENABLED_CAPS\n"
                                   "LANG_ENGLISH \"ENABLED\"\n"
                                   "\n"
                                   "REFERENCE DISABLED_CAPS\n"
                                   "LANG_ENGLISH \"DISABLED\"\n"
                                   "\n"
                                   "ENDMARKER\n";

    class ConfigurationGuard
    {
    public:
        explicit ConfigurationGuard(const bool prefixKeys, const bool useLastValue = false)
            : m_previous_prefix_keys(ObjLoading::Configuration.LocalizePrefixKeys),
              m_previous_use_last_value(ObjLoading::Configuration.LocalizeUseLastValue)
        {
            ObjLoading::Configuration.LocalizePrefixKeys = prefixKeys;
            ObjLoading::Configuration.LocalizeUseLastValue = useLastValue;
        }

        ~ConfigurationGuard()
        {
            ObjLoading::Configuration.LocalizePrefixKeys = m_previous_prefix_keys;
            ObjLoading::Configuration.LocalizeUseLastValue = m_previous_use_last_value;
        }

        ConfigurationGuard(const ConfigurationGuard& other) = delete;
        ConfigurationGuard(ConfigurationGuard&& other) noexcept = delete;
        ConfigurationGuard& operator=(const ConfigurationGuard& other) = delete;
        ConfigurationGuard& operator=(ConfigurationGuard&& other) noexcept = delete;

    private:
        bool m_previous_prefix_keys;
        bool m_previous_use_last_value;
    };

    // Values whose language is not the language of the zone, as the Mod Tools linker handles them
    constexpr auto LANGUAGES_FILE = "VERSION \"1\"\n"
                                    "CONFIG \"C:\\cod\\bin\\StringEd.cfg\"\n"
                                    "FILENOTES \"\"\n"
                                    "\n"
                                    "REFERENCE TYPO\n"
                                    "LANG_ENGLIHS \"typo\"\n"
                                    "\n"
                                    "REFERENCE FRENCH_ONLY\n"
                                    "LANG_FRENCH \"french\"\n"
                                    "\n"
                                    "REFERENCE ENGLISH_THEN_GERMAN\n"
                                    "LANG_ENGLISH \"english\"\n"
                                    "LANG_GERMAN \"german\"\n"
                                    "\n"
                                    "REFERENCE GERMAN_THEN_ENGLISH\n"
                                    "LANG_GERMAN \"german\"\n"
                                    "LANG_ENGLISH \"english\"\n"
                                    "\n"
                                    "REFERENCE ENGLISH_TWICE\n"
                                    "LANG_ENGLISH \"first\"\n"
                                    "LANG_ENGLISH \"second\"\n"
                                    "\n"
                                    "REFERENCE NO_VALUE\n"
                                    "\n"
                                    "REFERENCE AFTER_NO_VALUE\n"
                                    "LANG_ENGLISH \"after\"\n"
                                    "\n"
                                    "ENDMARKER\n";

    const char* GetLocalizedValue(const Zone& zone, const std::string& key)
    {
        const auto* assetInfo = zone.m_pools.GetAsset(AssetLocalize::EnumEntry, key);
        if (!assetInfo)
            return nullptr;

        return static_cast<const LocalizeEntry*>(assetInfo->m_ptr)->value;
    }

    TEST_CASE("LoaderLocalizeT5: Can load localize file from language folder", "[t5][localize][assetloader]")
    {
        const ConfigurationGuard configuration(false);

        MockSearchPath searchPath;
        searchPath.AddFileData("english/localizedstrings/mod.str", LOCALIZE_FILE);

        Zone zone("MockZone", 0, GameId::T5, GamePlatform::PC);
        zone.m_language = GameLanguage::LANGUAGE_ENGLISH;

        MemoryManager memory;
        AssetCreatorCollection creatorCollection(zone);
        IgnoredAssetLookup ignoredAssetLookup;
        AssetCreationContext context(zone, &creatorCollection, &ignoredAssetLookup);

        const auto loader = localize::CreateLoaderT5(memory, searchPath, zone);
        REQUIRE(loader->CreateAsset("mod", context).HasBeenSuccessful());

        CHECK(GetLocalizedValue(zone, "ENABLED_CAPS") == "ENABLED"s);
        CHECK(GetLocalizedValue(zone, "DISABLED_CAPS") == "DISABLED"s);
    }

    TEST_CASE("LoaderLocalizeT5: Reads localize files like StringEd", "[t5][localize][assetloader]")
    {
        const ConfigurationGuard configuration(false);

        // NOTES and FLAGS lines are ignored and language names have no case
        MockSearchPath searchPath;
        searchPath.AddFileData("localizedstrings/mod.str",
                               "VERSION \"1\"\n"
                               "FILENOTES \"\"\n"
                               "\n"
                               "REFERENCE YES\n"
                               "NOTES \"a note\"\n"
                               "FLAGS LEGACY\n"
                               "LANG_english \"Yes\"\n"
                               "\n"
                               "REFERENCE NO\n"
                               "NOTES Do not translate, it's a key (keep it short).\n"
                               "FLAGS 0\n"
                               "NOTES\n"
                               "lang_English \"No\"\n"
                               "\n"
                               "ENDMARKER\n");

        Zone zone("MockZone", 0, GameId::T5, GamePlatform::PC);
        zone.m_language = GameLanguage::LANGUAGE_ENGLISH;

        MemoryManager memory;
        AssetCreatorCollection creatorCollection(zone);
        IgnoredAssetLookup ignoredAssetLookup;
        AssetCreationContext context(zone, &creatorCollection, &ignoredAssetLookup);

        const auto loader = localize::CreateLoaderT5(memory, searchPath, zone);
        REQUIRE(loader->CreateAsset("mod", context).HasBeenSuccessful());

        CHECK(GetLocalizedValue(zone, "YES") == "Yes"s);
        CHECK(GetLocalizedValue(zone, "NO") == "No"s);
    }

    TEST_CASE("LoaderLocalizeT5: Fails on values before the first reference", "[t5][localize][assetloader]")
    {
        const ConfigurationGuard configuration(false);

        // StringEd reports "Unexpected LANG_"
        MockSearchPath searchPath;
        searchPath.AddFileData("localizedstrings/mod.str",
                               "LANG_ENGLISH \"Orphan\"\n"
                               "\n"
                               "REFERENCE YES\n"
                               "LANG_ENGLISH \"Yes\"\n"
                               "\n"
                               "ENDMARKER\n");

        Zone zone("MockZone", 0, GameId::T5, GamePlatform::PC);
        zone.m_language = GameLanguage::LANGUAGE_ENGLISH;

        MemoryManager memory;
        AssetCreatorCollection creatorCollection(zone);
        IgnoredAssetLookup ignoredAssetLookup;
        AssetCreationContext context(zone, &creatorCollection, &ignoredAssetLookup);

        const auto loader = localize::CreateLoaderT5(memory, searchPath, zone);
        CHECK_FALSE(loader->CreateAsset("mod", context).HasBeenSuccessful());
    }

    TEST_CASE("LoaderLocalizeT5: Can load localize file outside of language folder", "[t5][localize][assetloader]")
    {
        const ConfigurationGuard configuration(false);

        MockSearchPath searchPath;
        searchPath.AddFileData("localizedstrings/mod.str", LOCALIZE_FILE);

        Zone zone("MockZone", 0, GameId::T5, GamePlatform::PC);
        zone.m_language = GameLanguage::LANGUAGE_ENGLISH;

        MemoryManager memory;
        AssetCreatorCollection creatorCollection(zone);
        IgnoredAssetLookup ignoredAssetLookup;
        AssetCreationContext context(zone, &creatorCollection, &ignoredAssetLookup);

        const auto loader = localize::CreateLoaderT5(memory, searchPath, zone);
        REQUIRE(loader->CreateAsset("mod", context).HasBeenSuccessful());

        CHECK(GetLocalizedValue(zone, "ENABLED_CAPS") == "ENABLED"s);
    }

    TEST_CASE("LoaderLocalizeT5: Can prefix keys with name of localize file", "[t5][localize][assetloader]")
    {
        const ConfigurationGuard configuration(true);

        MockSearchPath searchPath;
        searchPath.AddFileData("localizedstrings/mod.str", LOCALIZE_FILE);

        Zone zone("MockZone", 0, GameId::T5, GamePlatform::PC);
        zone.m_language = GameLanguage::LANGUAGE_ENGLISH;

        MemoryManager memory;
        AssetCreatorCollection creatorCollection(zone);
        IgnoredAssetLookup ignoredAssetLookup;
        AssetCreationContext context(zone, &creatorCollection, &ignoredAssetLookup);

        const auto loader = localize::CreateLoaderT5(memory, searchPath, zone);
        REQUIRE(loader->CreateAsset("mod", context).HasBeenSuccessful());

        CHECK(GetLocalizedValue(zone, "MOD_ENABLED_CAPS") == "ENABLED"s);
        CHECK(GetLocalizedValue(zone, "MOD_DISABLED_CAPS") == "DISABLED"s);
        CHECK(GetLocalizedValue(zone, "ENABLED_CAPS") == nullptr);
    }

    TEST_CASE("LoaderLocalizeT5: Uses the last value of every reference like the Mod Tools linker", "[t5][localize][assetloader]")
    {
        const ConfigurationGuard configuration(true, true);

        MockSearchPath searchPath;
        searchPath.AddFileData("localizedstrings/mod.str", LANGUAGES_FILE);

        Zone zone("MockZone", 0, GameId::T5, GamePlatform::PC);
        zone.m_language = GameLanguage::LANGUAGE_ENGLISH;

        MemoryManager memory;
        AssetCreatorCollection creatorCollection(zone);
        IgnoredAssetLookup ignoredAssetLookup;
        AssetCreationContext context(zone, &creatorCollection, &ignoredAssetLookup);

        const auto loader = localize::CreateLoaderT5(memory, searchPath, zone);
        REQUIRE(loader->CreateAsset("mod", context).HasBeenSuccessful());

        // Like linker_pc, which takes the last value whatever language it is given for, even in an English build
        CHECK(GetLocalizedValue(zone, "MOD_TYPO") == "typo"s);
        CHECK(GetLocalizedValue(zone, "MOD_FRENCH_ONLY") == "french"s);
        CHECK(GetLocalizedValue(zone, "MOD_ENGLISH_THEN_GERMAN") == "german"s);
        CHECK(GetLocalizedValue(zone, "MOD_GERMAN_THEN_ENGLISH") == "english"s);
        CHECK(GetLocalizedValue(zone, "MOD_ENGLISH_TWICE") == "second"s);
        CHECK(GetLocalizedValue(zone, "MOD_NO_VALUE") == nullptr);
        CHECK(GetLocalizedValue(zone, "MOD_AFTER_NO_VALUE") == "after"s);
    }

    TEST_CASE("LoaderLocalizeT5: Uses only values of the language of the zone by default", "[t5][localize][assetloader]")
    {
        const ConfigurationGuard configuration(false);

        MockSearchPath searchPath;
        searchPath.AddFileData("localizedstrings/mod.str",
                               "REFERENCE TYPO\n"
                               "LANG_ENGLIHS \"typo\"\n"
                               "\n"
                               "REFERENCE FRENCH_ONLY\n"
                               "LANG_FRENCH \"french\"\n"
                               "\n"
                               "REFERENCE ENGLISH_THEN_GERMAN\n"
                               "LANG_ENGLISH \"english\"\n"
                               "LANG_GERMAN \"german\"\n"
                               "\n"
                               "ENDMARKER\n");

        Zone zone("MockZone", 0, GameId::T5, GamePlatform::PC);
        zone.m_language = GameLanguage::LANGUAGE_ENGLISH;

        MemoryManager memory;
        AssetCreatorCollection creatorCollection(zone);
        IgnoredAssetLookup ignoredAssetLookup;
        AssetCreationContext context(zone, &creatorCollection, &ignoredAssetLookup);

        const auto loader = localize::CreateLoaderT5(memory, searchPath, zone);
        REQUIRE(loader->CreateAsset("mod", context).HasBeenSuccessful());

        CHECK(GetLocalizedValue(zone, "TYPO") == nullptr);
        CHECK(GetLocalizedValue(zone, "FRENCH_ONLY") == nullptr);
        CHECK(GetLocalizedValue(zone, "ENGLISH_THEN_GERMAN") == "english"s);
    }

    // Links LOCALIZE_FILE as "mod" and returns how many warnings finalizing the zone reports for the references
    size_t WarningsForReferences(const bool prefixKeys, const std::vector<std::string>& references)
    {
        const ConfigurationGuard configuration(prefixKeys);

        MockSearchPath searchPath;
        searchPath.AddFileData("localizedstrings/mod.str", LOCALIZE_FILE);

        Zone zone("MockZone", 0, GameId::T5, GamePlatform::PC);
        zone.m_language = GameLanguage::LANGUAGE_ENGLISH;

        MemoryManager memory;
        AssetCreatorCollection creatorCollection(zone);
        IgnoredAssetLookup ignoredAssetLookup;
        AssetCreationContext context(zone, &creatorCollection, &ignoredAssetLookup);

        auto& referenceState = context.GetZoneAssetCreationState<LocalizeReferenceZoneState>();
        for (const auto& reference : references)
            referenceState.AddReference(reference, "ui/test.menu:1");

        const auto loader = localize::CreateLoaderT5(memory, searchPath, zone);
        REQUIRE(loader->CreateAsset("mod", context).HasBeenSuccessful());

        const size_t before = con::_warningCount;
        loader->FinalizeZone(context);
        return con::_warningCount - before;
    }

    TEST_CASE("LoaderLocalizeT5: Warns about references that only exist with the prefix of the Mod Tools linker", "[t5][localize][assetloader]")
    {
        // Menus of Mod Tools mods refer to "ENABLED_CAPS" in mod.str as "@MOD_ENABLED_CAPS", one warning for the file
        CHECK(WarningsForReferences(false, {"MOD_ENABLED_CAPS", "mod_disabled_caps"}) == 1u);

        // Keys are prefixed, so the references are found
        CHECK(WarningsForReferences(true, {"MOD_ENABLED_CAPS", "MOD_DISABLED_CAPS"}) == 0u);

        // References of the keys as they are written and of keys that the file does not have
        CHECK(WarningsForReferences(false, {"ENABLED_CAPS", "MOD_UNKNOWN", "MENU_ENABLED_CAPS"}) == 0u);
    }
} // namespace
