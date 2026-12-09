#include "DefaultProfiles.h"
#include "NightIdea.h"

#include <cstdio>

namespace ayx::idea
{
    const char* defaultProfilesText (int& size)
    {
        size = NightIdea::idea_profiles_jsonSize;
        return NightIdea::idea_profiles_json;
    }

    const Profiles& defaultProfiles()
    {
        static const Profiles p = []
        {
            Profiles pr;
            int size = 0;
            const char* text = defaultProfilesText (size);
            std::string err;
            if (! pr.load (std::string_view (text, static_cast<size_t> (size)), &err))
                std::fprintf (stderr, "IDEA: Profile fehlerhaft: %s\n", err.c_str());
            return pr;
        }();
        return p;
    }
}
