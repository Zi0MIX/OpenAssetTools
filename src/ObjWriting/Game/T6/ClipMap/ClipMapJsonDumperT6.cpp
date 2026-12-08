#include "ClipMapJsonDumperT6.h"

#include <array>
#include <cmath>
#include <format>
#include <iomanip>
#include <nlohmann/json.hpp>

using namespace nlohmann;
using namespace T6;

namespace
{
    json Vec3ToJson(const vec3_t& v)
    {
        return json::array({v.x, v.y, v.z});
    }

    class Dumper
    {
    public:
        explicit Dumper(const clipMap_t& clipMap)
            : m_clip_map(clipMap),
              // The game repoints pInfo to the inline info on load and reads cm.info
              m_info(clipMap.info)
        {
        }

        [[nodiscard]] json Dump() const
        {
            json jRoot;
            jRoot["_type"] = "clipmap";
            jRoot["_version"] = 1;
            jRoot["_game"] = "t6";
            jRoot["name"] = m_clip_map.name ? m_clip_map.name : "";

            jRoot["submodels"] = DumpSubModels();
            jRoot["planes"] = DumpPlanes();
            jRoot["materials"] = DumpMaterials();
            jRoot["brushes"] = DumpBrushes();
            jRoot["staticModels"] = DumpStaticModels();

            jRoot["verts"] = DumpVerts();
            jRoot["triIndices"] = DumpTriIndices();
            jRoot["triEdgeWalkable"] = DumpTriEdgeWalkable();
            jRoot["uinds"] = DumpUinds();
            jRoot["partitions"] = DumpPartitions();
            jRoot["aabbTrees"] = DumpAabbTrees();

            jRoot["nodes"] = DumpNodes();
            jRoot["leafs"] = DumpLeafs();
            jRoot["leafBrushes"] = DumpLeafBrushes();
            jRoot["leafBrushNodes"] = DumpLeafBrushNodes();

            return jRoot;
        }

    private:
        [[nodiscard]] static json DumpLeaf(const cLeaf_s& leaf)
        {
            return json{
                {"firstCollAabbIndex", leaf.firstCollAabbIndex},
                {"collAabbCount",      leaf.collAabbCount     },
                {"brushContents",      leaf.brushContents     },
                {"terrainContents",    leaf.terrainContents   },
                {"mins",               Vec3ToJson(leaf.mins)  },
                {"maxs",               Vec3ToJson(leaf.maxs)  },
                {"leafBrushNode",      leaf.leafBrushNode     },
                {"cluster",            leaf.cluster           },
            };
        }

        [[nodiscard]] json DumpSubModels() const
        {
            auto jSubModels = json::array();
            if (!m_clip_map.cmodels)
                return jSubModels;

            for (auto i = 0u; i < m_clip_map.numSubModels; i++)
            {
                const auto& cmodel = m_clip_map.cmodels[i];
                jSubModels.push_back({
                    {"index", i},
                    {"name", std::format("*{}", i)},
                    {"mins", Vec3ToJson(cmodel.mins)},
                    {"maxs", Vec3ToJson(cmodel.maxs)},
                    {"radius", cmodel.radius},
                    {"leaf", DumpLeaf(cmodel.leaf)},
                });
            }

            return jSubModels;
        }

        [[nodiscard]] json PlaneIndex(const cplane_s* plane) const
        {
            if (!m_info.planes || plane < m_info.planes || plane >= m_info.planes + m_info.planeCount)
                return nullptr;

            return plane - m_info.planes;
        }

        [[nodiscard]] json DumpPlanes() const
        {
            auto jPlanes = json::array();
            if (!m_info.planes)
                return jPlanes;

            for (auto i = 0; i < m_info.planeCount; i++)
            {
                const auto& plane = m_info.planes[i];
                jPlanes.push_back({
                    {"normal",   Vec3ToJson(plane.normal)        },
                    {"dist",     plane.dist                      },
                    {"type",     static_cast<int>(plane.type)    },
                    {"signbits", static_cast<int>(plane.signbits)},
                });
            }

            return jPlanes;
        }

