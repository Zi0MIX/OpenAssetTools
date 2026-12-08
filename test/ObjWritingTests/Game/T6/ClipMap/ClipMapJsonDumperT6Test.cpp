#include "Game/T6/ClipMap/ClipMapJsonDumperT6.h"

#include "Game/T6/CommonT6.h"
#include "Game/T6/GameT6.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"
#include "Utils/MemoryManager.h"

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>
#include <string>

using namespace T6;
using namespace std::literals;

namespace
{
    void SetVec3(vec3_t& v, const float x, const float y, const float z)
    {
        v.x = x;
        v.y = y;
        v.z = z;
    }

    clipMap_t* GivenEmptyClipMap(const std::string& name, MemoryManager& memory)
    {
        auto* clipMap = memory.Alloc<clipMap_t>();
        clipMap->name = memory.Dup(name.c_str());
        clipMap->pInfo = &clipMap->info;

        return clipMap;
    }

    void GivenSubModels(clipMap_t& clipMap, MemoryManager& memory)
    {
        clipMap.numSubModels = 2;
        clipMap.cmodels = memory.Alloc<cmodel_t>(clipMap.numSubModels);

        // *0 is the world
        auto& world = clipMap.cmodels[0];
        SetVec3(world.mins, -1024.0f, -2048.0f, -256.0f);
        SetVec3(world.maxs, 1024.0f, 2048.0f, 512.0f);
        world.radius = 2304.5f;
        world.info = &clipMap.info;

        // *1 is the first brush model, e.g. a trigger volume
        auto& trigger = clipMap.cmodels[1];
        SetVec3(trigger.mins, -500.0f, -250.0f, 0.0f);
        SetVec3(trigger.maxs, 500.0f, 250.0f, 128.0f);
        trigger.radius = 573.25f;
        trigger.info = &clipMap.info;
    }

    std::string DumpClipMap(clipMap_t* clipMap)
    {
        Zone zone("MockZone", 0, GameId::T6, GamePlatform::PC);
        zone.m_pools.AddAsset(std::make_unique<XAssetInfo<clipMap_t>>(ASSET_TYPE_CLIPMAP_PVS, clipMap->name, clipMap));

        MockSearchPath mockObjPath;
        MockOutputPath mockOutput;
        AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

        clip_map::JsonDumperT6<AssetClipMapPvs> dumper;
        dumper.Dump(context);

        const auto* file = mockOutput.GetMockedFile(clipMap->name + ".clipmap.json"s);
        REQUIRE(file);

        return file->AsString();
    }

    nlohmann::json DumpClipMapJson(clipMap_t* clipMap)
    {
        return nlohmann::json::parse(DumpClipMap(clipMap));
    }

    TEST_CASE("ClipMapJsonDumperT6: Writes asset header", "[t6][clipmap][assetdumper]")
    {
        MemoryManager memory;
        auto* clipMap = GivenEmptyClipMap("maps/mp/mp_test.d3dbsp", memory);

        const auto result = DumpClipMapJson(clipMap);

        REQUIRE(result.at("_game") == "t6");
        REQUIRE(result.at("_type") == "clipmap");
        REQUIRE(result.at("_version") == 1);
        REQUIRE(result.at("name") == "maps/mp/mp_test.d3dbsp");
    }

    TEST_CASE("ClipMapJsonDumperT6: Dumps brush model bounds", "[t6][clipmap][assetdumper]")
    {
        MemoryManager memory;
        auto* clipMap = GivenEmptyClipMap("maps/mp/mp_test.d3dbsp", memory);
        GivenSubModels(*clipMap, memory);

        const auto result = DumpClipMapJson(clipMap);

        const auto expected = nlohmann::json::parse(R"JSON(
[
    {
        "index": 0,
        "name": "*0",
        "mins": [-1024.0, -2048.0, -256.0],
        "maxs": [1024.0, 2048.0, 512.0],
        "radius": 2304.5
    },
    {
        "index": 1,
        "name": "*1",
        "mins": [-500.0, -250.0, 0.0],
        "maxs": [500.0, 250.0, 128.0],
        "radius": 573.25
    }
]
)JSON");

        REQUIRE(result.at("submodels").dump(4) == expected.dump(4));
    }
} // namespace
