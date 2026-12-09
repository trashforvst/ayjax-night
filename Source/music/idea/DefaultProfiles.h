#pragma once

#include "Profiles.h"

// Die eingebetteten Stil-Profile (idea_profiles.json). Einmal geladen, danach geteilt.
namespace ayx::idea
{
    const Profiles& defaultProfiles();
    const char* defaultProfilesText (int& size);
}