        [[nodiscard]] json DumpMaterials() const
        {
            auto jMaterials = json::array();
            if (!m_info.materials)
                return jMaterials;

            for (auto i = 0u; i < m_info.numMaterials; i++)
            {
                const auto& material = m_info.materials[i];
                jMaterials.push_back({
                    {"name",         material.name ? material.name : ""},
                    {"surfaceFlags", material.surfaceFlags             },
                    {"contentFlags", material.contentFlags             },
                });
            }

            return jMaterials;
        }

        [[nodiscard]] json DumpBrushSide(const cbrushside_t& side) const
        {
            json jSide{
                {"plane",  PlaneIndex(side.plane)},
                {"cflags", side.cflags           },
                {"sflags", side.sflags           },
            };

            if (side.plane)
            {
                jSide["normal"] = Vec3ToJson(side.plane->normal);
                jSide["dist"] = side.plane->dist;
            }

            return jSide;
        }

        [[nodiscard]] json DumpBrush(const cbrush_t& brush) const
        {
            // Index 0 holds the flags of the sides facing the negative axis (mins), index 1 the positive axis (maxs)
            json jBrush{
                {"mins",        Vec3ToJson(brush.mins)                                                      },
                {"maxs",        Vec3ToJson(brush.maxs)                                                      },
                {"contents",    brush.contents                                                              },
                {"axialCflags", {std::to_array(brush.axial_cflags[0]), std::to_array(brush.axial_cflags[1])}},
                {"axialSflags", {std::to_array(brush.axial_sflags[0]), std::to_array(brush.axial_sflags[1])}},
            };

            auto jSides = json::array();
            if (brush.sides)
            {
                for (auto i = 0u; i < brush.numsides; i++)
                    jSides.emplace_back(DumpBrushSide(brush.sides[i]));
            }
            jBrush["sides"] = std::move(jSides);

            auto jVerts = json::array();
            if (brush.verts)
            {
                for (auto i = 0u; i < brush.numverts; i++)
                    jVerts.emplace_back(Vec3ToJson(brush.verts[i]));
            }
            jBrush["verts"] = std::move(jVerts);

            return jBrush;
        }

        [[nodiscard]] json DumpBrushes() const
        {
            auto jBrushes = json::array();
            if (!m_info.brushes)
                return jBrushes;

            for (auto i = 0u; i < m_info.numBrushes; i++)
                jBrushes.emplace_back(DumpBrush(m_info.brushes[i]));

            return jBrushes;
        }

        [[nodiscard]] static json DumpStaticModel(const cStaticModel_s& staticModel)
        {
            const char* modelName = staticModel.xmodel && staticModel.xmodel->name ? staticModel.xmodel->name : "";
            if (modelName[0] == ',')
                modelName++;

            json jStaticModel{
                {"model",         modelName                                                                                                                 },
                {"contents",      staticModel.contents                                                                                                      },
                {"origin",        Vec3ToJson(staticModel.origin)                                                                                            },
                {"invScaledAxis",
                 json::array({Vec3ToJson(staticModel.invScaledAxis[0]), Vec3ToJson(staticModel.invScaledAxis[1]), Vec3ToJson(staticModel.invScaledAxis[2])})},
                {"absmin",        Vec3ToJson(staticModel.absmin)                                                                                            },
                {"absmax",        Vec3ToJson(staticModel.absmax)                                                                                            },
            };

            // The game stores each axis divided by the model's scale.
            // Computed in double and rounded to float once, so that MSVC (SSE) and 32 bit gcc (x87) produce the same values.
            const auto& axis0 = staticModel.invScaledAxis[0];
            const double x = axis0.x;
            const double y = axis0.y;
            const double z = axis0.z;
            const double invScale = std::sqrt(x * x + y * y + z * z);
            if (invScale > 0.0)
            {
                const double scale = 1.0 / invScale;
                auto jAxis = json::array();
                for (const auto& row : staticModel.invScaledAxis)
                {
                    jAxis.push_back(json::array({
                        static_cast<float>(row.x * scale),
                        static_cast<float>(row.y * scale),
                        static_cast<float>(row.z * scale),
                    }));
                }

                jStaticModel["scale"] = static_cast<float>(scale);
                jStaticModel["axis"] = std::move(jAxis);
            }

            return jStaticModel;
        }

