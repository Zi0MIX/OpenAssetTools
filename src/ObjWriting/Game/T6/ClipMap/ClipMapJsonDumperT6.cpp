#include "ClipMapJsonDumperT6.h"

#include <array>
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

            return jRoot;
        }

    private:
        [[nodiscard]] json DumpSubModels() const
        {
            auto jSubModels = json::array();
            if (!m_clip_map.cmodels)
                return jSubModels;

            for (auto i = 0u; i < m_clip_map.numSubModels; i++)
            {
                const auto& cmodel = m_clip_map.cmodels[i];
                jSubModels.push_back({
                    {"index",  i                         },
                    {"name",   std::format("*{}", i)     },
                    {"mins",   Vec3ToJson(cmodel.mins)   },
                    {"maxs",   Vec3ToJson(cmodel.maxs)   },
                    {"radius", cmodel.radius             },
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
                    {"normal",   Vec3ToJson(plane.normal)          },
                    {"dist",     plane.dist                        },
                    {"type",     static_cast<int>(plane.type)      },
                    {"signbits", static_cast<int>(plane.signbits)  },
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
                {"mins",        Vec3ToJson(brush.mins)                                     },
                {"maxs",        Vec3ToJson(brush.maxs)                                     },
                {"contents",    brush.contents                                             },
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
