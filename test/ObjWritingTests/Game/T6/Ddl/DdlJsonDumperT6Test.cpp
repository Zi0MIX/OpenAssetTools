#include "Game/T6/Ddl/DdlJsonDumperT6.h"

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
    constexpr auto DDL_NAME = "ddl_mp/gametype_settings.ddl";

    // Field order of ddlMemberDef_t: name, size, offset, type, externalIndex, rangeLimit, serverDelta, clientDelta, arraySize, enumIndex, permission
    ddlMemberDef_t Member(const char* name, const int size, const int offset, const int type, const int externalIndex, const int arraySize, const int enumIndex)
    {
        ddlMemberDef_t member{};
        member.name = name;
        member.size = size;
        member.offset = offset;
        member.type = type;
        member.externalIndex = externalIndex;
        member.rangeLimit = 0;
        member.serverDelta = 0;
        member.clientDelta = 0;
        member.arraySize = arraySize;
        member.enumIndex = enumIndex;
        member.permission = 3;

        return member;
    }

    ddlRoot_t* GivenGametypeSettingsDdl(Zone& zone, MemoryManager& memory)
    {
        auto* root = memory.Alloc<ddlRoot_t>();
        root->name = DDL_NAME;

        auto* def = memory.Alloc<ddlDef_t>();
        root->ddlDef = def;
        def->version = 1;
        def->size = 96;

        def->structCount = 2;
        def->structList = memory.Alloc<ddlStructDef_t>(2);

        auto& rootStruct = def->structList[0];
        rootStruct.name = "root";
        rootStruct.size = 96;
        rootStruct.memberCount = 4;
        rootStruct.members = memory.Alloc<ddlMemberDef_t>(4);
        rootStruct.members[0] = Member("timelimit", 8, 0, 2, 0, 1, -1);
        rootStruct.members[0].rangeLimit = 255;
        rootStruct.members[1] = Member("scorelimit", 32, 8, 5, 0, 1, -1);
        rootStruct.members[2] = Member("teams", 48, 40, 8, 1, 2, -1);
        rootStruct.members[3] = Member("modes", 8, 88, 0, 0, 2, 0);

        auto& teamStruct = def->structList[1];
        teamStruct.name = "team";
        teamStruct.size = 24;
        teamStruct.memberCount = 1;
        teamStruct.members = memory.Alloc<ddlMemberDef_t>(1);
        teamStruct.members[0] = Member("name", 24, 0, 7, 0, 1, -1);

        def->enumCount = 1;
        def->enumList = memory.Alloc<ddlEnumDef_t>(1);
        def->enumList[0].name = "gamemode";
        def->enumList[0].memberCount = 2;
        def->enumList[0].members = memory.Alloc<const char*>(2);
        def->enumList[0].members[0] = "zclassic";
        def->enumList[0].members[1] = "zstandard";

        // Older versions of the ddl follow in a chain
        auto* olderDef = memory.Alloc<ddlDef_t>();
        olderDef->version = 0;
        olderDef->size = 0;
        def->next = olderDef;

        zone.m_pools.AddAsset(std::make_unique<XAssetInfo<ddlRoot_t>>(ASSET_TYPE_DDL, DDL_NAME, root));

        return root;
    }

    nlohmann::json Dump(Zone& zone)
    {
        MockSearchPath mockObjPath;
        MockOutputPath mockOutput;
        AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

        ddl::JsonDumperT6 dumper;
        dumper.Dump(context);

        const auto* file = mockOutput.GetMockedFile(DDL_NAME + ".json"s);
        REQUIRE(file);

        return nlohmann::json::parse(file->AsString());
    }

    TEST_CASE("DdlJsonDumperT6: Writes asset header and def chain", "[t6][ddl][assetdumper]")
    {
        Zone zone("MockZone", 0, GameId::T6, GamePlatform::PC);
        MemoryManager memory;
        GivenGametypeSettingsDdl(zone, memory);

        const auto result = Dump(zone);

        REQUIRE(result.at("_game") == "t6");
        REQUIRE(result.at("_type") == "ddl");
        REQUIRE(result.at("_version") == 1);
        REQUIRE(result.at("name") == DDL_NAME);
        REQUIRE(result.at("defs").size() == 2);
        REQUIRE(result.at("defs").at(0).at("version") == 1);
        REQUIRE(result.at("defs").at(0).at("size") == 96);
        REQUIRE(result.at("defs").at(1).at("version") == 0);
        REQUIRE(result.at("defs").at(1).at("structs") == nlohmann::json::array());
        REQUIRE(result.at("defs").at(1).at("enums") == nlohmann::json::array());
    }

    TEST_CASE("DdlJsonDumperT6: Dumps struct members with types, sizes and offsets", "[t6][ddl][assetdumper]")
    {
        Zone zone("MockZone", 0, GameId::T6, GamePlatform::PC);
        MemoryManager memory;
        GivenGametypeSettingsDdl(zone, memory);

        const auto result = Dump(zone);

        const auto expected = nlohmann::json::parse(R"JSON(
[
    {
        "index": 0,
        "name": "root",
        "size": 96,
        "members": [
            { "name": "timelimit", "type": "uint", "typeId": 2, "size": 8, "offset": 0, "arraySize": 1, "externalIndex": 0, "enumIndex": -1,
              "rangeLimit": 255, "serverDelta": 0, "clientDelta": 0, "permission": 3 },
            { "name": "scorelimit", "type": "float", "typeId": 5, "size": 32, "offset": 8, "arraySize": 1, "externalIndex": 0, "enumIndex": -1,
              "rangeLimit": 0, "serverDelta": 0, "clientDelta": 0, "permission": 3 },
            { "name": "teams", "type": "struct", "typeId": 8, "struct": "team", "size": 48, "offset": 40, "arraySize": 2, "externalIndex": 1, "enumIndex": -1,
              "rangeLimit": 0, "serverDelta": 0, "clientDelta": 0, "permission": 3 },
            { "name": "modes", "type": "byte", "typeId": 0, "enum": "gamemode", "size": 8, "offset": 88, "arraySize": 2, "externalIndex": 0, "enumIndex": 0,
              "rangeLimit": 0, "serverDelta": 0, "clientDelta": 0, "permission": 3 }
        ]
    },
    {
        "index": 1,
        "name": "team",
        "size": 24,
        "members": [
            { "name": "name", "type": "string", "typeId": 7, "size": 24, "offset": 0, "arraySize": 1, "externalIndex": 0, "enumIndex": -1,
              "rangeLimit": 0, "serverDelta": 0, "clientDelta": 0, "permission": 3 }
        ]
    }
]
)JSON");

        REQUIRE(result.at("defs").at(0).at("structs").dump(4) == expected.dump(4));
    }

    TEST_CASE("DdlJsonDumperT6: Dumps enums", "[t6][ddl][assetdumper]")
    {
        Zone zone("MockZone", 0, GameId::T6, GamePlatform::PC);
        MemoryManager memory;
        GivenGametypeSettingsDdl(zone, memory);

        const auto result = Dump(zone);

        REQUIRE(result.at("defs").at(0).at("enums").dump() == R"([{"index":0,"members":["zclassic","zstandard"],"name":"gamemode"}])");
    }

    TEST_CASE("DdlJsonDumperT6: Keeps unknown member types as numbers only", "[t6][ddl][assetdumper]")
    {
        Zone zone("MockZone", 0, GameId::T6, GamePlatform::PC);
        MemoryManager memory;
        auto* root = GivenGametypeSettingsDdl(zone, memory);
        root->ddlDef->structList[1].members[0].type = 9;

        const auto result = Dump(zone);

        const auto& member = result.at("defs").at(0).at("structs").at(1).at("members").at(0);
        REQUIRE(member.at("typeId") == 9);
        REQUIRE_FALSE(member.contains("type"));
    }
} // namespace
