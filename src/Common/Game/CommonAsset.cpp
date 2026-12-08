#include "CommonAsset.h"

#ifndef OAT_TREYARCH_ONLY
#include "IW3/CommonAssetIW3.h"
#include "IW4/CommonAssetIW4.h"
#include "IW5/CommonAssetIW5.h"
#include "QOS/CommonAssetQOS.h"
#endif
#include "T4/CommonAssetT4.h"
#include "T5/CommonAssetT5.h"
#include "T6/CommonAssetT6.h"

#include <cassert>

ICommonAssetTypeMapper* ICommonAssetTypeMapper::GetCommonAssetMapperByGame(GameId gameId)
{
    static ICommonAssetTypeMapper* assetTypeMappers[]{
#ifndef OAT_TREYARCH_ONLY
        new IW3::CommonAssetTypeMapper(),
        new IW4::CommonAssetTypeMapper(),
        new IW5::CommonAssetTypeMapper(),
        new QOS::CommonAssetTypeMapper(),
#else
        nullptr,
        nullptr,
        nullptr,
        nullptr,
#endif
        new T4::CommonAssetTypeMapper(),
        new T5::CommonAssetTypeMapper(),
        new T6::CommonAssetTypeMapper(),
    };
    static_assert(std::extent_v<decltype(assetTypeMappers)> == static_cast<unsigned>(GameId::COUNT));

    assert(static_cast<unsigned>(gameId) < static_cast<unsigned>(GameId::COUNT));
    auto* result = assetTypeMappers[static_cast<unsigned>(gameId)];
#ifndef OAT_TREYARCH_ONLY
    assert(result);
#endif

    return result;
}
