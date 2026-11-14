#pragma once

// Not game functions: the middle range's forwarding seams (AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another range's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature. When
// the owner converts the function, the forwarder's callers call the real
// member and the forwarder goes.

#include "abstract/abstractclass.h"
#include "core/basicstructures.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class AbstractClass;
class AnimClass;
class BuildingClass;
class CaptureManagerClass;
class CellClass;
class FacingClass;
class FootClass;
class HouseClass;
class InfantryClass;
class ObjectClass;
class SlaveManagerClass;
class SuperClass;
class TechnoClass;
class TechnoTypeClass;
struct StorageClass;

namespace Seam {

// 0x481A00 CellClass::CollectCrate(FootClass *): the crate (and the other
// things a vehicle picks up) in the cell, collected by `foot` (1,169
// bytes); false when the object may not enter. Called by
// DriveLocomotionClass::Force_Track (0x4B0C40) and ShipLocomotionClass::
// Force_Track (0x6A0310) on the cell of the coordinate.
bool CellClass_CollectCrate(CellClass * self, FootClass * foot);

// ::Direction_Between (0x4265B0, converted in wave 14a): a forwarder for
// FlyLocomotionClass::Fly_Toward (0x4CEFB0), which asks it twice; that
// caller can call the function directly.
DirStruct * Direction_Between(DirStruct * result, CoordStruct const * from, CoordStruct const * to);

// SlaveManagerClass::IsHomeCell (0x6B0880, converted in wave 14a): a
// forwarder for WalkLocomotionClass::Set_Head_To_Coord (0x75C240), which
// asks it for a slave heading into its master's cell; that caller can
// call the method directly.
bool SlaveManagerClass_sub_6B0880(SlaveManagerClass * self, InfantryClass * slave, CellClass * cell);

} // namespace Seam
