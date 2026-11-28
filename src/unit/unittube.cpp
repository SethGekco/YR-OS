#include "unit/unitclass.h"

#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "cell/cellclass.h"
#include "facing/facingclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/structures.h"
#include "tube/tubeclass.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

#include <vector>

namespace {

// The step `index` of `tube`: the table's word, unchecked. Quirk kept:
// index 100 is the word after the table, the step count. An index outside
// the object (negative, once the signed char wrapped, or past 100) reads
// whatever memory lies there (see FIX UnitTubeFaceIndex in UpdateTube).
int Face_At(TubeClass const & tube, int index)
{
	if constexpr (Fixes::Enabled) {
		if (index < 0 || index > 100) {
			return -1; // FIX UnitTubeFaceIndex
		}
	}
	if (index == 100) {
		return tube.FaceCount; // +0x1C0, the word after the table
	}
	return (&tube.Faces[0])[index]; // +0x30, unchecked
}

// A cell's centre in leptons at height 0.
CoordStruct Cell_Centre(CellStruct const & cell)
{
	return CoordStruct{cell.X * 256 + 0x80, cell.Y * 256 + 0x80, 0};
}

// The length of a step in `face`'s direction: 256 straight, 256 * sqrt(2)
// diagonally (an odd face). The doubles at 0x7E1710 and 0x7EB5B8.
double Step_Length(int face)
{
	return face % 2 != 0 ? 0x1.6a09e667f3bcdp+8 : 256.0;
}

// `from` moved `way` leptons in `direction` (DirStruct units, signed),
// rising `climb` per step of `stepLength`: the x87 sequence of both
// moving branches, chopped to 53 bits. The angle is (raw - 0x3FFF) times
// -2 pi / 65536 (0x7E2810); y goes against the sine, x with the cosine.
CoordStruct Move_Toward(CoordStruct const & from, int direction, int way, int climb, double stepLength)
{
	double const angle = FPU::Chop_Multiply(static_cast<double>(direction - 0x3FFF), -0x1.9222d989f5e57p-14);
	double const length = static_cast<double>(way);
	int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(from.Y), FPU::Chop_Multiply(Math::sin(angle), length)));
	int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), length), static_cast<double>(from.X)));
	double rise = FPU::Chop_Divide(length, stepLength);
	rise = FPU::Chop_Multiply(rise, static_cast<double>(climb));
	int const z = FPU::Ftol(FPU::Chop_Add(rise, static_cast<double>(from.Z)));
	return CoordStruct{x, y, z};
}

} // namespace

