#include "IZoneLoaderFactory.h"

#ifndef OAT_TREYARCH_ONLY
#include "Game/IW3/ZoneLoaderFactoryIW3.h"
#include "Game/IW4/ZoneLoaderFactoryIW4.h"
#include "Game/IW5/ZoneLoaderFactoryIW5.h"
#include "Game/QOS/ZoneLoaderFactoryQOS.h"
#endif
#include "Game/T4/ZoneLoaderFactoryT4.h"
#include "Game/T5/ZoneLoaderFactoryT5.h"
#include "Game/T6/ZoneLoaderFactoryT6.h"

#include <cassert>

const IZoneLoaderFactory* IZoneLoaderFactory::GetZoneLoaderFactoryForGame(GameId game)
{
    static const IZoneLoaderFactory* zoneCreators[]{
#ifndef OAT_TREYARCH_ONLY
        new IW3::ZoneLoaderFactory(),
        new IW4::ZoneLoaderFactory(),
        new IW5::ZoneLoaderFactory(),
        new QOS::ZoneLoaderFactory(),
#else
        nullptr,
        nullptr,
        nullptr,
        nullptr,
#endif
        new T4::ZoneLoaderFactory(),
        new T5::ZoneLoaderFactory(),
        new T6::ZoneLoaderFactory(),
    };
    static_assert(std::extent_v<decltype(zoneCreators)> == static_cast<unsigned>(GameId::COUNT));

    assert(static_cast<unsigned>(game) < static_cast<unsigned>(GameId::COUNT));
    const auto* result = zoneCreators[static_cast<unsigned>(game)];
#ifndef OAT_TREYARCH_ONLY
    assert(result);
#endif

    return result;
}
