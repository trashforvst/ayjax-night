#include "Engine.h"
#include "BellEngine.h"
#include "PluckEngine.h"
#include "PadEngine.h"
#include "AirEngine.h"
#include "KeysEngine.h"
#include "VoxEngine.h"
#include "GrainEngine.h"
#include "TineEngine.h"
#include "BodyEngine.h"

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
            case EngineType::Keys:     return std::make_unique<KeysEngine>();
            case EngineType::Vox:      return std::make_unique<VoxEngine>();
            case EngineType::Grain:    return std::make_unique<GrainEngine>();
            case EngineType::Tine:     return std::make_unique<TineEngine>();
            case EngineType::Body:     return std::make_unique<BodyEngine>();
            case EngineType::NumTypes: break;
        }
        return std::make_unique<BellEngine>();
    }
}