// gamemd 0x7359F0 UnitClass::UpdateTube()
void UnitClass::UpdateTube()
{
	// FIX UnitTubeFaceIndex: the executable reads the step at any index
	// unchecked, memory outside the tube for a negative one or one past
	// 100 (garbage C++ cannot reproduce); this reads -1, the tube's end,
	// there (Face_At).
	// The tubes indexed unchecked (the caller only asks for TubeIndex 0 or
	// more).
	if constexpr (Fixes::Enabled) {
		// FIX UnitTubeIndexBound: the executable reads the tube at any
		// TubeIndex unchecked; this does nothing for one past the tubes.
		if (TubeIndex < 0 || TubeIndex >= TubeClass::Array.Count) { // +0x684
			return;
		}
	}
	TubeClass const & tube = *TubeClass::Array.Items[TubeIndex];

	if (Face_At(tube, TubeFaceIndex) != -1) { // +0x685
		CoordStruct here;
		GetCoords(&here); // slot 18
		int const distance = Math::Length(here - CurrentTunnelCoords); // +0x568; 0x437160, 0x41C380
		DirStruct heading;
		GetCoords(&here);
		Direction_Between(&heading, here, CurrentTunnelCoords); // 0x4265B0
		int const speed = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(Type->Speed), 1.5)); // +0x6C4, +0x678; 0x7E48F0
		// The height the tube climbs, shared evenly among its steps.
		int const enter = MapClass::Instance.GetZPos(Cell_Centre(tube.EnterCell)); // +0x24; 0x578080
		int const exit = MapClass::Instance.GetZPos(Cell_Centre(tube.ExitCell));   // +0x28
		// A tube of no steps divides by zero (an integer divide fault).
		int climb = 0;
		if constexpr (Fixes::Enabled) {
			// FIX UnitTubeNoSteps: the executable divides the climb by a
			// step count of 0 (an integer divide fault); this climbs
			// nothing then.
			climb = tube.FaceCount != 0 ? (exit - enter) / tube.FaceCount : 0; // +0x1C0
		} else {
			climb = (exit - enter) / tube.FaceCount; // +0x1C0, idiv
		}

		if (distance > speed) {
			// Not there yet: the whole frame's way toward the point.
			int const face = Face_At(tube, TubeFaceIndex);
			SetLocation(Move_Toward(Location, static_cast<short>(heading.Raw), speed, climb, Step_Length(face))); // +0x9C; slot 109
			return;
		}

		// There: put on the point, onto the next step.
		++TubeFaceIndex;
		int const face = Face_At(tube, TubeFaceIndex);
		SetLocation(CurrentTunnelCoords); // slot 109
		if (face != -1) {
			// The point moves one cell toward the step's direction (the
			// difference between the two cells' centres; the height climbs
			// one share).
			Point2D const & offset = Unsorted::AdjacentCoord[face & 7]; // 0x89F6D8
			CoordStruct const next{CurrentTunnelCoords.X + offset.X, CurrentTunnelCoords.Y + offset.Y, CurrentTunnelCoords.Z}; // 0x41C230
			CoordStruct from;
			MapClass::Instance.GetTargetCell(Point2D{CurrentTunnelCoords.X, CurrentTunnelCoords.Y})->GetCellCoords(&from); // 0x565730, 0x480A30
			CoordStruct to;
			MapClass::Instance.GetTargetCell(Point2D{next.X, next.Y})->GetCellCoords(&to);
			CurrentTunnelCoords.X += to.X - from.X;
			CurrentTunnelCoords.Y += to.Y - from.Y;
			CurrentTunnelCoords.Z += climb; // +0x570
			// The rest of the frame's way toward the new point.
			GetCoords(&here);
			Direction_Between(&heading, here, CurrentTunnelCoords);
			SetLocation(Move_Toward(Location, static_cast<short>(heading.Raw), speed - distance, climb, Step_Length(face)));
			return;
		}
	}

	// The end of the tube: out once nobody stands in the unit's cell.
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y});
	if (cell->FirstObject != nullptr) { // +0xE4
		// Everybody there, listed first (a DynamicVectorClass growing by
		// 10, 0x4D0440) since scattering changes the cell's list.
		std::vector<ObjectClass *> standing;
		for (ObjectClass * object = cell->FirstObject; object != nullptr; object = object->NextObject) { // +0x30
			standing.push_back(object);
		}
		for (ObjectClass * object : standing) {
			AbstractType const kind = object->WhatAmI(); // slot 11, asked again for a non-vehicle
			if (kind != AbstractType::Unit && kind != AbstractType::Infantry) {
				continue;
			}
			LocomotionClass * const locomotor = static_cast<FootClass *>(object)->Locomotor; // +0x674
			if constexpr (Fixes::Enabled) {
				// FIX UnitTubeNoLocomotor: the executable raises a COM error
				// (0x7DC720, E_POINTER) for a foot without a locomotor; this
				// takes such a foot as not moving.
				if (locomotor == nullptr) {
					object->Scatter(CoordStruct{0, 0, 0}, true, true);
					continue;
				}
			}
			if (locomotor == nullptr) {
				ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
			}
			if (!locomotor->Is_Moving()) { // ILocomotion slot 4
				object->Scatter(CoordStruct{0, 0, 0}, true, true); // slot 93
			}
		}
		SetSpeedPercentage(0.0); // slot 337
		return;
	}

	CellStruct const exitCell = tube.ExitCell; // +0x28
	SetLocation(CoordStruct{exitCell.X * 256 + 0x80, exitCell.Y * 256 + 0x80, CurrentTunnelCoords.Z});
	TubeIndex = -1;
	Mark(MarkType::Down); // slot 73
	if (Destination == cell) { // +0x5A4
		Scatter(CoordStruct{0, 0, 0}, true, true);
	}
	unknown_bool_68B = true; // +0x68B
	UpdatePosition(2);       // slot 99
	SetSpeedPercentage(1.0);
	TubeClass const * const outlet = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y})->GetTunnel(); // 0x484F20
	if (outlet != nullptr) {
		// Away from the tube: the exit face turned half round. The upper
		// word is the stack slot's, which last held the exit cell's Y.
		DirStruct facing;
		facing.Raw = static_cast<unsigned short>((outlet->ExitFace << 13) - 0x8000); // +0x2C
		facing.Padding = static_cast<unsigned short>(exitCell.Y);
		PrimaryFacing.SetCurrent(facing); // +0x388; 0x4C9300
	}
}
