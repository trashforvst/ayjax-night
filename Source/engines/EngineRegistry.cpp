#include "Engine.h"
#include "BellEngine.h"
#include "PluckEngine.h"
#include "PadEngine.h"
#include "AirEngine.h"

namespace ayx
{
    std::unique_ptr<Engine> makeEngine (EngineType t)
    {
        switch (t)
        {
            case EngineType::Bell:     return std::make_unique<BellEngine>();
            case EngineType::Pluck:    return std::make_unique<PluckEngine>();
            case EngineType::Pad:      return std::make_unique<PadEngine>();
            case EngineType::Air:      return std::make_unique<AirEngine>();
            case EngineType::NumTypes: break;
        }
        return std::make_unique<BellEngine>();
    }
}