        [[nodiscard]] json DumpStaticModels() const
        {
            auto jStaticModels = json::array();
            if (!m_clip_map.staticModelList)
                return jStaticModels;

            for (auto i = 0u; i < m_clip_map.numStaticModels; i++)
                jStaticModels.emplace_back(DumpStaticModel(m_clip_map.staticModelList[i]));

            return jStaticModels;
        }

        [[nodiscard]] json DumpVerts() const
        {
            auto jVerts = json::array();
            if (!m_clip_map.verts)
                return jVerts;

            for (auto i = 0u; i < m_clip_map.vertCount; i++)
                jVerts.emplace_back(Vec3ToJson(m_clip_map.verts[i]));

            return jVerts;
        }

        [[nodiscard]] json DumpTriIndices() const
        {
            auto jTriIndices = json::array();
            if (!m_clip_map.triIndices)
                return jTriIndices;

            for (auto i = 0; i < m_clip_map.triCount; i++)
            {
                const auto& tri = m_clip_map.triIndices[i];
                jTriIndices.push_back(json::array({tri[0], tri[1], tri[2]}));
            }

            return jTriIndices;
        }

        [[nodiscard]] json DumpTriEdgeWalkable() const
        {
            // One bit per edge: edge e of triangle t is bit 3 * t + e (CM_TriEdgeIsWalkable)
            auto jWalkable = json::array();
            if (!m_clip_map.triEdgeIsWalkable)
                return jWalkable;

            const auto* bits = reinterpret_cast<const unsigned char*>(m_clip_map.triEdgeIsWalkable);
            for (auto tri = 0; tri < m_clip_map.triCount; tri++)
            {
                auto jTri = json::array();
                for (auto edge = 0; edge < 3; edge++)
                {
                    const auto bit = static_cast<unsigned>(3 * tri + edge);
                    jTri.push_back((bits[bit >> 3] & (1u << (bit & 7u))) != 0 ? 1 : 0);
                }
                jWalkable.emplace_back(std::move(jTri));
            }

            return jWalkable;
        }

        [[nodiscard]] json DumpUinds() const
        {
            auto jUinds = json::array();
            if (!m_info.uinds)
                return jUinds;

            for (auto i = 0u; i < m_info.nuinds; i++)
                jUinds.push_back(m_info.uinds[i]);

            return jUinds;
        }

        [[nodiscard]] json DumpPartitions() const
        {
            auto jPartitions = json::array();
            if (!m_clip_map.partitions)
                return jPartitions;

            for (auto i = 0; i < m_clip_map.partitionCount; i++)
            {
                const auto& partition = m_clip_map.partitions[i];
                jPartitions.push_back({
                    {"triCount", static_cast<int>(static_cast<unsigned char>(partition.triCount))},
                    {"firstTri", partition.firstTri                                              },
                    {"nuinds",   partition.nuinds                                                },
                    {"fuind",    partition.fuind                                                 },
                });
            }

            return jPartitions;
        }

        [[nodiscard]] json DumpAabbTrees() const
        {
            auto jAabbTrees = json::array();
            if (!m_clip_map.aabbTrees)
                return jAabbTrees;

            for (auto i = 0; i < m_clip_map.aabbTreeCount; i++)
            {
                const auto& tree = m_clip_map.aabbTrees[i];
                json jTree{
                    {"origin",        Vec3ToJson(tree.origin)  },
                    {"halfSize",      Vec3ToJson(tree.halfSize)},
                    {"materialIndex", tree.materialIndex       },
                    {"childCount",    tree.childCount          },
                };

                // Nodes with children point at their first child, leafs at a collision partition
                if (tree.childCount > 0)
                    jTree["firstChildIndex"] = tree.u.firstChildIndex;
                else
                    jTree["partitionIndex"] = tree.u.partitionIndex;

                jAabbTrees.emplace_back(std::move(jTree));
            }

            return jAabbTrees;
        }

