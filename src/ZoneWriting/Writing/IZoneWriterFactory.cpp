#include "IZoneWriterFactory.h"

#ifndef OAT_TREYARCH_ONLY
#include "Game/IW3/ZoneWriterFactoryIW3.h"
#include "Game/IW4/ZoneWriterFactoryIW4.h"
#include "Game/IW5/ZoneWriterFactoryIW5.h"
#include "Game/QOS/ZoneWriterFactoryQOS.h"
#endif
#include "Game/T4/ZoneWriterFactoryT4.h"
#include "Game/T5/ZoneWriterFactoryT5.h"
#include "Game/T6/ZoneWriterFactoryT6.h"

#include <cassert>

const IZoneWriterFactory* IZoneWriterFactory::GetZoneWriterFactoryForGame(GameId game)
{
    static const IZoneWriterFactory* zoneCreators[]{
#ifndef OAT_TREYARCH_ONLY
        new IW3::ZoneWriterFactory(),
        new IW4::ZoneWriterFactory(),
        new IW5::ZoneWriterFactory(),
        new QOS::ZoneWriterFactory(),
#else
        nullptr,
        nullptr,
        nullptr,
        nullptr,
#endif
        new T4::ZoneWriterFactory(),
        new T5::ZoneWriterFactory(),
        new T6::ZoneWriterFactory(),
    };
    static_assert(std::extent_v<decltype(zoneCreators)> == static_cast<unsigned>(GameId::COUNT));

    assert(static_cast<unsigned>(game) < static_cast<unsigned>(GameId::COUNT));
    const auto* result = zoneCreators[static_cast<unsigned>(game)];
#ifndef OAT_TREYARCH_ONLY
    assert(result);
#endif

    return result;
}
