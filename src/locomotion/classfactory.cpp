#include "locomotion/classfactory.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "locomotion/drivelocomotionclass.h"
#include "locomotion/droppodlocomotionclass.h"
#include "locomotion/flylocomotionclass.h"
#include "locomotion/hoverlocomotionclass.h"
#include "locomotion/jumpjetlocomotionclass.h"
#include "locomotion/mechlocomotionclass.h"
#include "locomotion/rocketlocomotionclass.h"
#include "locomotion/shiplocomotionclass.h"
#include "locomotion/teleportlocomotionclass.h"
#include "locomotion/tunnellocomotionclass.h"
#include "locomotion/walklocomotionclass.h"
#include "spawn/spawnmanagerclass.h"

// The eleven locomotors' instantiations (their addresses are marked on
// the template's bodies in classfactory.h).
template class TClassFactory<DriveLocomotionClass>;
template class TClassFactory<JumpjetLocomotionClass>;
template class TClassFactory<HoverLocomotionClass>;
template class TClassFactory<RocketLocomotionClass>;
template class TClassFactory<TunnelLocomotionClass>;
template class TClassFactory<WalkLocomotionClass>;
template class TClassFactory<DropPodLocomotionClass>;
template class TClassFactory<FlyLocomotionClass>;
template class TClassFactory<TeleportLocomotionClass>;
template class TClassFactory<MechLocomotionClass>;
template class TClassFactory<ShipLocomotionClass>;

// The three flight classes' (wave 13a).
SpawnManagerClass * TClassFactory_Make<SpawnManagerClass>::Make()
{
	return GameNew<SpawnManagerClass>(SpawnManagerClass::Registered{});
}

AircraftTypeClass * TClassFactory_Make<AircraftTypeClass>::Make()
{
	return GameNew<AircraftTypeClass>(static_cast<char const *>(nullptr));
}

AircraftClass * TClassFactory_Make<AircraftClass>::Make()
{
	return GameNew<AircraftClass>(static_cast<AircraftTypeClass *>(nullptr), static_cast<HouseClass *>(nullptr));
}

template class TClassFactory<SpawnManagerClass>;
template class TClassFactory<AircraftTypeClass>;
template class TClassFactory<AircraftClass>;