        [[nodiscard]] json DumpNodes() const
        {
            auto jNodes = json::array();
            if (!m_clip_map.nodes)
                return jNodes;

            for (auto i = 0u; i < m_clip_map.numNodes; i++)
            {
                const auto& node = m_clip_map.nodes[i];
                jNodes.push_back({
                    {"plane",    PlaneIndex(node.plane)                           },
                    // Negative children are leafs: -1 - leafIndex
                    {"children", json::array({node.children[0], node.children[1]})},
                });
            }

            return jNodes;
        }

        [[nodiscard]] json DumpLeafs() const
        {
            auto jLeafs = json::array();
            if (!m_clip_map.leafs)
                return jLeafs;

            for (auto i = 0u; i < m_clip_map.numLeafs; i++)
                jLeafs.emplace_back(DumpLeaf(m_clip_map.leafs[i]));

            return jLeafs;
        }

        [[nodiscard]] json DumpLeafBrushes() const
        {
            auto jLeafBrushes = json::array();
            if (!m_info.leafbrushes)
                return jLeafBrushes;

            for (auto i = 0u; i < m_info.numLeafBrushes; i++)
                jLeafBrushes.push_back(m_info.leafbrushes[i]);

            return jLeafBrushes;
        }

        [[nodiscard]] json DumpLeafBrushNodes() const
        {
            auto jNodes = json::array();
            if (!m_info.leafbrushNodes)
                return jNodes;

            for (auto i = 0u; i < m_info.leafbrushNodesCount; i++)
            {
                const auto& node = m_info.leafbrushNodes[i];
                json jNode{
                    {"axis",           static_cast<int>(node.axis)},
                    {"leafBrushCount", node.leafBrushCount        },
                    {"contents",       node.contents              },
                };

                if (node.leafBrushCount > 0)
                {
                    // Leaf: lists brush indices, pointing into the leaf brush list
                    const auto* brushes = node.data.leaf.brushes;
                    if (brushes && m_info.leafbrushes && brushes >= m_info.leafbrushes && brushes < m_info.leafbrushes + m_info.numLeafBrushes)
                        jNode["firstLeafBrush"] = brushes - m_info.leafbrushes;

                    auto jBrushes = json::array();
                    if (brushes)
                    {
                        for (auto j = 0; j < node.leafBrushCount; j++)
                            jBrushes.push_back(brushes[j]);
                    }
                    jNode["brushes"] = std::move(jBrushes);
                }
                else
                {
                    jNode["dist"] = node.data.children.dist;
                    jNode["range"] = node.data.children.range;
                    jNode["childOffset"] = json::array({node.data.children.childOffset[0], node.data.children.childOffset[1]});
                }

                jNodes.emplace_back(std::move(jNode));
            }

            return jNodes;
        }

        const clipMap_t& m_clip_map;
        const ClipInfo& m_info;
    };
} // namespace

namespace clip_map
{
    template<typename AssetType> void JsonDumperT6<AssetType>::DumpAsset(AssetDumpingContext& context, const XAssetInfo<typename AssetType::Type>& asset)
    {
        const auto assetFile = context.OpenAssetFile(std::format("{}.clipmap.json", asset.m_name));
        if (!assetFile)
            return;

        const Dumper dumper(*asset.Asset());
        *assetFile << std::setw(4) << dumper.Dump() << "\n";
    }

    template class JsonDumperT6<AssetClipMap>;
    template class JsonDumperT6<AssetClipMapPvs>;
} // namespace clip_map
