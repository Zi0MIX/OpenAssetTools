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
    TEST_CASE("ClipMapJsonDumperT6: Dumps planes and materials", "[t6][clipmap][assetdumper]")
    {
        MemoryManager memory;
        auto* clipMap = GivenEmptyClipMap("maps/mp/mp_test.d3dbsp", memory);
        auto& info = clipMap->info;

        info.planeCount = 2;
        info.planes = memory.Alloc<cplane_s>(2);
        SetVec3(info.planes[0].normal, 1.0f, 0.0f, 0.0f);
        info.planes[0].dist = 64.0f;
        info.planes[0].type = 0;
        info.planes[0].signbits = 0;
        SetVec3(info.planes[1].normal, 0.0f, -0.5f, 0.75f);
        info.planes[1].dist = -12.5f;
        info.planes[1].type = 3;
        info.planes[1].signbits = 2;

        info.numMaterials = 2;
        info.materials = memory.Alloc<ClipMaterial>(2);
        info.materials[0].name = "wc/concrete_wall";
        info.materials[0].surfaceFlags = 0x00D00000;
        info.materials[0].contentFlags = 1;
        info.materials[1].name = "clip_player";
        info.materials[1].surfaceFlags = 0x80;
        info.materials[1].contentFlags = 0x10000;

        const auto result = DumpClipMapJson(clipMap);

        const auto expectedPlanes = nlohmann::json::parse(R"JSON(
[
    { "normal": [1.0, 0.0, 0.0], "dist": 64.0, "type": 0, "signbits": 0 },
    { "normal": [0.0, -0.5, 0.75], "dist": -12.5, "type": 3, "signbits": 2 }
]
)JSON");
        const auto expectedMaterials = nlohmann::json::parse(R"JSON(
[
    { "name": "wc/concrete_wall", "surfaceFlags": 13631488, "contentFlags": 1 },
    { "name": "clip_player", "surfaceFlags": 128, "contentFlags": 65536 }
]
)JSON");

        REQUIRE(result.at("planes").dump(4) == expectedPlanes.dump(4));
        REQUIRE(result.at("materials").dump(4) == expectedMaterials.dump(4));
    }

    TEST_CASE("ClipMapJsonDumperT6: Dumps brushes with their sides", "[t6][clipmap][assetdumper]")
    {
        MemoryManager memory;
        auto* clipMap = GivenEmptyClipMap("maps/mp/mp_test.d3dbsp", memory);
        auto& info = clipMap->info;

        info.planeCount = 2;
        info.planes = memory.Alloc<cplane_s>(2);
        SetVec3(info.planes[0].normal, 0.0f, 0.0f, 1.0f);
        info.planes[0].dist = 8.0f;
        SetVec3(info.planes[1].normal, 0.5f, 0.5f, 0.0f);
        info.planes[1].dist = 16.0f;

        info.numBrushSides = 2;
        info.brushsides = memory.Alloc<cbrushside_t>(2);
        info.brushsides[0].plane = &info.planes[1];
        info.brushsides[0].cflags = 1;
        info.brushsides[0].sflags = 0x00100000;
        info.brushsides[1].plane = &info.planes[0];
        info.brushsides[1].cflags = 0x10000;
        info.brushsides[1].sflags = 0;

        info.numBrushes = 2;
        info.brushes = memory.Alloc<cbrush_array_t>(2);

        auto& brush0 = info.brushes[0];
        SetVec3(brush0.mins, -16.0f, -16.0f, 0.0f);
        SetVec3(brush0.maxs, 16.0f, 16.0f, 8.0f);
        brush0.contents = 1;
        brush0.numsides = 1;
        brush0.sides = &info.brushsides[0];
        for (auto side = 0; side < 2; side++)
        {
            for (auto axis = 0; axis < 3; axis++)
            {
                brush0.axial_cflags[side][axis] = 1;
                brush0.axial_sflags[side][axis] = side * 3 + axis;
            }
        }
        brush0.numverts = 2;
        brush0.verts = memory.Alloc<vec3_t>(2);
        SetVec3(brush0.verts[0], -16.0f, -16.0f, 0.0f);
        SetVec3(brush0.verts[1], 16.0f, 16.0f, 8.0f);

        auto& brush1 = info.brushes[1];
        SetVec3(brush1.mins, 0.0f, 0.0f, 0.0f);
        SetVec3(brush1.maxs, 8.0f, 8.0f, 8.0f);
        brush1.contents = 0x10000;
        brush1.numsides = 1;
        brush1.sides = &info.brushsides[1];

        const auto result = DumpClipMapJson(clipMap);

        const auto expected = nlohmann::json::parse(R"JSON(
[
    {
        "mins": [-16.0, -16.0, 0.0],
        "maxs": [16.0, 16.0, 8.0],
        "contents": 1,
        "axialCflags": [[1, 1, 1], [1, 1, 1]],
        "axialSflags": [[0, 1, 2], [3, 4, 5]],
        "sides": [
            { "plane": 1, "normal": [0.5, 0.5, 0.0], "dist": 16.0, "cflags": 1, "sflags": 1048576 }
        ],
        "verts": [[-16.0, -16.0, 0.0], [16.0, 16.0, 8.0]]
    },
    {
        "mins": [0.0, 0.0, 0.0],
        "maxs": [8.0, 8.0, 8.0],
        "contents": 65536,
        "axialCflags": [[0, 0, 0], [0, 0, 0]],
        "axialSflags": [[0, 0, 0], [0, 0, 0]],
        "sides": [
            { "plane": 0, "normal": [0.0, 0.0, 1.0], "dist": 8.0, "cflags": 65536, "sflags": 0 }
        ],
        "verts": []
    }
]
)JSON");

        REQUIRE(result.at("brushes").dump(4) == expected.dump(4));
    }

    TEST_CASE("ClipMapJsonDumperT6: Reads collision data from the inline info like the game", "[t6][clipmap][assetdumper]")
    {
        MemoryManager memory;
        auto* clipMap = GivenEmptyClipMap("maps/mp/mp_test.d3dbsp", memory);

        clipMap->info.numMaterials = 1;
        clipMap->info.materials = memory.Alloc<ClipMaterial>(1);
        clipMap->info.materials[0].name = "inline_material";

        // The game repoints pInfo to the inline info on load (Load_ClipInfoFixup), so whatever it holds in the zone is not used
        auto* otherInfo = memory.Alloc<ClipInfo>();
        otherInfo->numMaterials = 1;
        otherInfo->materials = memory.Alloc<ClipMaterial>(1);
        otherInfo->materials[0].name = "other_material";
        clipMap->pInfo = otherInfo;

        const auto result = DumpClipMapJson(clipMap);

        REQUIRE(result.at("materials").size() == 1);
        REQUIRE(result.at("materials").at(0).at("name") == "inline_material");
    }
} // namespace
