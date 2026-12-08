#include "GameWorldJsonDumperT6.h"

#include <format>
#include <iomanip>
#include <nlohmann/json.hpp>
#include <type_traits>

using namespace nlohmann;
using namespace T6;

namespace
{
    // Node type names as the game reports them to script (node.type).
    // Taken from the game's own node type name table.
    // The name of NODE_NEGOTIATION_END is not visible in the decompilation and follows the "Begin"/"End" pair.
    constexpr const char* NODE_TYPE_NAMES[]{
        "BAD NODE",
        "Path",
        "Cover Stand",
        "Cover Crouch",
        "Cover Crouch Window",
        "Cover Prone",
        "Cover Right",
        "Cover Left",
        "Cover Pillar",
        "Ambush",
        "Exposed",
        "Conceal Stand",
        "Conceal Crouch",
        "Conceal Prone",
        "Reacquire",
        "Balcony",
        "Scripted",
        "Begin",
        "End",
        "Turret",
        "Guard",
    };
    static_assert(std::extent_v<decltype(NODE_TYPE_NAMES)> == NODE_NUMTYPES);

    json Vec3ToJson(const vec3_t& v)
    {
        return json::array({v.x, v.y, v.z});
    }

    json Vec2ToJson(const vec2_t& v)
    {
        return json::array({v.x, v.y});
    }

    class Dumper
    {
    public:
        Dumper(const ZoneScriptStrings& scriptStrings, const PathData& path)
            : m_script_strings(scriptStrings),
              m_path(path)
        {
        }

        void Dump(json& jRoot) const
        {
            jRoot["nodeCount"] = m_path.nodeCount;
            jRoot["originalNodeCount"] = m_path.originalNodeCount;
            jRoot["nodes"] = DumpNodes();
            jRoot["nodeTree"] = DumpNodeTree();

            // One bit array read in two ways, N being the node count:
            // Path_NodesVisible(i, j) reads bit max(i,j) + min(i,j) * N,
            // Path_ExpandedNodeVisible(i, j) reads bit min(i,j) + (max(i,j) - 1) * N.
            if (m_path.pathVis && m_path.visBytes > 0)
            {
                jRoot["pathVis"] = {
                    {"bytes", m_path.visBytes                                 },
                    {"hex",   BytesToHex(m_path.pathVis, m_path.visBytes)},
                };
            }
        }

    private:
        void AddScriptString(json& jNode, const char* key, const uint16_t scrString) const
        {
            if (scrString == 0 || scrString >= m_script_strings.Count())
                return;

            bool isNull;
            const auto& value = m_script_strings.Value(scrString, isNull);
            if (isNull || value.empty())
                return;

            jNode[key] = value;
        }

        [[nodiscard]] static json DumpLinks(const pathnode_constant_t& node)
        {
            auto jLinks = json::array();
            if (!node.Links)
                return jLinks;

            for (auto i = 0u; i < node.totalLinkCount; i++)
            {
                const auto& link = node.Links[i];
                json jLink{
                    {"node",     link.nodeNum},
                    {"distance", link.fDist  },
                };

                if (link.negotiationLink)
                    jLink["negotiationLink"] = static_cast<int>(link.negotiationLink);
                if (link.disconnectCount)
                    jLink["disconnectCount"] = static_cast<int>(link.disconnectCount);
                if (link.flags)
                    jLink["flags"] = static_cast<int>(link.flags);

                jLinks.emplace_back(std::move(jLink));
            }

            return jLinks;
        }

        [[nodiscard]] json DumpNode(const unsigned index, const pathnode_constant_t& node) const
        {
            json jNode{
                {"index",        index                                 },
                {"typeId",       static_cast<int>(node.type)           },
                {"spawnflags",   node.spawnflags                       },
                {"origin",       Vec3ToJson(node.vOrigin)              },
                // Path nodes only store a yaw
                {"angles",       json::array({0.0f, node.fAngle, 0.0f})},
                {"forward",      Vec2ToJson(node.forward)              },
                {"radius",       node.fRadius                          },
                {"minUseDistSq", node.minUseDistSq                     },
            };

            if (node.type >= 0 && node.type < NODE_NUMTYPES)
                jNode["type"] = NODE_TYPE_NAMES[node.type];

            AddScriptString(jNode, "targetname", node.targetname);
            AddScriptString(jNode, "target", node.target);
            AddScriptString(jNode, "script_noteworthy", node.script_noteworthy);
            AddScriptString(jNode, "script_linkname", node.script_linkName);
            AddScriptString(jNode, "animscript", node.animscript);

            auto jOverlapNodes = json::array();
            for (const auto overlapNode : node.wOverlapNode)
            {
                if (overlapNode >= 0)
                    jOverlapNodes.emplace_back(overlapNode);
            }
            if (!jOverlapNodes.empty())
                jNode["overlapNodes"] = std::move(jOverlapNodes);

            jNode["links"] = DumpLinks(node);

            return jNode;
        }

