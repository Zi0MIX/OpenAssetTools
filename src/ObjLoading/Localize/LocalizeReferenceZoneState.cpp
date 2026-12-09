#include "LocalizeReferenceZoneState.h"

void LocalizeReferenceZoneState::AddReference(const std::string& key, const std::string& location)
{
    if (key.empty())
        return;

    m_references.try_emplace(key, location);
}
