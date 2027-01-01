#include "Game/T4/ClipMap/ClipMapJsonDumperT4.h"

#include "Game/T4/CommonT4.h"
#include "Game/T4/GameT4.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"
#include "Utils/MemoryManager.h"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <initializer_list>
#include <nlohmann/json.hpp>
#include <string>

using namespace T4;
using namespace std::literals;

namespace
{
    constexpr auto MAP_NAME = "maps/nazi_zombie_test.d3dbsp";

    void SetVec3(float (&v)[3], const float x, const float y, const float z)
    {
        v[0] = x;
        v[1] = y;
        v[2] = z;
    }

    struct ClipMapFixture
    {
        ClipMapFixture()
            : clipMap(memory.Alloc<clipMap_t>())
        {
            clipMap->name = MAP_NAME;
        }

        template<typename AssetType = AssetClipMapPvs> nlohmann::json Dump()
        {
            Zone zone("MockZone", 0, GameId::T4, GamePlatform::PC);
            zone.m_pools.AddAsset(std::make_unique<XAssetInfo<clipMap_t>>(AssetType::EnumEntry, MAP_NAME, clipMap));

            MockSearchPath mockObjPath;
            MockOutputPath mockOutput;
            AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

            clip_map::JsonDumperT4<AssetType> dumper;
            dumper.Dump(context);

            const auto* file = mockOutput.GetMockedFile(MAP_NAME + ".clipmap.json"s);
            REQUIRE(file);

            return nlohmann::json::parse(file->AsString());
        }

        void GivenMaterials()
        {
            clipMap->numMaterials = 2;
            clipMap->materials = memory.Alloc<dmaterial_t>(2);
            std::strcpy(clipMap->materials[0].material, "concrete_wall");
            clipMap->materials[0].surfaceFlags = 0x00100000;
            clipMap->materials[0].contentFlags = 1;
            // Uses the whole array, so there is no terminator
            std::memset(clipMap->materials[1].material, 'a', sizeof(clipMap->materials[1].material));
            clipMap->materials[1].surfaceFlags = 0x80;
            clipMap->materials[1].contentFlags = 0x10000;
        }

        MemoryManager memory;
        clipMap_t* clipMap;
    };

    TEST_CASE("ClipMapJsonDumperT4: Writes asset header for both clipmap types", "[t4][clipmap][assetdumper]")
    {
        ClipMapFixture fixture;

        for (const auto& result : {fixture.Dump<AssetClipMap>(), fixture.Dump<AssetClipMapPvs>()})
        {
            REQUIRE(result.at("_game") == "t4");
            REQUIRE(result.at("_type") == "clipmap");
            REQUIRE(result.at("_version") == 1);
            REQUIRE(result.at("name") == MAP_NAME);
            REQUIRE(result.at("brushes") == nlohmann::json::array());
        }
    }

    TEST_CASE("ClipMapJsonDumperT4: Dumps materials", "[t4][clipmap][assetdumper]")
    {
        ClipMapFixture fixture;
        fixture.GivenMaterials();

        const auto result = fixture.Dump();

        REQUIRE(result.at("materials").size() == 2);
        REQUIRE(result.at("materials").at(0).dump() == R"({"contentFlags":1,"name":"concrete_wall","surfaceFlags":1048576})");
        REQUIRE(result.at("materials").at(1).at("name") == std::string(64, 'a'));
    }

