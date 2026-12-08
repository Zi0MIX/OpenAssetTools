#include "Game/T5/Localize/LoaderLocalizeT5.h"

#include "Game/T5/GameT5.h"
#include "ObjLoading.h"
#include "SearchPath/MockSearchPath.h"
#include "Utils/MemoryManager.h"

#include <catch2/catch_test_macros.hpp>
#include <string>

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
        explicit ConfigurationGuard(const bool prefixKeys)
            : m_previous(ObjLoading::Configuration.LocalizePrefixKeys)
        {
            ObjLoading::Configuration.LocalizePrefixKeys = prefixKeys;
        }

        ~ConfigurationGuard()
        {
            ObjLoading::Configuration.LocalizePrefixKeys = m_previous;
        }

        ConfigurationGuard(const ConfigurationGuard& other) = delete;
        ConfigurationGuard(ConfigurationGuard&& other) noexcept = delete;
        ConfigurationGuard& operator=(const ConfigurationGuard& other) = delete;
        ConfigurationGuard& operator=(ConfigurationGuard&& other) noexcept = delete;

    private:
        bool m_previous;
    };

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
} // namespace
