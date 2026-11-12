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
class DisplayClass;
class FacingClass;
class FootClass;
class HouseClass;
class ObjectClass;
class SuperClass;
class TechnoClass;
class TechnoTypeClass;
struct StorageClass;

namespace Seam {

// 0x6CB920 SuperClass::ClickFire(bool, CellStruct const &): fires the
// weapon at the cell (the Lightning Storm warning and the rest, then
// SuperClass::Launch 0x6CC390, 6,835 bytes). Called by
// HouseClass::Fire_SW (0x4FAE50).
bool SuperClass_ClickFire(SuperClass * self, bool isPlayer, CellStruct const & cell);

// 0x4AA050 DisplayClass::MapCellVisibility(CellStruct *, HouseClass *)
// (slot 39, YRpp's name): maps the cell at `cell` for `house` and works out
// the shroud pictures of it and its eight neighbours (TacticalClass::
// GetOcclusion), mapping a neighbour left uncovered through the same slot.
// Called on the display (0x87F7E8) by MapClass::ClearShroud (0x577F30) for
// every cell.
bool DisplayClass_MapCellVisibility(DisplayClass * self, CellStruct const * cell, HouseClass * house);

// 0x4CB150 and 0x4CB1A0 Math::sin and Math::cos of a float (?): the
// argument times 2607.5945 (0x8223B0 / 0x8223B4), truncated (_ftol), indexes
// the float table at 0x84F084 (the cosine a quarter turn on, +0x800). A
// float on the stack, the answer in st(0). Called for every pixel by
// ChronoScreenEffect::DrawTwist (0x53BBA0) and DrawTwist565 (0x53C0A0),
// the cosine first.
float Math_SinF(float radians);
float Math_CosF(float radians);

// 0x481A00 CellClass::CollectCrate(FootClass *): the crate (and the other
// things a vehicle picks up) in the cell, collected by `foot` (1,169
// bytes); false when the object may not enter. Called by
// DriveLocomotionClass::Force_Track (0x4B0C40) and ShipLocomotionClass::
// Force_Track (0x6A0310) on the cell of the coordinate.
bool CellClass_CollectCrate(CellClass * self, FootClass * foot);

// 0x485080 CellClass::GetContentTopHeight() const (?): the floor height at
// the cell's centre (0x47B3A0) plus, while the flag at 0xA8E9A0 is set,
// the height of the first building in the cell (its type's slot 31, the
// third dword), or else 85 when a techno stands there (0x47C3D0). Called
// by JumpjetLocomotionClass::Ground_Height_Ahead (0x54D820) for the cell
// under the jumpjet and the one ahead.
int CellClass_GetContentTopHeight(CellClass const * self);

// 0x4C9530 FacingClass::Remaining() const (?): the turn still to make,
// DesiredFacing less the facing now (Current, 0x4C93D0, in line) as 16
// bits, the padding word DesiredFacing's; written through `result`, which
// is answered. Called by JumpjetLocomotionClass::Process_Cruising
// (0x54BFF0) on the jumpjet's facing.
DirStruct * FacingClass_Remaining(FacingClass const * self, DirStruct * result);

// 0x481130 CellClass::IsSpotFree(int, bool) const (?): false for spots 0
// and 1; else whether the spot's bit (1 << spot, as a byte) is clear in
// OccupationFlags (+0x124), or in AltOccupationFlags (+0x128) with `alt`.
// Called by JumpjetLocomotionClass::Process_Descending (0x54C550) for the
// destination's spot, `alt` set over a bridge head.
bool CellClass_IsSpotFree(CellClass const * self, int spot, bool alt);

} // namespace Seam
