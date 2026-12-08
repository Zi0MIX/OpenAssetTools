#include "ClipMapJsonDumperT6.h"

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
            : m_clip_map(clipMap)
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

        const clipMap_t& m_clip_map;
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