    TEST_CASE("ClipMapJsonDumperT4: Takes the flags of brush sides from their materials", "[t4][clipmap][assetdumper]")
    {
        ClipMapFixture fixture;
        fixture.GivenMaterials();
        auto& clipMap = *fixture.clipMap;
        auto& memory = fixture.memory;

        clipMap.planeCount = 2;
        clipMap.planes = memory.Alloc<cplane_s>(2);
        SetVec3(clipMap.planes[1].normal, 0.5f, 0.5f, 0.0f);
        clipMap.planes[1].dist = 16.0f;
        clipMap.planes[1].type = 3;

        clipMap.numBrushSides = 1;
        clipMap.brushsides = memory.Alloc<cbrushside_t>(1);
        clipMap.brushsides[0].plane = &clipMap.planes[1];
        clipMap.brushsides[0].materialNum = 1;

        clipMap.numBrushes = 1;
        clipMap.brushes = memory.Alloc<cbrush_array_t>(1);
        auto& brush = clipMap.brushes[0];
        SetVec3(brush.mins, -16.0f, -16.0f, 0.0f);
        SetVec3(brush.maxs, 16.0f, 16.0f, 8.0f);
        brush.contents = 0x10001;
        brush.numsides = 1;
        brush.sides = clipMap.brushsides;
        // The last one does not exist
        const int16_t axialMaterials[2][3]{
            {0, 1, 0},
            {1, 0, 7},
        };
        std::memcpy(brush.axialMaterialNum, axialMaterials, sizeof(axialMaterials));
        brush.numverts = 1;
        brush.verts = memory.Alloc<vec3_t>(1);
        brush.verts[0] = {-16.0f, 16.0f, 8.0f};

        const auto result = fixture.Dump();

        const auto expected = nlohmann::json::parse(R"JSON(
[
    {
        "mins": [-16.0, -16.0, 0.0],
        "maxs": [16.0, 16.0, 8.0],
        "contents": 65537,
        "axialMaterials": [[0, 1, 0], [1, 0, 7]],
        "axialCflags": [[1, 65536, 1], [65536, 1, null]],
        "axialSflags": [[1048576, 128, 1048576], [128, 1048576, null]],
        "sides": [
            { "plane": 1, "normal": [0.5, 0.5, 0.0], "dist": 16.0, "material": 1, "cflags": 65536, "sflags": 128 }
        ],
        "verts": [[-16.0, 16.0, 8.0]]
    }
]
)JSON");

        REQUIRE(result.at("planes").at(1).dump() == R"({"dist":16.0,"normal":[0.5,0.5,0.0],"signbits":0,"type":3})");
        REQUIRE(result.at("brushes").dump(4) == expected.dump(4));
    }

    TEST_CASE("ClipMapJsonDumperT4: Dumps static models", "[t4][clipmap][assetdumper]")
    {
        ClipMapFixture fixture;
        auto& clipMap = *fixture.clipMap;

        auto* models = fixture.memory.Alloc<XModel>(2);
        models[0].name = "static_crate";
        models[0].contents = 0x281;
        // A reference to a model in another zone holds no data
        models[1].name = ",static_barrel";

        clipMap.numStaticModels = 2;
        clipMap.staticModelList = fixture.memory.Alloc<cStaticModel_s>(2);
        auto& staticModel = clipMap.staticModelList[0];
        staticModel.xmodel = &models[0];
        SetVec3(staticModel.origin, 100.0f, 200.0f, 8.0f);
        // Rotated 90 degrees around z and scaled by 2: the game stores the axis divided by the scale
        SetVec3(staticModel.invScaledAxis[0], 0.0f, 0.5f, 0.0f);
        SetVec3(staticModel.invScaledAxis[1], -0.5f, 0.0f, 0.0f);
        SetVec3(staticModel.invScaledAxis[2], 0.0f, 0.0f, 0.5f);
        SetVec3(staticModel.absmin, 80.0f, 180.0f, 8.0f);
        SetVec3(staticModel.absmax, 120.0f, 220.0f, 48.0f);
        clipMap.staticModelList[1].xmodel = &models[1];

        const auto result = fixture.Dump();

        const auto expected = nlohmann::json::parse(R"JSON(
{
    "model": "static_crate",
    "contents": 641,
    "origin": [100.0, 200.0, 8.0],
    "invScaledAxis": [[0.0, 0.5, 0.0], [-0.5, 0.0, 0.0], [0.0, 0.0, 0.5]],
    "scale": 2.0,
    "axis": [[0.0, 1.0, 0.0], [-1.0, 0.0, 0.0], [0.0, 0.0, 1.0]],
    "absmin": [80.0, 180.0, 8.0],
    "absmax": [120.0, 220.0, 48.0]
}
)JSON");

        REQUIRE(result.at("staticModels").at(0).dump(4) == expected.dump(4));
        REQUIRE(result.at("staticModels").at(1).at("model") == "static_barrel");
        REQUIRE_FALSE(result.at("staticModels").at(1).contains("contents"));
    }

