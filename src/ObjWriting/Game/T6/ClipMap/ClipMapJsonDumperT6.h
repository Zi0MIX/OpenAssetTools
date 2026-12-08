#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/T6/T6.h"

namespace clip_map
{
    // Dumps the collision map of a map as json: brush models, brushes, planes, materials,
    // terrain/patch triangle collision, static models and the collision tree.
    template<typename AssetType> class JsonDumperT6 final : public AbstractAssetDumper<AssetType>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<typename AssetType::Type>& asset) override;
    };

    extern template class JsonDumperT6<T6::AssetClipMap>;
    extern template class JsonDumperT6<T6::AssetClipMapPvs>;
} // namespace clip_map
