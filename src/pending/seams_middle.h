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

// 0x4265B0 (?) the facing from one position to another (99 bytes; the
// table atan2 0x4CAE30 of from.Y - to.Y over to.X - from.X, less pi/2,
// times -65536/(2 pi), truncated), written through `result`, which is
// answered. Called by FlyLocomotionClass::Fly_Toward (0x4CEFB0) twice.
DirStruct * Direction_Between(DirStruct * result, CoordStruct const * from, CoordStruct const * to);

// 0x6B0880 (?) SlaveManagerClass, 416 bytes (a thiscall of two stack
// arguments, ret 8): whether `cell` is where the manager's slaves go home
// to: the cell of the manager's owner (+0x24), or for a building owner the
// cell beside its foundation (0x6B0690) when that cell holds the owner.
// `slave` is the asking infantry (or null). Called by
// WalkLocomotionClass::Set_Head_To_Coord (0x75C240) for a slave heading
// into its master's cell.
bool SlaveManagerClass_sub_6B0880(SlaveManagerClass * self, InfantryClass * slave, CellClass * cell);

} // namespace Seam