    TEST_CASE("ClipMapJsonDumperT4: Dumps terrain triangles with partitions and aabb trees", "[t4][clipmap][assetdumper]")
    {
        ClipMapFixture fixture;
        auto& clipMap = *fixture.clipMap;
        auto& memory = fixture.memory;

        clipMap.vertCount = 4;
        clipMap.verts = memory.Alloc<vec3_t>(4);
        clipMap.verts[1] = {64.0f, 0.0f, 0.0f};
        clipMap.verts[2] = {64.0f, 64.0f, 4.0f};
        clipMap.verts[3] = {0.0f, 64.0f, 4.0f};

        clipMap.triCount = 3;
        clipMap.triIndices = memory.Alloc<uint16_t>(3 * 3);
        std::ranges::copy(std::initializer_list<uint16_t>{0, 1, 2, 0, 2, 3, 3, 2, 1}, clipMap.triIndices);

        // Edge e of triangle t is bit 3 * t + e: tri 0 edge 0 (bit 0), tri 1 edge 1 (bit 4), tri 2 edge 2 (bit 8)
        clipMap.triEdgeIsWalkable = memory.Alloc<char>(4);
        clipMap.triEdgeIsWalkable[0] = 0x11;
        clipMap.triEdgeIsWalkable[1] = 0x01;

        clipMap.nuinds = 3;
        clipMap.uinds = memory.Alloc<uint16_t>(3);
        std::ranges::copy(std::initializer_list<uint16_t>{3, 1, 2}, clipMap.uinds);

        clipMap.partitionCount = 1;
        clipMap.partitions = memory.Alloc<CollisionPartition>(1);
        clipMap.partitions[0].triCount = static_cast<decltype(CollisionPartition::triCount)>(200);
        clipMap.partitions[0].firstTri = 5;
        clipMap.partitions[0].nuinds = 3;

        clipMap.aabbTreeCount = 2;
        clipMap.aabbTrees = memory.Alloc<CollisionAabbTree>(2);
        auto& parent = clipMap.aabbTrees[0];
        SetVec3(parent.origin, 0.0f, 0.0f, 16.0f);
        SetVec3(parent.halfSize, 64.0f, 64.0f, 16.0f);
        parent.childCount = 1;
        parent.u.firstChildIndex = 1;
        clipMap.aabbTrees[1].materialIndex = 2;

        const auto result = fixture.Dump();

        REQUIRE(result.at("verts").dump() == "[[0.0,0.0,0.0],[64.0,0.0,0.0],[64.0,64.0,4.0],[0.0,64.0,4.0]]");
        REQUIRE(result.at("triIndices").dump() == "[[0,1,2],[0,2,3],[3,2,1]]");
        REQUIRE(result.at("triEdgeWalkable").dump() == "[[1,0,0],[0,1,0],[0,0,1]]");
        REQUIRE(result.at("uinds").dump() == "[3,1,2]");
        REQUIRE(result.at("partitions").dump() == R"([{"firstTri":5,"fuind":0,"nuinds":3,"triCount":200}])");

        const auto expectedAabbTrees = nlohmann::json::parse(R"JSON(
[
    { "origin": [0.0, 0.0, 16.0], "halfSize": [64.0, 64.0, 16.0], "materialIndex": 0, "childCount": 1, "firstChildIndex": 1 },
    { "origin": [0.0, 0.0, 0.0], "halfSize": [0.0, 0.0, 0.0], "materialIndex": 2, "childCount": 0, "partitionIndex": 0 }
]
)JSON");
        REQUIRE(result.at("aabbTrees").dump(4) == expectedAabbTrees.dump(4));
    }

