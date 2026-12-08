#include "Game/T6/ClipMap/ClipMapJsonDumperT6.h"

#include "Game/T6/CommonT6.h"
#include "Game/T6/GameT6.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"
#include "Utils/MemoryManager.h"

#include <catch2/catch_test_macros.hpp>
#include <cstring>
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
        "radius": 2304.5,
        "leaf": {
            "firstCollAabbIndex": 0,
            "collAabbCount": 0,
            "brushContents": 0,
            "terrainContents": 0,
            "mins": [0.0, 0.0, 0.0],
            "maxs": [0.0, 0.0, 0.0],
            "leafBrushNode": 0,
            "cluster": 0
        }
    },
    {
        "index": 1,
        "name": "*1",
        "mins": [-500.0, -250.0, 0.0],
        "maxs": [500.0, 250.0, 128.0],
        "radius": 573.25,
        "leaf": {
            "firstCollAabbIndex": 0,
            "collAabbCount": 0,
            "brushContents": 0,
            "terrainContents": 0,
            "mins": [0.0, 0.0, 0.0],
            "maxs": [0.0, 0.0, 0.0],
            "leafBrushNode": 0,
            "cluster": 0
        }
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

    TEST_CASE("ClipMapJsonDumperT6: Dumps static models", "[t6][clipmap][assetdumper]")
    {
        MemoryManager memory;
        auto* clipMap = GivenEmptyClipMap("maps/mp/mp_test.d3dbsp", memory);

        auto* xmodel = memory.Alloc<XModel>();
        xmodel->name = ",p6_crate_wood";

        clipMap->numStaticModels = 1;
        clipMap->staticModelList = memory.Alloc<cStaticModel_s>(1);
        auto& staticModel = clipMap->staticModelList[0];
        staticModel.xmodel = xmodel;
        staticModel.contents = 1;
        SetVec3(staticModel.origin, 100.0f, 200.0f, 8.0f);
        // Rotated 90 degrees around z and scaled by 2: the game stores the axis divided by the scale
        SetVec3(staticModel.invScaledAxis[0], 0.0f, 0.5f, 0.0f);
        SetVec3(staticModel.invScaledAxis[1], -0.5f, 0.0f, 0.0f);
        SetVec3(staticModel.invScaledAxis[2], 0.0f, 0.0f, 0.5f);
        SetVec3(staticModel.absmin, 80.0f, 180.0f, 8.0f);
        SetVec3(staticModel.absmax, 120.0f, 220.0f, 48.0f);

        const auto result = DumpClipMapJson(clipMap);

        const auto expected = nlohmann::json::parse(R"JSON(
[
    {
        "model": "p6_crate_wood",
        "contents": 1,
        "origin": [100.0, 200.0, 8.0],
        "invScaledAxis": [[0.0, 0.5, 0.0], [-0.5, 0.0, 0.0], [0.0, 0.0, 0.5]],
        "scale": 2.0,
        "axis": [[0.0, 1.0, 0.0], [-1.0, 0.0, 0.0], [0.0, 0.0, 1.0]],
        "absmin": [80.0, 180.0, 8.0],
        "absmax": [120.0, 220.0, 48.0]
    }
]
)JSON");

        REQUIRE(result.at("staticModels").dump(4) == expected.dump(4));
    }

    TEST_CASE("ClipMapJsonDumperT6: Dumps triangle collision with walkable edges", "[t6][clipmap][assetdumper]")
    {
        MemoryManager memory;
        auto* clipMap = GivenEmptyClipMap("maps/mp/mp_test.d3dbsp", memory);

        clipMap->vertCount = 4;
        clipMap->verts = memory.Alloc<vec3_t>(4);
        SetVec3(clipMap->verts[0], 0.0f, 0.0f, 0.0f);
        SetVec3(clipMap->verts[1], 64.0f, 0.0f, 0.0f);
        SetVec3(clipMap->verts[2], 64.0f, 64.0f, 4.0f);
        SetVec3(clipMap->verts[3], 0.0f, 64.0f, 4.0f);

        clipMap->triCount = 3;
        clipMap->triIndices = reinterpret_cast<uint16_t(*)[3]>(memory.Alloc<uint16_t>(3 * 3));
        const uint16_t indices[3][3]{
            {0, 1, 2},
            {0, 2, 3},
            {3, 2, 1},
        };
        std::memcpy(clipMap->triIndices, indices, sizeof(indices));

        // One bit per edge, edge e of triangle t is bit 3 * t + e; padded to 4 bytes
        // Walkable edges here: tri 0 edge 0 (bit 0), tri 1 edge 1 (bit 4), tri 2 edge 2 (bit 8)
        clipMap->triEdgeIsWalkable = memory.Alloc<char>(4);
        clipMap->triEdgeIsWalkable[0] = 0x11;
        clipMap->triEdgeIsWalkable[1] = 0x01;

        const auto result = DumpClipMapJson(clipMap);

        REQUIRE(result.at("verts").dump() == "[[0.0,0.0,0.0],[64.0,0.0,0.0],[64.0,64.0,4.0],[0.0,64.0,4.0]]");
        REQUIRE(result.at("triIndices").dump() == "[[0,1,2],[0,2,3],[3,2,1]]");
        REQUIRE(result.at("triEdgeWalkable").dump() == "[[1,0,0],[0,1,0],[0,0,1]]");
    }

    TEST_CASE("ClipMapJsonDumperT6: Dumps collision partitions and aabb trees", "[t6][clipmap][assetdumper]")
    {
        MemoryManager memory;
        auto* clipMap = GivenEmptyClipMap("maps/mp/mp_test.d3dbsp", memory);

        clipMap->info.nuinds = 3;
        clipMap->info.uinds = memory.Alloc<uint16_t>(3);
        clipMap->info.uinds[0] = 3;
        clipMap->info.uinds[1] = 1;
        clipMap->info.uinds[2] = 2;

        clipMap->partitionCount = 1;
        clipMap->partitions = memory.Alloc<CollisionPartition>(1);
        clipMap->partitions[0].triCount = 2;
        clipMap->partitions[0].firstTri = 5;
        clipMap->partitions[0].nuinds = 3;
        clipMap->partitions[0].fuind = 0;

        clipMap->aabbTreeCount = 2;
        clipMap->aabbTrees = memory.Alloc<CollisionAabbTree>(2);
        auto& parent = clipMap->aabbTrees[0];
        SetVec3(parent.origin, 0.0f, 0.0f, 16.0f);
        SetVec3(parent.halfSize, 64.0f, 64.0f, 16.0f);
        parent.materialIndex = 0;
        parent.childCount = 1;
        parent.u.firstChildIndex = 1;
        auto& leaf = clipMap->aabbTrees[1];
        SetVec3(leaf.origin, 8.0f, 8.0f, 16.0f);
        SetVec3(leaf.halfSize, 8.0f, 8.0f, 4.0f);
        leaf.materialIndex = 2;
        leaf.childCount = 0;
        leaf.u.partitionIndex = 0;

        const auto result = DumpClipMapJson(clipMap);

        const auto expectedPartitions = nlohmann::json::parse(R"JSON(
[
    { "triCount": 2, "firstTri": 5, "nuinds": 3, "fuind": 0 }
]
)JSON");
        const auto expectedAabbTrees = nlohmann::json::parse(R"JSON(
[
    { "origin": [0.0, 0.0, 16.0], "halfSize": [64.0, 64.0, 16.0], "materialIndex": 0, "childCount": 1, "firstChildIndex": 1 },
    { "origin": [8.0, 8.0, 16.0], "halfSize": [8.0, 8.0, 4.0], "materialIndex": 2, "childCount": 0, "partitionIndex": 0 }
]
)JSON");

        REQUIRE(result.at("uinds").dump() == "[3,1,2]");
        REQUIRE(result.at("partitions").dump(4) == expectedPartitions.dump(4));
        REQUIRE(result.at("aabbTrees").dump(4) == expectedAabbTrees.dump(4));
    }

    void SetLeaf(cLeaf_s& leaf, const int leafBrushNode, const int brushContents)
    {
        leaf.firstCollAabbIndex = 3;
        leaf.collAabbCount = 2;
        leaf.brushContents = brushContents;
        leaf.terrainContents = 0;
        SetVec3(leaf.mins, -8.0f, -8.0f, 0.0f);
        SetVec3(leaf.maxs, 8.0f, 8.0f, 16.0f);
        leaf.leafBrushNode = leafBrushNode;
        leaf.cluster = 7;
    }

    constexpr auto EXPECTED_LEAF = R"JSON(
{
    "firstCollAabbIndex": 3,
    "collAabbCount": 2,
    "brushContents": 1,
    "terrainContents": 0,
    "mins": [-8.0, -8.0, 0.0],
    "maxs": [8.0, 8.0, 16.0],
    "leafBrushNode": 1,
    "cluster": 7
}
)JSON";

    TEST_CASE("ClipMapJsonDumperT6: Dumps the leaf of each brush model", "[t6][clipmap][assetdumper]")
    {
        MemoryManager memory;
        auto* clipMap = GivenEmptyClipMap("maps/mp/mp_test.d3dbsp", memory);
        GivenSubModels(*clipMap, memory);
        SetLeaf(clipMap->cmodels[1].leaf, 1, 1);

        const auto result = DumpClipMapJson(clipMap);

        REQUIRE(result.at("submodels").at(1).at("leaf").dump(4) == nlohmann::json::parse(EXPECTED_LEAF).dump(4));
    }

    TEST_CASE("ClipMapJsonDumperT6: Dumps the bsp nodes and leafs", "[t6][clipmap][assetdumper]")
    {
        MemoryManager memory;
        auto* clipMap = GivenEmptyClipMap("maps/mp/mp_test.d3dbsp", memory);
        auto& info = clipMap->info;

        info.planeCount = 2;
        info.planes = memory.Alloc<cplane_s>(2);

        clipMap->numNodes = 1;
        clipMap->nodes = memory.Alloc<cNode_t>(1);
        clipMap->nodes[0].plane = &info.planes[1];
        clipMap->nodes[0].children[0] = -1;
        clipMap->nodes[0].children[1] = -2;

        clipMap->numLeafs = 1;
        clipMap->leafs = memory.Alloc<cLeaf_s>(1);
        SetLeaf(clipMap->leafs[0], 1, 1);

        const auto result = DumpClipMapJson(clipMap);

        REQUIRE(result.at("nodes").dump() == R"([{"children":[-1,-2],"plane":1}])");
        REQUIRE(result.at("leafs").dump(4) == nlohmann::json::array({nlohmann::json::parse(EXPECTED_LEAF)}).dump(4));
    }

    TEST_CASE("ClipMapJsonDumperT6: Dumps leaf brushes and leaf brush nodes", "[t6][clipmap][assetdumper]")
    {
        MemoryManager memory;
        auto* clipMap = GivenEmptyClipMap("maps/mp/mp_test.d3dbsp", memory);
        auto& info = clipMap->info;

        info.numLeafBrushes = 3;
        info.leafbrushes = memory.Alloc<LeafBrush>(3);
        info.leafbrushes[0] = 4;
        info.leafbrushes[1] = 9;
        info.leafbrushes[2] = 2;

        info.leafbrushNodesCount = 2;
        info.leafbrushNodes = memory.Alloc<cLeafBrushNode_s>(2);
        auto& splitNode = info.leafbrushNodes[0];
        splitNode.axis = 2;
        splitNode.leafBrushCount = 0;
        splitNode.contents = 0x10001;
        splitNode.data.children.dist = 32.0f;
        splitNode.data.children.range = 4.5f;
        splitNode.data.children.childOffset[0] = 1;
        splitNode.data.children.childOffset[1] = 2;

        auto& leafNode = info.leafbrushNodes[1];
        leafNode.axis = 0;
        leafNode.leafBrushCount = 2;
        leafNode.contents = 1;
        leafNode.data.leaf.brushes = &info.leafbrushes[1];

        const auto result = DumpClipMapJson(clipMap);

        const auto expected = nlohmann::json::parse(R"JSON(
[
    { "axis": 2, "leafBrushCount": 0, "contents": 65537, "dist": 32.0, "range": 4.5, "childOffset": [1, 2] },
    { "axis": 0, "leafBrushCount": 2, "contents": 1, "firstLeafBrush": 1, "brushes": [9, 2] }
]
)JSON");

        REQUIRE(result.at("leafBrushes").dump() == "[4,9,2]");
        REQUIRE(result.at("leafBrushNodes").dump(4) == expected.dump(4));
    }

    TEST_CASE("ClipMapJsonDumperT6: Derives static model scale and axis with the same rounding on every platform", "[t6][clipmap][assetdumper]")
    {
        MemoryManager memory;
        auto* clipMap = GivenEmptyClipMap("maps/mp/mp_test.d3dbsp", memory);

        auto* xmodel = memory.Alloc<XModel>();
        xmodel->name = "p6_debris_rubble";

        // A rotated and scaled static model from mp_raid.
        // Computing in float gives a different last bit on MSVC (SSE) and 32 bit gcc (x87),
        // so the result must be the correctly rounded value of the exact computation.
        clipMap->numStaticModels = 1;
        clipMap->staticModelList = memory.Alloc<cStaticModel_s>(1);
        auto& staticModel = clipMap->staticModelList[0];
        staticModel.xmodel = xmodel;
        SetVec3(staticModel.invScaledAxis[0], -0.715224504f, -1.58358145f, 0.108580589f);
        SetVec3(staticModel.invScaledAxis[1], 1.58574367f, -0.718121648f, -0.0280091856f);
        SetVec3(staticModel.invScaledAxis[2], 0.0702637509f, 0.0873914361f, 1.73738062f);

        const auto result = DumpClipMapJson(clipMap);
        const auto& jStaticModel = result.at("staticModels").at(0);

        REQUIRE(jStaticModel.at("scale").get<float>() == 0.574383974f);

        const float expectedAxis[3][3]{
            {-0.410813481f, -0.909583807f, 0.0623669475f },
            {0.910825729f,  -0.412477553f, -0.0160880275f},
            {0.040358372f,  0.0501962379f, 0.997923553f  },
        };
        for (auto row = 0u; row < 3u; row++)
        {
            for (auto column = 0u; column < 3u; column++)
                REQUIRE(jStaticModel.at("axis").at(row).at(column).get<float>() == expectedAxis[row][column]);
        }
    }
} // namespace
