// BuildingLightClass's logic frame (wave 18, lower range).

#include "buildinglight/buildinglightclass.h"

#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "graphics/matrix3dmath.h"
#include "house/houseclass.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/cellcoords.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "trigger/tagclass.h"

namespace {

// The table square root (0x4CAC40) of the sum of the three squares, in
// the x87 order the light's code uses (first + second, then + third),
// truncated (0x7C5F00).
int Distance(int first, int second, int third)
{
	double const a = static_cast<double>(first);
	double const b = static_cast<double>(second);
	double const c = static_cast<double>(third);
	double sum = FPU::Chop_Add(FPU::Chop_Multiply(a, a), FPU::Chop_Multiply(b, b));
	sum = FPU::Chop_Add(sum, FPU::Chop_Multiply(c, c));
	return FPU::Ftol(Math::sqrt(sum));
}

// `centre` plus (`end` - `centre`) turned by `angle` about Z: the offset
// is made floats (fild, fstp DWORD), turned (MakeIdentity 0x5AE860,
// RotateZ 0x5AF1A0 with the angle as a float, MatrixApply 0x5AFB80), and
// each axis is the centre's int plus the float, truncated.
CoordStruct Turned(CoordStruct const & centre, CoordStruct const & end, double angle)
{
	Matrix3D matrix;
	Matrix3D_MakeIdentity(&matrix);
	Matrix3D_RotateZ(&matrix, FPU::Chop_To_Float(angle));
	Vector3D<float> const offset{
		FPU::Chop_To_Float(static_cast<double>(end.X - centre.X)),
		FPU::Chop_To_Float(static_cast<double>(end.Y - centre.Y)),
		FPU::Chop_To_Float(static_cast<double>(end.Z - centre.Z)),
	};
	Vector3D<float> turned;
	Matrix3D_MatrixApply(&turned, &matrix, &offset);
	return CoordStruct{
		FPU::Ftol(FPU::Chop_Add(static_cast<double>(centre.X), static_cast<double>(turned.X))),
		FPU::Ftol(FPU::Chop_Add(static_cast<double>(centre.Y), static_cast<double>(turned.Y))),
		FPU::Ftol(FPU::Chop_Add(static_cast<double>(centre.Z), static_cast<double>(turned.Z))),
	};
}

constexpr double TwoPi = 6.283185307179586; // 0x7E3CC0

} // namespace

