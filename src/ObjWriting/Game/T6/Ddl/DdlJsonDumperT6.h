#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/T6/T6.h"

namespace ddl
{
    // Dumps the layout of a ddl (structs, members and enums) as json
    class JsonDumperT6 final : public AbstractAssetDumper<T6::AssetDDL>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<T6::AssetDDL::Type>& asset) override;
    };
} // namespace ddl
