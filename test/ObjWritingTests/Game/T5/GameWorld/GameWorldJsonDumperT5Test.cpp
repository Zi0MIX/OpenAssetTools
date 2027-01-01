#include "Game/T5/GameWorld/GameWorldJsonDumperT5.h"

#include "Game/T5/CommonT5.h"
#include "Game/T5/GameT5.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"
#include "Utils/MemoryManager.h"

#include <catch2/catch_test_macros.hpp>
#include <format>
#include <nlohmann/json.hpp>
#include <string>

using namespace T5;

namespace
{
    constexpr auto MAP_NAME = "maps/zombie_test.d3dbsp";

    template<typename AssetType> struct GameWorldFixture
    {
        GameWorldFixture()
            : zone("MockZone", 0, GameId::T5, GamePlatform::PC)
        {
            gameWorld = memory.Alloc<typename AssetType::Type>();
            gameWorld->name = MAP_NAME;
            zone.m_pools.AddAsset(std::make_unique<XAssetInfo<typename AssetType::Type>>(AssetType::EnumEntry, MAP_NAME, gameWorld));
        }

        uint16_t ScrStr(const char* value)
        {
            return static_cast<uint16_t>(zone.m_script_strings.AddOrGetScriptString(value));
        }

        pathnode_t* GivenNodes(const unsigned count)
        {
            // The game allocates room for 128 dynamic nodes after the map's nodes
            gameWorld->path.nodeCount = count;
            gameWorld->path.nodes = memory.Alloc<pathnode_t>(count + 128);
            for (auto i = 0u; i < count; i++)
            {
                auto& node = gameWorld->path.nodes[i].constant;
                node.type = NODE_PATHNODE;
                node.wOverlapNode[0] = -1;
                node.wOverlapNode[1] = -1;
            }
            return gameWorld->path.nodes;
        }

        nlohmann::json Dump(const std::string& typeName)
        {
            MockSearchPath mockObjPath;
            MockOutputPath mockOutput;
            AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

            game_world::JsonDumperT5<AssetType> dumper;
            dumper.Dump(context);

            const auto* file = mockOutput.GetMockedFile(std::format("{}.{}.json", MAP_NAME, typeName));
            REQUIRE(file);

            return nlohmann::json::parse(file->AsString());
        }

        Zone zone;
        MemoryManager memory;
        typename AssetType::Type* gameWorld;
    };

    TEST_CASE("GameWorldJsonDumperT5: Writes asset header for sp and mp", "[t5][gameworld][assetdumper]")
    {
        GameWorldFixture<AssetGameWorldSp> sp;
        GameWorldFixture<AssetGameWorldMp> mp;

        const auto spResult = sp.Dump("gameworld_sp");
        REQUIRE(spResult.at("_game") == "t5");
        REQUIRE(spResult.at("_type") == "gameworld_sp");
        REQUIRE(spResult.at("_version") == 1);
        REQUIRE(spResult.at("name") == MAP_NAME);
        REQUIRE(spResult.at("nodes") == nlohmann::json::array());
        REQUIRE(spResult.at("nodeTree") == nlohmann::json::array());
        REQUIRE_FALSE(spResult.contains("pathVis"));

        REQUIRE(mp.Dump("gameworld_mp").at("_type") == "gameworld_mp");
    }

