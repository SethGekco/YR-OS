#pragma once

// Not game functions: the forwarding seams of the flight pass (wave 13a;
// AGENTS.md, runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another agent's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature (a
// reference parameter travels as a pointer). When the owner converts the
// function, the forwarder's callers call the real member and the forwarder
// goes.

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

class AbstractClass;
class BuildingClass;
class BuildingTypeClass;
class FootClass;
class MapClass;
class TechnoClass;

namespace Seam {

// 0x4AA440 MapClass::PickCellOnEdge(CellStruct &, Edge, CellStruct const &,
// CellStruct const &, SpeedType, bool, MovementZone) const (1,771 bytes,
// YRpp's name; MapClass does not declare it): a cell on the map's `edge`
// for an object of that speed type, written to `buffer`, whose address is
// the answer; the zero cell (0x889E68) when there is none. Called by
// AircraftClass::Mission_Retreat, Mission_SpyPlaneApproach and
// Mission_SpyPlaneOverfly (edge, zero cell twice, Winged (4), true, 0).
CellStruct * MapClass_PickCellOnEdge(MapClass const * self, CellStruct * buffer, int edge, CellStruct const * current,
	CellStruct const * fallback, int speedType, bool validate, int zone);

// 0x4DDC60 FootClass::IsLandZoneClear(AbstractClass *) (slot 340, 382
// bytes, YRpp's name; FootClass does not declare the slot, and no class
// overrides it): whether the object may land on `destination`. Called by
// FlyLocomotionClass::Process_Landing_Takeoff, AircraftClass::
// Good_Landing_Spot and AircraftClass::Mission_Unload.
bool FootClass_IsLandZoneClear(FootClass * self, AbstractClass * destination);

// 0x4D6AA0 FootClass::Mission_AreaGuard() (slot 136, 1,732 bytes; FootClass
// does not declare the slot): the area-guard mission of a foot object.
// Called by AircraftClass::Mission_AreaGuard for an aircraft away from its
// flight level, without a target.
int FootClass_Mission_AreaGuard(FootClass * self);

// 0x4DF040 FootClass::TryNearestDockBuilding(TypeList<BuildingTypeClass *> *,
// int, int) const (slot 330, 129 bytes, YRpp's name; FootClass does not
// declare the slot): the nearest building of those types to dock at,
// asked type by type (slot 331); null when none. Called by
// AircraftClass::TryNearestDockBuilding (its second argument always 0).
BuildingClass * FootClass_TryNearestDockBuilding(FootClass const * self, DynamicVectorClass<BuildingTypeClass *> const * types,
	int unknown2, int unknown3);

// 0x709480 TechnoClass::Look_For_Target() (?) (93 bytes, named by
// behavior): when the object may look for a target (0x709290) the frame
// is stamped at +0x4FC and a target is sought around where it is (slot
// 231 with its coordinates); true when one was found, and a target other
// than the one before sets the byte at +0x50C. Called by
// TeleportLocomotionClass::Warp_Timer_AI.
bool TechnoClass_Look_For_Target(TechnoClass * self);

} // namespace Seam