// gamemd 0x4361D0 BuildingLightClass::Update()
void BuildingLightClass::Update()
{
	if (OwnerObject == nullptr || !OwnerObject->IsAlive) { // +0xE4, +0x90
		UnInit(); // slot 62
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): a unit's light shines straight ahead.
		if (Library::Gamma1::Aim_Spotlight(this)) {
			return;
		}
	}
	RulesClass const & rules = *RulesClass::Instance; // 0x8871E0
	CoordStruct place = Location; // +0x9C
	switch (BehaviourMode) { // +0xDC
	case SpotlightBehaviour::Sweep: {
		double const speed = FPU::Chop_Add(Acceleration, Speed); // +0xD0, +0xB0
		Speed = speed;
		if (Direction) { // +0xD8
			if (speed > rules.SpotlightAngle * 0.5) { // +0x7A0; exact
				// Past the middle: easing off, turned around below zero.
				Acceleration = FPU::Chop_Subtract(Acceleration, rules.SpotlightAcceleration); // +0x798
				if (Acceleration < 0.0) {
					Acceleration = 0.0;
					Direction = false;
				}
			} else if (Acceleration < rules.SpotlightSpeed) { // +0x790
				Acceleration = FPU::Chop_Add(rules.SpotlightAcceleration, Acceleration);
			}
		} else {
			if (speed < rules.SpotlightAngle * -0.5) {
				Acceleration = FPU::Chop_Add(rules.SpotlightAcceleration, Acceleration);
				if (Acceleration > 0.0) {
					Acceleration = 0.0;
					Direction = true;
				}
			} else if (-rules.SpotlightSpeed < Acceleration) {
				Acceleration = FPU::Chop_Subtract(Acceleration, rules.SpotlightAcceleration);
			}
		}
		place = Turned(Origin, Destination, Speed); // +0xB8, +0xC4
		break;
	}
	case SpotlightBehaviour::Circle: {
		CoordStruct const centre = OwnerObject->Location;
		double const speed = FPU::Chop_Add(rules.SpotlightSpeed * 4.0, Speed); // 0x7E3CC8; exact product
		Speed = speed;
		if (speed > TwoPi) {
			Speed = FPU::Chop_Subtract(speed, TwoPi);
		}
		place = Turned(centre, Destination, Speed);
		break;
	}
	case SpotlightBehaviour::Follow: {
		ObjectClass * const followed = FollowingObject; // +0xE0
		bool keep = false;
		if (followed != nullptr && followed->IsAlive) {
			CoordStruct homeBuffer;
			CoordStruct const * const home = OwnerObject->GetCoords(&homeBuffer); // slot 18
			CoordStruct thereBuffer;
			CoordStruct const * const there = followed->GetCoords(&thereBuffer);
			int const distance = Distance(there->X - home->X, there->Z - home->Z, there->Y - home->Y);
			keep = distance < rules.SpotlightMovementRadius; // +0x788
		}
		if (keep) {
			CoordStruct const from = Location;
			CoordStruct const to = followed->Location;
			LerpCoords(&place, &from, &to, 0.25f); // 0x75F540
		} else {
			SetBehaviour(SpotlightBehaviour::Sweep); // 0x436BE0
			// The executable then puts the light at three stack words this
			// path never writes; C++ cannot reproduce them, so the default
			// leaves `place` the light's Location too.
			if constexpr (Fixes::Enabled) {
				// FIX SpotlightFollowLostPlace: the executable puts the light
				// at an uninitialized stack coordinate for this frame
				// (garbage C++ cannot reproduce); this keeps it where it is
				// (the next frame sweeps from Origin as before).
				place = Location;
			}
		}
		break;
	}
	default:
		break;
	}
	SetLocation(place); // slot 109

	BuildingClass * const building = OwnerObject->WhatAmI() == AbstractType::Building // slot 11
		? static_cast<BuildingClass *>(OwnerObject)
		: nullptr;
	if (BehaviourMode != SpotlightBehaviour::Sweep || building == nullptr || !building->IsAlive
		|| !building->IsPowerOnline() || building->AttachedTag == nullptr) { // slot 212; +0x34
		return;
	}
	bool seen = false;
	CellStruct centre;
	GetMapCoords(&centre); // slot 110
	int const stray = GetStrayStep(); // 0x436E80 in line
	int const radius = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(stray), 5.973333333333333)) // 0x7E3A98
		+ 30 + rules.SpotlightRadius; // +0x7A8
	HouseClass * const house = OwnerObject->Owner; // +0x21C
	for (int dx = -1; dx < 2; ++dx) {
		for (int dy = -1; dy < 2; ++dy) {
			CellStruct const at{static_cast<short>(centre.X + dx), static_cast<short>(centre.Y + dy)};
			for (ObjectClass * object = MapClass::Instance.GetCellAt(at)->FirstObject; object != nullptr; // 0x5657A0; +0xE4
				 object = object->NextObject) { // +0x30
				if (object->WhatAmI() != AbstractType::Unit && object->WhatAmI() != AbstractType::Infantry) {
					continue;
				}
				if (house->IsAlliedWith(object)) { // 0x4F9A90
					continue;
				}
				CoordStruct buffer;
				CoordStruct const * const there = object->GetCoords(&buffer); // slot 18
				if (Distance(there->Z - Location.Z, there->Y - Location.Y, there->X - Location.X) < radius) {
					seen = true;
				}
			}
		}
	}
	if (seen) {
		// The cell is the word pair at 0x89C4F0, which only its static
		// initializer (0x4357B0) writes: the zero cell.
		building->AttachedTag->RaiseEvent(0x23, building, CellStruct{0, 0}, false, nullptr); // 0x6E53A0
		if constexpr (Library::Points) {
			// LIBRARY Gamma12 trigger event 66 (Ares 3.0).
			Library::Gamma12::Raise_Spotlight(building);
		}
	}
}