    TEST_CASE("GameWorldJsonDumperT5: Dumps path nodes with their links", "[t5][gameworld][assetdumper]")
    {
        GameWorldFixture<AssetGameWorldSp> fixture;
        auto* nodes = fixture.GivenNodes(3);

        auto& node = nodes[0].constant;
        node.type = NODE_NEGOTIATION_BEGIN;
        node.spawnflags = 0x40;
        node.vOrigin[0] = 128.0f;
        node.vOrigin[1] = -64.5f;
        node.vOrigin[2] = 16.0f;
        node.fAngle = 90.0f;
        node.forward[1] = 1.0f;
        node.fRadius = 32.0f;
        node.minUseDistSq = 256.0f;
        node.targetname = fixture.ScrStr("window_begin");
        node.target = fixture.ScrStr("window_end");
        node.script_noteworthy = fixture.ScrStr("zone_a");
        node.script_linkName = fixture.ScrStr("link_a");
        node.animscript = fixture.ScrStr("traverse_window");
        node.wOverlapNode[0] = 2;
        node.totalLinkCount = 2;
        node.Links = fixture.memory.Alloc<pathlink_s>(2);
        node.Links[0].nodeNum = 1;
        node.Links[0].fDist = 96.5f;
        node.Links[1].nodeNum = 2;
        node.Links[1].fDist = 200.0f;
        node.Links[1].negotiationLink = 1;
        node.Links[1].disconnectCount = 3;

        const auto result = fixture.Dump("gameworld_sp");

        const auto expected = nlohmann::json::parse(R"JSON(
{
    "index": 0,
    "type": "Begin",
    "typeId": 17,
    "spawnflags": 64,
    "origin": [128.0, -64.5, 16.0],
    "angles": [0.0, 90.0, 0.0],
    "forward": [0.0, 1.0],
    "radius": 32.0,
    "minUseDistSq": 256.0,
    "targetname": "window_begin",
    "target": "window_end",
    "script_noteworthy": "zone_a",
    "script_linkname": "link_a",
    "animscript": "traverse_window",
    "overlapNodes": [2],
    "links": [
        { "node": 1, "distance": 96.5 },
        { "node": 2, "distance": 200.0, "negotiationLink": 1, "disconnectCount": 3 }
    ]
}
)JSON");

        REQUIRE(result.at("nodeCount") == 3);
        REQUIRE(result.at("nodes").size() == 3);
        REQUIRE(result.at("nodes").at(0).dump(4) == expected.dump(4));
        REQUIRE(result.at("nodes").at(1).at("links") == nlohmann::json::array());
    }

    TEST_CASE("GameWorldJsonDumperT5: Names node types like the game", "[t5][gameworld][assetdumper]")
    {
        GameWorldFixture<AssetGameWorldSp> fixture;
        auto* nodes = fixture.GivenNodes(6);
        nodes[0].constant.type = NODE_COVER_WIDE_RIGHT;
        nodes[1].constant.type = NODE_COVER_WIDE_LEFT;
        nodes[2].constant.type = NODE_CONCEALMENT_STAND;
        nodes[3].constant.type = NODE_GUARD;
        nodes[4].constant.type = NODE_COVER_PILLAR;
        nodes[5].constant.type = NODE_NUMTYPES;

        const auto jNodes = fixture.Dump("gameworld_sp").at("nodes");

        REQUIRE(jNodes.at(0).at("type") == "Cover Wide Right");
        REQUIRE(jNodes.at(1).at("type") == "Cover Wide Left");
        REQUIRE(jNodes.at(2).at("type") == "Conceal Stand");
        REQUIRE(jNodes.at(3).at("type") == "Guard");
        REQUIRE(jNodes.at(4).at("type") == "Cover Pillar");
        REQUIRE_FALSE(jNodes.at(5).contains("type"));
    }

    TEST_CASE("GameWorldJsonDumperT5: Dumps path node lookup tree and visibility", "[t5][gameworld][assetdumper]")
    {
        GameWorldFixture<AssetGameWorldSp> fixture;
        fixture.GivenNodes(3);

        auto& path = fixture.gameWorld->path;
        path.nodeTreeCount = 3;
        path.nodeTree = fixture.memory.Alloc<pathnode_tree_t>(3);
        path.nodeTree[0].axis = 1;
        path.nodeTree[0].dist = 100.5f;
        path.nodeTree[0].u.child[0] = &path.nodeTree[1];
        path.nodeTree[0].u.child[1] = &path.nodeTree[2];
        path.nodeTree[1].axis = -1;
        path.nodeTree[1].u.s.nodeCount = 2;
        path.nodeTree[1].u.s.nodes = fixture.memory.Alloc<uint16_t>(2);
        path.nodeTree[1].u.s.nodes[1] = 2;
        path.nodeTree[2].axis = -1;
        path.nodeTree[2].u.s.nodeCount = 1;
        path.nodeTree[2].u.s.nodes = fixture.memory.Alloc<uint16_t>(1);
        path.nodeTree[2].u.s.nodes[0] = 1;

        path.visBytes = 2;
        path.pathVis = fixture.memory.Alloc<char>(2);
        path.pathVis[0] = 0x01;
        path.pathVis[1] = static_cast<char>(0xA0);

        const auto result = fixture.Dump("gameworld_sp");

        REQUIRE(result.at("nodeTree").dump()
                == R"([{"axis":1,"children":[1,2],"dist":100.5,"index":0},{"axis":-1,"index":1,"nodes":[0,2]},{"axis":-1,"index":2,"nodes":[1]}])");
        REQUIRE(result.at("pathVis").dump() == R"({"bytes":2,"hex":"01a0"})");
    }
} // namespace
