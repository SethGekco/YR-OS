#include "locomotion/classfactory.h"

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

// The eleven instantiations the executable has (their addresses are
// marked on the template's bodies in classfactory.h).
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
