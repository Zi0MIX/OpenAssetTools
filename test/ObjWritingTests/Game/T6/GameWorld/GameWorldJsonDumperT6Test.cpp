#include "Game/T6/GameWorld/GameWorldJsonDumperT6.h"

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
    constexpr auto MAP_NAME = "maps/mp/zm_test.d3dbsp";

    struct GameWorldFixture
    {
        GameWorldFixture()
            : zone("MockZone", 0, GameId::T6, GamePlatform::PC)
        {
            gameWorld = memory.Alloc<GameWorldMp>();
            gameWorld->name = memory.Dup(MAP_NAME);
            zone.m_pools.AddAsset(std::make_unique<XAssetInfo<GameWorldMp>>(ASSET_TYPE_GAMEWORLD_MP, MAP_NAME, gameWorld));
        }

        uint16_t ScrStr(const char* value)
        {
            return static_cast<uint16_t>(zone.m_script_strings.AddOrGetScriptString(value));
        }

        pathnode_t* GivenNodes(const unsigned count)
        {
            // The game allocates room for 128 dynamic nodes after the map's nodes
            gameWorld->path.nodeCount = count;
            gameWorld->path.originalNodeCount = count;
            gameWorld->path.nodes = memory.Alloc<pathnode_t>(count + 128);
            return gameWorld->path.nodes;
        }

        nlohmann::json Dump()
        {
            MockSearchPath mockObjPath;
            MockOutputPath mockOutput;
            AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

            game_world::JsonDumperT6<AssetGameWorldMp> dumper;
            dumper.Dump(context);

            const auto* file = mockOutput.GetMockedFile(MAP_NAME + ".gameworld_mp.json"s);
            REQUIRE(file);

            return nlohmann::json::parse(file->AsString());
        }

        Zone zone;
        MemoryManager memory;
        GameWorldMp* gameWorld;
    };

    TEST_CASE("GameWorldJsonDumperT6: Writes asset header", "[t6][gameworld][assetdumper]")
    {
        GameWorldFixture fixture;
        fixture.GivenNodes(0);

        const auto result = fixture.Dump();

        REQUIRE(result.at("_game") == "t6");
        REQUIRE(result.at("_type") == "gameworld_mp");
        REQUIRE(result.at("_version") == 1);
        REQUIRE(result.at("name") == MAP_NAME);
        REQUIRE(result.at("nodeCount") == 0);
        REQUIRE(result.at("nodes") == nlohmann::json::array());
    }

    TEST_CASE("GameWorldJsonDumperT6: Dumps path nodes with their key value fields", "[t6][gameworld][assetdumper]")
    {
        GameWorldFixture fixture;
        auto* nodes = fixture.GivenNodes(2);

        auto& node0 = nodes[0].constant;
        node0.type = NODE_PATHNODE;
        node0.spawnflags = 0x40;
        node0.vOrigin = {128.0f, -64.5f, 16.0f};
        node0.fAngle = 90.0f;
        node0.forward = {0.0f, 1.0f};
        node0.fRadius = 0.0f;
        node0.minUseDistSq = 0.0f;
        node0.targetname = fixture.ScrStr("zombie_spawn_path");
        node0.target = fixture.ScrStr("zombie_spawn_path_end");
        node0.script_noteworthy = fixture.ScrStr("riser");
        node0.wOverlapNode[0] = -1;
        node0.wOverlapNode[1] = -1;

        auto& node1 = nodes[1].constant;
        node1.type = NODE_COVER_CROUCH_WINDOW;
        node1.spawnflags = 0;
        node1.vOrigin = {0.0f, 0.0f, -8.0f};
        node1.fAngle = -45.5f;
        node1.forward = {0.5f, -0.5f};
        node1.fRadius = 32.0f;
        node1.minUseDistSq = 256.0f;
        node1.script_linkName = fixture.ScrStr("link_a");
        node1.animscript = fixture.ScrStr("traverse_window");
        node1.wOverlapNode[0] = 0;
        node1.wOverlapNode[1] = -1;

        const auto result = fixture.Dump();

        const auto expected = nlohmann::json::parse(R"JSON(
[
    {
        "index": 0,
        "type": "Path",
        "typeId": 1,
        "spawnflags": 64,
        "origin": [128.0, -64.5, 16.0],
        "angles": [0.0, 90.0, 0.0],
        "forward": [0.0, 1.0],
        "radius": 0.0,
        "minUseDistSq": 0.0,
        "targetname": "zombie_spawn_path",
        "target": "zombie_spawn_path_end",
        "script_noteworthy": "riser",
        "links": []
    },
    {
        "index": 1,
        "type": "Cover Crouch Window",
        "typeId": 4,
        "spawnflags": 0,
        "origin": [0.0, 0.0, -8.0],
        "angles": [0.0, -45.5, 0.0],
        "forward": [0.5, -0.5],
        "radius": 32.0,
        "minUseDistSq": 256.0,
        "script_linkname": "link_a",
        "animscript": "traverse_window",
        "overlapNodes": [0],
        "links": []
    }
]
)JSON");

        REQUIRE(result.at("nodeCount") == 2);
        REQUIRE(result.at("originalNodeCount") == 2);
        REQUIRE(result.at("nodes").dump(4) == expected.dump(4));
    }

    TEST_CASE("GameWorldJsonDumperT6: Dumps path node links with distances", "[t6][gameworld][assetdumper]")
    {
        GameWorldFixture fixture;
        auto* nodes = fixture.GivenNodes(3);
        for (auto i = 0; i < 3; i++)
        {
            nodes[i].constant.type = NODE_PATHNODE;
            nodes[i].constant.wOverlapNode[0] = -1;
            nodes[i].constant.wOverlapNode[1] = -1;
        }

        auto& node0 = nodes[0].constant;
        node0.totalLinkCount = 2;
        node0.Links = fixture.memory.Alloc<pathlink_s>(2);
        node0.Links[0].nodeNum = 1;
        node0.Links[0].fDist = 96.5f;
        node0.Links[1].nodeNum = 2;
        node0.Links[1].fDist = 200.0f;
        node0.Links[1].negotiationLink = 1;
        node0.Links[1].disconnectCount = 3;
        node0.Links[1].flags = 2;

        const auto result = fixture.Dump();

        const auto expected = nlohmann::json::parse(R"JSON(
[
    {
        "node": 1,
        "distance": 96.5
    },
    {
        "node": 2,
        "distance": 200.0,
        "negotiationLink": 1,
        "disconnectCount": 3,
        "flags": 2
    }
]
)JSON");

        REQUIRE(result.at("nodes").at(0).at("links").dump(4) == expected.dump(4));
        REQUIRE(result.at("nodes").at(1).at("links") == nlohmann::json::array());
    }

    TEST_CASE("GameWorldJsonDumperT6: Dumps path node lookup tree", "[t6][gameworld][assetdumper]")
    {
        GameWorldFixture fixture;
        fixture.GivenNodes(3);

        auto& path = fixture.gameWorld->path;
        path.nodeTreeCount = 3;
        path.nodeTree = fixture.memory.Alloc<pathnode_tree_t>(3);

        auto& split = path.nodeTree[0];
        split.axis = 1;
        split.dist = 100.5f;
        split.u.child[0] = &path.nodeTree[1];
        split.u.child[1] = &path.nodeTree[2];

        auto& leaf0 = path.nodeTree[1];
        leaf0.axis = -1;
        leaf0.u.s.nodeCount = 2;
        leaf0.u.s.nodes = fixture.memory.Alloc<uint16_t>(2);
        leaf0.u.s.nodes[0] = 0;
        leaf0.u.s.nodes[1] = 2;

        auto& leaf1 = path.nodeTree[2];
        leaf1.axis = -1;
        leaf1.u.s.nodeCount = 1;
        leaf1.u.s.nodes = fixture.memory.Alloc<uint16_t>(1);
        leaf1.u.s.nodes[0] = 1;

        const auto result = fixture.Dump();

        const auto expected = nlohmann::json::parse(R"JSON(
[
    {
        "index": 0,
        "axis": 1,
        "dist": 100.5,
        "children": [1, 2]
    },
    {
        "index": 1,
        "axis": -1,
        "nodes": [0, 2]
    },
    {
        "index": 2,
        "axis": -1,
        "nodes": [1]
    }
]
)JSON");

        REQUIRE(result.at("nodeTree").dump(4) == expected.dump(4));
    }

    TEST_CASE("GameWorldJsonDumperT6: Dumps node visibility bits as hex", "[t6][gameworld][assetdumper]")
    {
        GameWorldFixture fixture;
        fixture.GivenNodes(3);

        auto& path = fixture.gameWorld->path;
        path.visBytes = 3;
        path.pathVis = fixture.memory.Alloc<char>(3);
        path.pathVis[0] = 0x01;
        path.pathVis[1] = static_cast<char>(0xA0);
        path.pathVis[2] = static_cast<char>(0xFF);

        const auto result = fixture.Dump();

        REQUIRE(result.at("pathVis").at("bytes") == 3);
        REQUIRE(result.at("pathVis").at("hex") == "01a0ff");
    }

    TEST_CASE("GameWorldJsonDumperT6: Omits tree and visibility when the map has none", "[t6][gameworld][assetdumper]")
    {
        GameWorldFixture fixture;
        fixture.GivenNodes(0);

        const auto result = fixture.Dump();

        REQUIRE(result.at("nodeTree") == nlohmann::json::array());
        REQUIRE_FALSE(result.contains("pathVis"));
    }
} // namespace
