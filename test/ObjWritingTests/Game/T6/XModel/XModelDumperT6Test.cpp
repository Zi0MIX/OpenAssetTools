#include "Game/T6/XModel/XModelDumperT6.h"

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

    // A model with a single root bone and no lods, so that only the model json is written.
    XModel* GivenModel(const std::string& name, Zone& zone, MemoryManager& memory)
    {
        auto* model = memory.Alloc<XModel>();
        model->name = memory.Dup(name.c_str());

        model->numBones = 1;
        model->numRootBones = 1;
        model->boneNames = memory.Alloc<ScriptString>(1);
        model->boneNames[0] = zone.m_script_strings.AddOrGetScriptString("tag_origin");
        model->collLod = -1;

        zone.m_pools.AddAsset(std::make_unique<XAssetInfo<XModel>>(ASSET_TYPE_XMODEL, name, model));

        return model;
    }

    nlohmann::json DumpModelJson(Zone& zone, const std::string& name)
    {
        MockSearchPath mockObjPath;
        MockOutputPath mockOutput;
        AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

        xmodel::DumperT6 dumper;
        dumper.Dump(context);

        const auto* file = mockOutput.GetMockedFile(std::format("xmodel/{}.json", name));
        REQUIRE(file);

        return nlohmann::json::parse(file->AsString());
    }

    TEST_CASE("XModelDumperT6: Dumps model bounds", "[t6][xmodel][assetdumper]")
    {
        Zone zone("MockZone", 0, GameId::T6, GamePlatform::PC);
        MemoryManager memory;

        auto* model = GivenModel("veh_t6_civ_bus_zombie", zone, memory);
        SetVec3(model->mins, -500.0f, -120.5f, 0.0f);
        SetVec3(model->maxs, 500.0f, 120.5f, 160.25f);
        model->radius = 537.75f;

        const auto result = DumpModelJson(zone, "veh_t6_civ_bus_zombie");

        REQUIRE(result.at("radius") == 537.75);
        REQUIRE(result.at("mins") == nlohmann::json::parse(R"({"x": -500.0, "y": -120.5, "z": 0.0})"));
        REQUIRE(result.at("maxs") == nlohmann::json::parse(R"({"x": 500.0, "y": 120.5, "z": 160.25})"));
    }

    TEST_CASE("XModelDumperT6: Dumps collision surfaces and contents", "[t6][xmodel][assetdumper]")
    {
        Zone zone("MockZone", 0, GameId::T6, GamePlatform::PC);
        MemoryManager memory;

        auto* model = GivenModel("p6_crate_wood", zone, memory);
        model->contents = 0x2000001;
        model->numCollSurfs = 1;
        model->collSurfs = memory.Alloc<XModelCollSurf_s>(1);

        auto& surf = model->collSurfs[0];
        SetVec3(surf.mins, -16.0f, -16.0f, 0.0f);
        SetVec3(surf.maxs, 16.0f, 16.0f, 32.0f);
        surf.boneIdx = 0;
        surf.contents = 1;
        surf.surfFlags = 0x00500000;
        surf.numCollTris = 1;
        surf.collTris = memory.Alloc<XModelCollTri_s>(1);
        surf.collTris[0].plane = {0.0f, 0.0f, 1.0f, 32.0f};
        surf.collTris[0].svec = {1.0f, 0.0f, 0.0f, 16.0f};
        surf.collTris[0].tvec = {0.0f, 1.0f, 0.0f, 16.0f};

        const auto result = DumpModelJson(zone, "p6_crate_wood");

        const auto expected = nlohmann::json::parse(R"JSON(
[
    {
        "mins": {"x": -16.0, "y": -16.0, "z": 0.0},
        "maxs": {"x": 16.0, "y": 16.0, "z": 32.0},
        "boneIdx": 0,
        "contents": 1,
        "surfFlags": 5242880,
        "tris": [
            {
                "plane": {"x": 0.0, "y": 0.0, "z": 1.0, "w": 32.0},
                "svec": {"x": 1.0, "y": 0.0, "z": 0.0, "w": 16.0},
                "tvec": {"x": 0.0, "y": 1.0, "z": 0.0, "w": 16.0}
            }
        ]
    }
]
)JSON");

        REQUIRE(result.at("contents") == 0x2000001);
        REQUIRE(result.at("collSurfs").dump(4) == expected.dump(4));
    }

    TEST_CASE("XModelDumperT6: Dumps bone bounds and hit locations", "[t6][xmodel][assetdumper]")
    {
        Zone zone("MockZone", 0, GameId::T6, GamePlatform::PC);
        MemoryManager memory;

        auto* model = GivenModel("c_zom_dlc0_zombie_body", zone, memory);
        model->numBones = 2;
        model->boneNames = memory.Alloc<ScriptString>(2);
        model->boneNames[0] = zone.m_script_strings.AddOrGetScriptString("tag_origin");
        model->boneNames[1] = zone.m_script_strings.AddOrGetScriptString("j_head");
        model->parentList = memory.Alloc<unsigned char>(1);
        model->trans = memory.Alloc<float>(3);
        model->quats = memory.Alloc<XModelQuat>(1);

        model->partClassification = memory.Alloc<unsigned char>(2);
        model->partClassification[0] = HITLOC_NONE;
        model->partClassification[1] = HITLOC_HEAD;

        model->boneInfo = memory.Alloc<XBoneInfo>(2);
        model->boneInfo[0].collmap = -1;
        SetVec3(model->boneInfo[1].bounds[0], -4.0f, -5.0f, -6.0f);
        SetVec3(model->boneInfo[1].bounds[1], 4.0f, 5.0f, 6.0f);
        SetVec3(model->boneInfo[1].offset, 2.0f, 0.0f, 0.5f);
        model->boneInfo[1].radiusSquared = 77.0f;
        model->boneInfo[1].collmap = -1;

        const auto result = DumpModelJson(zone, "c_zom_dlc0_zombie_body");

        const auto expected = nlohmann::json::parse(R"JSON(
[
    {
        "name": "tag_origin",
        "hitLocation": "none",
        "mins": {"x": 0.0, "y": 0.0, "z": 0.0},
        "maxs": {"x": 0.0, "y": 0.0, "z": 0.0},
        "offset": {"x": 0.0, "y": 0.0, "z": 0.0},
        "radiusSquared": 0.0,
        "collmap": -1
    },
    {
        "name": "j_head",
        "hitLocation": "head",
        "mins": {"x": -4.0, "y": -5.0, "z": -6.0},
        "maxs": {"x": 4.0, "y": 5.0, "z": 6.0},
        "offset": {"x": 2.0, "y": 0.0, "z": 0.5},
        "radiusSquared": 77.0,
        "collmap": -1
    }
]
)JSON");

        REQUIRE(result.at("bones").dump(4) == expected.dump(4));
    }
} // namespace
