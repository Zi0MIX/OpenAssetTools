#include "MenuConversionZoneStateT5.h"

using namespace T5;

void MenuConversionZoneState::AddLoadedFile(std::string loadedFileName, LoadedMenuFile loadedFile)
{
    m_menus_by_filename.emplace(std::move(loadedFileName), std::move(loadedFile));
}
