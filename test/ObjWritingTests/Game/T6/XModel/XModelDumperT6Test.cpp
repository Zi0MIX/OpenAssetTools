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
} // namespace