    TEST_CASE("ClipMapJsonDumperT4: Dumps how submodels refer to their brushes", "[t4][clipmap][assetdumper]")
    {
        ClipMapFixture fixture;
        auto& clipMap = *fixture.clipMap;
        auto& memory = fixture.memory;

        clipMap.numLeafBrushes = 3;
        clipMap.leafbrushes = memory.Alloc<uint16_t>(3);
        std::ranges::copy(std::initializer_list<uint16_t>{4, 9, 2}, clipMap.leafbrushes);

        clipMap.leafbrushNodesCount = 2;
        clipMap.leafbrushNodes = memory.Alloc<cLeafBrushNode_s>(2);
        auto& splitNode = clipMap.leafbrushNodes[0];
        splitNode.axis = 2;
        splitNode.contents = 0x10001;
        splitNode.data.children.dist = 32.0f;
        splitNode.data.children.range = 4.5f;
        splitNode.data.children.childOffset[0] = 1;
        splitNode.data.children.childOffset[1] = 2;
        auto& leafNode = clipMap.leafbrushNodes[1];
        leafNode.leafBrushCount = 2;
        leafNode.contents = 1;
        leafNode.data.leaf.brushes = &clipMap.leafbrushes[1];

        // *0 is the world, *1 the first brush model
        clipMap.numSubModels = 2;
        clipMap.cmodels = memory.Alloc<cmodel_t>(2);
        auto& trigger = clipMap.cmodels[1];
        SetVec3(trigger.mins, -500.0f, -250.0f, 0.0f);
        SetVec3(trigger.maxs, 500.0f, 250.0f, 128.0f);
        trigger.radius = 573.25f;
        trigger.leaf.firstCollAabbIndex = 3;
        trigger.leaf.collAabbCount = 2;
        trigger.leaf.brushContents = 1;
        SetVec3(trigger.leaf.mins, -8.0f, -8.0f, 0.0f);
        SetVec3(trigger.leaf.maxs, 8.0f, 8.0f, 16.0f);
        trigger.leaf.leafBrushNode = 1;
        trigger.leaf.cluster = 7;

        clipMap.numLeafs = 1;
        clipMap.leafs = &trigger.leaf;

        clipMap.planeCount = 2;
        clipMap.planes = memory.Alloc<cplane_s>(2);
        clipMap.numNodes = 1;
        clipMap.nodes = memory.Alloc<cNode_t>(1);
        clipMap.nodes[0].plane = &clipMap.planes[1];
        clipMap.nodes[0].children[0] = -1;
        clipMap.nodes[0].children[1] = -2;

        const auto result = fixture.Dump();

        const auto expectedSubModel = nlohmann::json::parse(R"JSON(
{
    "index": 1,
    "name": "*1",
    "mins": [-500.0, -250.0, 0.0],
    "maxs": [500.0, 250.0, 128.0],
    "radius": 573.25,
    "leaf": {
        "firstCollAabbIndex": 3,
        "collAabbCount": 2,
        "brushContents": 1,
        "terrainContents": 0,
        "mins": [-8.0, -8.0, 0.0],
        "maxs": [8.0, 8.0, 16.0],
        "leafBrushNode": 1,
        "cluster": 7
    }
}
)JSON");
        const auto expectedLeafBrushNodes = nlohmann::json::parse(R"JSON(
[
    { "axis": 2, "leafBrushCount": 0, "contents": 65537, "dist": 32.0, "range": 4.5, "childOffset": [1, 2] },
    { "axis": 0, "leafBrushCount": 2, "contents": 1, "firstLeafBrush": 1, "brushes": [9, 2] }
]
)JSON");

        REQUIRE(result.at("submodels").size() == 2);
        REQUIRE(result.at("submodels").at(1).dump(4) == expectedSubModel.dump(4));
        REQUIRE(result.at("leafs").at(0) == expectedSubModel.at("leaf"));
        REQUIRE(result.at("leafBrushes").dump() == "[4,9,2]");
        REQUIRE(result.at("leafBrushNodes").dump(4) == expectedLeafBrushNodes.dump(4));
        REQUIRE(result.at("nodes").dump() == R"([{"children":[-1,-2],"plane":1}])");
    }
} // namespace
