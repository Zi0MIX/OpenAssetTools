#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/T6/T6.h"

namespace game_world
{
    // Dumps the path data of a game world as json: path nodes, their links, the node lookup tree and the node visibility data.
    template<typename AssetType> class JsonDumperT6 final : public AbstractAssetDumper<AssetType>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<typename AssetType::Type>& asset) override;
    };

    extern template class JsonDumperT6<T6::AssetGameWorldSp>;
    extern template class JsonDumperT6<T6::AssetGameWorldMp>;
} // namespace game_world
