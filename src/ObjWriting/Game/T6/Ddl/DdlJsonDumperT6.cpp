#include "DdlJsonDumperT6.h"

#include <format>
#include <iomanip>
#include <nlohmann/json.hpp>

using namespace nlohmann;
using namespace T6;

namespace
{
    // Member type ids as the game's ddl code compares them (ddl_api.cpp, ddl_lookup.cpp).
    // Sizes and offsets of members are in bits; a member's size covers all of its array elements.
    constexpr const char* DDL_TYPE_NAMES[]{
        "byte",       // DDL_BYTE_TYPE
        "short",      // DDL_SHORT_TYPE
        "uint",       // DDL_UINT_TYPE
        "int",        // DDL_INT_TYPE
        "int64",      // DDL_INT64_TYPE
        "float",      // DDL_FLOAT_TYPE
        "fixedpoint", // DDL_FIXEDPOINT_TYPE
        "string",     // DDL_STRING_TYPE
        "struct",     // DDL_STRUCT_TYPE
    };
    constexpr auto DDL_STRUCT_TYPE = 8;

    class Dumper
    {
    public:
        [[nodiscard]] static json Dump(const ddlRoot_t& root)
        {
            json jRoot;
            jRoot["_type"] = "ddl";
            jRoot["_version"] = 1;
            jRoot["_game"] = "t6";
            jRoot["name"] = root.name ? root.name : "";

            auto jDefs = json::array();
            for (const auto* def = root.ddlDef; def; def = def->next)
                jDefs.emplace_back(DumpDef(*def));
            jRoot["defs"] = std::move(jDefs);

            return jRoot;
        }

    private:
        [[nodiscard]] static json DumpMember(const ddlDef_t& def, const ddlMemberDef_t& member)
        {
            json jMember{
                {"name",          member.name ? member.name : ""},
                {"typeId",        member.type                   },
                {"size",          member.size                   },
                {"offset",        member.offset                 },
                {"arraySize",     member.arraySize              },
                {"externalIndex", member.externalIndex          },
                {"enumIndex",     member.enumIndex              },
                {"rangeLimit",    member.rangeLimit             },
                {"serverDelta",   member.serverDelta            },
                {"clientDelta",   member.clientDelta            },
                {"permission",    member.permission             },
            };

            if (member.type >= 0 && member.type < static_cast<int>(std::extent_v<decltype(DDL_TYPE_NAMES)>))
                jMember["type"] = DDL_TYPE_NAMES[member.type];

            if (member.type == DDL_STRUCT_TYPE && def.structList && member.externalIndex >= 0 && member.externalIndex < def.structCount)
            {
                const auto* structName = def.structList[member.externalIndex].name;
                if (structName)
                    jMember["struct"] = structName;
            }

            // Arrays can be indexed by the names of an enum
            if (def.enumList && member.enumIndex >= 0 && member.enumIndex < def.enumCount)
            {
                const auto* enumName = def.enumList[member.enumIndex].name;
                if (enumName)
                    jMember["enum"] = enumName;
            }

            return jMember;
        }

        [[nodiscard]] static json DumpStruct(const ddlDef_t& def, const int index, const ddlStructDef_t& structDef)
        {
            auto jMembers = json::array();
            if (structDef.members)
            {
                for (auto i = 0; i < structDef.memberCount; i++)
                    jMembers.emplace_back(DumpMember(def, structDef.members[i]));
            }

            return json{
                {"index",   index                                  },
                {"name",    structDef.name ? structDef.name : ""   },
                {"size",    structDef.size                         },
                {"members", std::move(jMembers)                    },
            };
        }

        [[nodiscard]] static json DumpEnum(const int index, const ddlEnumDef_t& enumDef)
        {
            auto jMembers = json::array();
            if (enumDef.members)
            {
                for (auto i = 0; i < enumDef.memberCount; i++)
                    jMembers.emplace_back(enumDef.members[i] ? enumDef.members[i] : "");
            }

            return json{
                {"index",   index                              },
                {"name",    enumDef.name ? enumDef.name : ""   },
                {"members", std::move(jMembers)                },
            };
        }

        [[nodiscard]] static json DumpDef(const ddlDef_t& def)
        {
            auto jStructs = json::array();
            if (def.structList)
            {
                for (auto i = 0; i < def.structCount; i++)
                    jStructs.emplace_back(DumpStruct(def, i, def.structList[i]));
            }

            auto jEnums = json::array();
            if (def.enumList)
            {
                for (auto i = 0; i < def.enumCount; i++)
                    jEnums.emplace_back(DumpEnum(i, def.enumList[i]));
            }

            return json{
                {"version", def.version        },
                {"size",    def.size           },
                {"structs", std::move(jStructs)},
                {"enums",   std::move(jEnums)  },
            };
        }
    };
} // namespace

namespace ddl
{
    void JsonDumperT6::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetDDL::Type>& asset)
    {
        const auto assetFile = context.OpenAssetFile(std::format("{}.json", asset.m_name));
        if (!assetFile)
            return;

        *assetFile << std::setw(4) << Dumper::Dump(*asset.Asset()) << "\n";
    }
} // namespace ddl