        [[nodiscard]] static std::string BytesToHex(const char* data, const int count)
        {
            static constexpr char HEX_DIGITS[] = "0123456789abcdef";

            std::string hex;
            hex.reserve(static_cast<size_t>(count) * 2u);
            for (auto i = 0; i < count; i++)
            {
                const auto value = static_cast<unsigned char>(data[i]);
                hex.push_back(HEX_DIGITS[value >> 4]);
                hex.push_back(HEX_DIGITS[value & 0xF]);
            }

            return hex;
        }

        [[nodiscard]] json TreeChildIndex(const pathnode_tree_t* child) const
        {
            if (child < m_path.nodeTree || child >= m_path.nodeTree + m_path.nodeTreeCount)
                return nullptr;

            return child - m_path.nodeTree;
        }

        [[nodiscard]] json DumpNodeTree() const
        {
            auto jTree = json::array();
            if (!m_path.nodeTree)
                return jTree;

            for (auto i = 0; i < m_path.nodeTreeCount; i++)
            {
                const auto& treeNode = m_path.nodeTree[i];
                json jTreeNode{
                    {"index", i            },
                    {"axis",  treeNode.axis},
                };

                if (treeNode.axis < 0)
                {
                    auto jNodes = json::array();
                    if (treeNode.u.s.nodes)
                    {
                        for (auto j = 0; j < treeNode.u.s.nodeCount; j++)
                            jNodes.emplace_back(treeNode.u.s.nodes[j]);
                    }
                    jTreeNode["nodes"] = std::move(jNodes);
                }
                else
                {
                    jTreeNode["dist"] = treeNode.dist;
                    jTreeNode["children"] = json::array({TreeChildIndex(treeNode.u.child[0]), TreeChildIndex(treeNode.u.child[1])});
                }

                jTree.emplace_back(std::move(jTreeNode));
            }

            return jTree;
        }

        [[nodiscard]] json DumpNodes() const
        {
            auto jNodes = json::array();
            if (!m_path.nodes)
                return jNodes;

            for (auto i = 0u; i < m_path.nodeCount; i++)
                jNodes.emplace_back(DumpNode(i, m_path.nodes[i].constant));

            return jNodes;
        }

        const ZoneScriptStrings& m_script_strings;
        const PathData& m_path;
    };

    template<typename AssetType> constexpr const char* GameWorldTypeName()
    {
        if constexpr (std::is_same_v<AssetType, AssetGameWorldMp>)
            return "gameworld_mp";
        else
            return "gameworld_sp";
    }
} // namespace

namespace game_world
{
    template<typename AssetType> void JsonDumperT6<AssetType>::DumpAsset(AssetDumpingContext& context, const XAssetInfo<typename AssetType::Type>& asset)
    {
        constexpr auto typeName = GameWorldTypeName<AssetType>();

        const auto assetFile = context.OpenAssetFile(std::format("{}.{}.json", asset.m_name, typeName));
        if (!assetFile)
            return;

        const auto& gameWorld = *asset.Asset();

        json jRoot;
        jRoot["_type"] = typeName;
        jRoot["_version"] = 1;
        jRoot["_game"] = "t6";
        jRoot["name"] = gameWorld.name ? gameWorld.name : "";

        const Dumper dumper(context.m_zone.m_script_strings, gameWorld.path);
        dumper.Dump(jRoot);

        *assetFile << std::setw(4) << jRoot << "\n";
    }

    template class JsonDumperT6<AssetGameWorldSp>;
    template class JsonDumperT6<AssetGameWorldMp>;
} // namespace game_world
