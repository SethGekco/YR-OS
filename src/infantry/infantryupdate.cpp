// InfantryClass's per-frame update (wave 21a, foundation pass): the helpers
// Update (slot 23, 0x51BAB0) calls, read in their disassembly, and Update
// itself.
#include "infantry/infantryclass.h"

#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/structures.h"
#include "saveload/classids.h"
#include "scenario/scenarioclass.h"
#include "spawn/slavemanagerclass.h"
#include "team/teamclass.h"
#include "temporal/temporalclass.h"
#include "types/weapontypeclass.h"
#include "runtime/math.h"
#include "trigger/tagclass.h"
#include "tube/tubeclass.h"

#include <cstdlib>
#include <vector>

namespace {

// The zero position (0xA8F200), which Scatter is handed as "from nowhere".
CoordStruct Nowhere()
{
	return CoordStruct{InitialValues::g_a8f200, InitialValues::g_a8f204, InitialValues::g_a8f208};
}

bool IsNowhere(CoordStruct const & coords)
{
	return coords.X == InitialValues::g_a8f200 && coords.Y == InitialValues::g_a8f204
		&& coords.Z == InitialValues::g_a8f208;
}

// The soldier's locomotor through the executable's interface holder
// (+0x674): an empty one raises _com_issue_error(E_POINTER) (0x7DC720,
// runtime/comerror) before the call, as ComHolder's operator-> does.
template<class T>
T * Held(T * held)
{
	if (held == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
	}
	return held;
}

// Whether the locomotor moves (ILocomotion slot 4). A missing locomotor
// is _com_issue_error(E_POINTER) (0x7DC720) in the executable.
bool LocomotorMoves(ILocomotion * locomotor)
{
	if constexpr (Fixes::Enabled) {
		// FIX InfantryNullLocomotor, the executable raises a COM error
		// (0x7DC720 with E_POINTER: a C++ exception nothing in the game
		// catches) for a soldier without a locomotor, or whose locomotor
		// does not answer the interface asked for; this takes no locomotor
		// as one that does not move (no class, nothing done).
		if (locomotor == nullptr) {
			return false;
		}
	}
	return Held(locomotor)->Is_Moving();
}

// The distance from `to` to `from` (0x41C230 then 0x41C380).
int Apart(CoordStruct const & from, CoordStruct const & to)
{
	return Math::Length(Vector3D<int>(to.X - from.X, to.Y - from.Y, to.Z - from.Z));
}

// A coordinate's cell, rounded toward zero (the executable adds 0xFF to a
// negative value before the shift), kept as a short.
short CellOf(int leptons)
{
	return static_cast<short>((leptons + (leptons < 0 ? 0xFF : 0)) >> 8);
}

// The locomotor's class id through IPersist (0x45AEA0, asked only of a
// locomotor held; released by 0x4B4D50) compared with `id`. The executable
// raises a COM error: E_POINTER when there is no locomotor or no answer,
// else the failed query's result unless E_NOINTERFACE.
bool LocomotorIs(ILocomotion * const & locomotor, ClassID const & id)
{
	COM::IPersist * persist = nullptr;
	long result = 0;
	if (locomotor != nullptr) {
		result = LocomotionClass::AssignPersist(&persist, &locomotor);
	}
	bool same = false;
	bool asked = true;
	if constexpr (Fixes::Enabled) {
		asked = persist != nullptr; // FIX InfantryNullLocomotor, no answer is not `id`
	} else {
		// The holder's construction raises a failed query's result but
		// E_NOINTERFACE (0x80004002), its operator-> E_POINTER for no
		// answer (0x7DC720 both).
		if (static_cast<int>(result) < 0 && result != static_cast<long>(0x80004002u)) {
			ComSupport::Issue_Error(result);
		}
		Held(persist);
	}
	if (asked) {
		ClassID got;
		persist->GetClassID(&got); // IPersist slot 3
		same = Platform_SameId(got, id); // repe cmpsd over the 16 bytes
	}
	LocomotionClass::ReleaseHolder(&persist);
	return same;
}

// The tube helpers below are UnitClass::UpdateTube's (unit/unittube.cpp);
// the executable inlines the same sequences in both.

// The step `index` of `tube`: the table's word, read unbounded. Quirk
// kept: index 100 is the word after the table, the step count; an index
// outside the object (negative, once the signed char wrapped, or past
// 100) reads whatever lies there.
int Face_At(TubeClass const & tube, int index)
{
	if (index >= 0 && index < 100) {
		return tube.Faces[index]; // +0x30
	}
	if (index == 100) {
		return tube.FaceCount; // +0x1C0
	}
	if constexpr (Fixes::Enabled) {
		// FIX InfantryTubeFaceBound (see UpdateTube: the end of the tube)
		return -1;
	}
	return (&tube.Faces[0])[index]; // past the object: the executable's read, not its memory
}

// A cell's centre in leptons at height 0.
CoordStruct Cell_Centre(CellStruct const & cell)
{
	return CoordStruct{cell.X * 256 + 0x80, cell.Y * 256 + 0x80, 0};
}

// 256 straight, 256 * sqrt(2) diagonally (an odd face): 0x7E1710, 0x7EB5B8.
double Step_Length(int face)
{
	return face % 2 != 0 ? 0x1.6a09e667f3bcdp+8 : 256.0;
}

// `from` moved `way` leptons in `direction`, rising `climb` per step of
// `stepLength`, chopped to 53 bits (0x7E2810, 0x4CACB0, 0x4CAD00, ftol).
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

// gamemd 0x51B350 InfantryClass::UpdateTube() (?)
// Named after UnitClass::UpdateTube (0x7359F0), which it follows but for
// the speed (the type's, not half again), the way out (a free sub-position
// of the exit cell) and the speed after scattering. Update (0x51BAB0)
// calls it for a soldier in a tunnel.
void InfantryClass::UpdateTube()
{
	// The tubes are indexed unchecked (the caller only asks for TubeIndex 0
	// or more).
	if constexpr (Fixes::Enabled) {
		// FIX InfantryTubeIndexBound: the executable indexes the tubes with
		// TubeIndex unchecked; this does nothing for an index outside them.
		if (TubeIndex < 0 || TubeIndex >= TubeClass::Array.Count) { // +0x684; 0x8B413C
			return;
		}
	}
	TubeClass const & tube = *TubeClass::Array.Items[TubeIndex];

	// FIX InfantryTubeFaceBound: the executable reads the word at any index
	// of the tube's table (memory around the tube, which this layout cannot
	// reproduce); this reads an index outside the object as the end of the
	// tube, -1 (Face_At).
	if (Face_At(tube, TubeFaceIndex) != -1) { // +0x685
		CoordStruct here;
		GetCoords(&here); // slot 18
		int const distance = Math::Length(here - CurrentTunnelCoords); // +0x568; 0x437160, 0x41C380
		DirStruct heading;
		GetCoords(&here);
		Direction_Between(&heading, here, CurrentTunnelCoords); // 0x4265B0
		int const speed = Type->Speed; // +0x6C0; +0x678
		int const enter = MapClass::Instance.GetZPos(Cell_Centre(tube.EnterCell)); // +0x24; 0x578080
		int const exit = MapClass::Instance.GetZPos(Cell_Centre(tube.ExitCell));   // +0x28
		int climb = 0;
		if constexpr (Fixes::Enabled) {
			// FIX InfantryTubeNoSteps: the executable divides by a step count
			// of 0 (an integer divide fault); this climbs nothing.
			if (tube.FaceCount != 0) {
				climb = (exit - enter) / tube.FaceCount; // +0x1C0
			}
		} else {
			climb = (exit - enter) / tube.FaceCount; // +0x1C0
		}

		if (distance > speed) {
			int const face = Face_At(tube, TubeFaceIndex);
			SetLocation(Move_Toward(Location, static_cast<short>(heading.Raw), speed, climb, Step_Length(face))); // +0x9C; slot 109
			return;
		}

		// There: put on the point, onto the next step.
		++TubeFaceIndex;
		int const face = Face_At(tube, TubeFaceIndex);
		SetLocation(CurrentTunnelCoords);
		if (face != -1) {
			Point2D const & offset = Unsorted::AdjacentCoord[face & 7]; // 0x89F6D8
			CoordStruct const next{CurrentTunnelCoords.X + offset.X, CurrentTunnelCoords.Y + offset.Y, CurrentTunnelCoords.Z}; // 0x41C230
			CoordStruct from;
			MapClass::Instance.GetTargetCell(Point2D{CurrentTunnelCoords.X, CurrentTunnelCoords.Y})->GetCellCoords(&from); // 0x565730, 0x480A30
			CoordStruct to;
			MapClass::Instance.GetTargetCell(Point2D{next.X, next.Y})->GetCellCoords(&to);
			CurrentTunnelCoords.X += to.X - from.X;
			CurrentTunnelCoords.Y += to.Y - from.Y;
			CurrentTunnelCoords.Z += climb; // +0x570
			GetCoords(&here);
			Direction_Between(&heading, here, CurrentTunnelCoords);
			SetLocation(Move_Toward(Location, static_cast<short>(heading.Raw), speed - distance, climb, Step_Length(face)));
			return;
		}
	}

	// The end of the tube: out once the soldier's cell takes it
	// (IsCellOccupied, slot 107: no facing, level 0, no source, alt).
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y}); // 0x565730
	ObjectClass * const first = cell->FirstObject; // +0xE4, read before the question
	if (IsCellOccupied(cell, static_cast<FacingType>(-1), 0, nullptr, true) != 0) {
		// Everybody there (listed first, a DynamicVectorClass growing by
		// 10, 0x4D0440): a vehicle or soldier standing still scatters
		// (from the zero position, ignoring mission and destination); the
		// soldier waits (speed 0, slot 337).
		std::vector<ObjectClass *> standing;
		for (ObjectClass * object = first; object != nullptr; object = object->NextObject) { // +0x30
			standing.push_back(object);
		}
		for (ObjectClass * object : standing) {
			AbstractType const kind = object->WhatAmI(); // slot 11, asked again for a non-vehicle
			if (kind != AbstractType::Unit && kind != AbstractType::Infantry) {
				continue;
			}
			// A foot without a locomotor is a COM error in the executable
			// (FIX InfantryNullLocomotor: not moving).
			ILocomotion * const locomotor = static_cast<FootClass *>(object)->Locomotor; // +0x674
			if (!LocomotorMoves(locomotor)) { // ILocomotion slot 4
				object->Scatter(CoordStruct{0, 0, 0}, true, true); // slot 93
			}
		}
		SetSpeedPercentage(0.0);
		return;
	}

	// Out: at a free sub-position of the cell (0x481180, nothing ignored),
	// on the ground there; the locomotor told to go nowhere (slot 30 with
	// the zero position) and to stop its animation (slot 43); marked down,
	// its occupation bits set; scattered when the cell was its destination,
	// else at full speed; out of the tunnel, unknown_bool_68B set and
	// arrived (UpdatePosition(2)).
	CoordStruct const location = Location;
	CoordStruct out;
	CoordStruct placed = *cell->FindInfantrySubposition(&out, location, false, false, false);
	placed.Z = MapClass::Instance.GetZPos(placed); // 0x578080
	SetLocation(placed);
	// A missing locomotor is a COM error in the executable (FIX
	// InfantryNullLocomotor: skipped).
	if (!Fixes::Enabled || Locomotor != nullptr) {
		Held(Locomotor)->Force_Immediate_Destination(Nowhere()); // ILocomotion slot 30
		Held(Locomotor)->Stop_Movement_Animation();              // ILocomotion slot 43
	}
	Mark(MarkType::Down); // slot 73
	CoordStruct const now = Location;
	MarkAllOccupationBits(now); // slot 60
	if (Destination == cell) { // +0x5A4
		Scatter(CoordStruct{0, 0, 0}, true, true);
	} else {
		SetSpeedPercentage(1.0);
	}
	TubeIndex = -1;
	unknown_bool_68B = true; // +0x68B
	UpdatePosition(2);       // slot 99
}

// gamemd 0x5200B0 InfantryClass::UpdatePanic() (?)
// Named by behavior; Update (0x51BAB0) calls it.
void InfantryClass::UpdatePanic()
{
	if (PanicDurationLeft > 0) { // +0x6D4
		if (!Type->Fearless) { // +0x6C0; +0xEBC
			--PanicDurationLeft;
		}
		// Calmed down unarmed with no ammunition: the type's Ammo back.
		if (PanicDurationLeft == 0 && Ammo == 0 && IsArmed()) { // +0x2FC; slot 171
			Ammo = Type->Ammo; // +0x684
		}
		if (Crawling) { // +0x6DB
			// A crawling soldier under 50 frames of panic gets up (not in a
			// deploy sequence).
			if (PanicDurationLeft < 50 && !IsInDeploySequence()) { // +0x6C4: 27..30, inlined
				PlayAnim(Sequence::Up, false, false); // slot 342
			}
		} else if (PanicDurationLeft >= 50 && !IsInDeploySequence()) {
			// One standing with 50 or more goes down, unless a human
			// player's soldier is on its way (a destination, or its
			// locomotor moving) or it is a Fraidycat. The owner (+0x21C) is
			// read unchecked.
			bool human = false;
			if constexpr (Fixes::Enabled) {
				// FIX InfantryNullOwner, a null owner asked whether a human
				// controls it; no owner counts as a computer player's.
				human = Owner != nullptr && Owner->IsControlledByHuman(); // 0x50B730
			} else {
				human = Owner->IsControlledByHuman();
			}
			bool const onItsWay = human && (Destination != nullptr || LocomotorMoves(Locomotor)); // +0x5A4; +0x674
			if (!onItsWay && !Type->Fraidycat) { // +0xEBF
				PlayAnim(Sequence::Down, false, false);
			}
		}
	}
	// A Fraidycat above 50 frames of panic, not in a deploy sequence, not
	// falling, its locomotor still and with no destination, scatters (from
	// the zero position, ignoring the mission).
	if (Type->Fraidycat && PanicDurationLeft > 50 && !IsInDeploySequence() && !IsFallingDown // +0x8D
		&& !LocomotorMoves(Locomotor) && Destination == nullptr) {
		Scatter(Nowhere(), true, false); // slot 93
	}
}

// gamemd 0x5202F0 InfantryClass::UpdateVehicleTheft() (?)
// Named by behavior; Update (0x51BAB0) returns at once when it answers true.
bool InfantryClass::UpdateVehicleTheft()
{
	// Quirk kept: the flag read is +0xEC5, the money Thief (INI "Thief"),
	// not VehicleThief (+0xEC6).
	bool own = false;    // Gamma 2's test in place of Thief=
	bool steals = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Vehicle Thief (Ares 0.2): VehicleThief= alone,
		// or CanDrive=.
		own = Library::Gamma2::In_Series();
		steals = Library::Gamma2::Steals(this);
	}
	if ((own ? !steals : !Type->Thief) || Destination == nullptr) { // +0xEC5; +0x5A4
		return false;
	}
	if (Destination->WhatAmI() != AbstractType::Unit) { // slot 11
		return false;
	}
	// The destination is used as a techno from here (as in the executable).
	TechnoClass * const vehicle = static_cast<TechnoClass *>(Destination);
	if (Owner->IsAlliedWith(vehicle)) { // 0x4F9A90 on +0x21C
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Hijackers (Ares 0.2): VehicleThief.Allowed=, a
		// mind-controlled vehicle.
		if (Library::Gamma2::Hijack_Refused(this, vehicle)) {
			return false;
		}
	}

	// Within a level's height (0xA8F240) of where the vehicle is going
	// (slot 19, asked for this soldier) and closer than 0x80 to it: the
	// vehicle is the soldier's. Its tag hears event 1 (by the soldier),
	// its link is told NotifyUnlink, it disappears for the moment, takes
	// the soldier's tag when that should replace (0x6E57C0, 0x5F5B50), and
	// goes to the soldier's owner (announced) with the soldier's type as
	// its HijackerInfantryType; the soldier is gone.
	CoordStruct buffer;
	int const vehicleZ = vehicle->GetDestination(&buffer, this)->Z;
	int const height = std::abs(vehicleZ - GetCoords(&buffer)->Z); // slot 18
	if (height < InitialValues::g_a8f240) {
		CoordStruct theirs;
		CoordStruct ours;
		vehicle->GetCoords(&theirs);
		GetCoords(&ours);
		if (Apart(theirs, ours) < 0x80) {
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 CanDrive= (Ares 0.2): a neutralised
				// vehicle reclaimed.
				if (Library::Gamma2::Reclaim(this, vehicle)) {
					return true;
				}
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma12 trigger events 70 and 69 (Ares 3.0), before
				// Entered By.
				Library::Gamma12::Raise_Vehicle_Taken(vehicle, Owner);
			}
			if (vehicle->AttachedTag != nullptr) { // +0x34
				vehicle->AttachedTag->RaiseEvent(1, this, CellStruct{InitialValues::g_a8f1e0, InitialValues::g_a8f1e2},
					false, nullptr); // 0x6E53A0
			}
			vehicle->SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
			vehicle->Disappear(false); // slot 55
			if (AttachedTag != nullptr && AttachedTag->ShouldReplace()) {
				vehicle->AttachTrigger(AttachedTag);
			}
			HouseClass * house = Owner;
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 Hijackers (Ares 0.2): mind control.
				house = Library::Gamma2::Begin_Hijack(this, vehicle);
			}
			vehicle->SetOwningHouse(house, true); // slot 245
			vehicle->HijackerInfantryType = Type->ArrayIndex; // +0x338; +0xDF8
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 VehicleThief.* (Ares 0.2).
				Library::Gamma2::Hijacked(this, vehicle);
			}
			UnInit(); // slot 62
			return true;
		}
	}

	// Else the soldier keeps after it (SetDestination, slot 288, with
	// true). Closer than 0x200: unless its locomotor goes somewhere other
	// than the zero position and that is within 0x80 of the vehicle.
	// Farther: unless its locomotor goes somewhere other than the zero
	// position in the cell where the vehicle is going.
	CoordStruct theirs;
	CoordStruct ours;
	vehicle->GetCoords(&theirs);
	GetCoords(&ours);
	if (Apart(theirs, ours) < 0x200) {
		// A missing locomotor is _com_issue_error in the executable (FIX
		// InfantryNullLocomotor: it counts as going to the zero position).
		if ((!Fixes::Enabled || Locomotor != nullptr) && !IsNowhere(Held(Locomotor)->Destination())) { // ILocomotion slot 5
			CoordStruct const going = Held(Locomotor)->Destination();
			CoordStruct at;
			vehicle->GetCoords(&at);
			if (Apart(going, at) <= 0x80) {
				return false;
			}
		}
	} else if ((!Fixes::Enabled || Locomotor != nullptr) && !IsNowhere(Held(Locomotor)->Destination())) { // FIX InfantryNullLocomotor
		CoordStruct const going = Held(Locomotor)->Destination();
		CoordStruct where;
		CoordStruct const * const to = vehicle->GetDestination(&where, this);
		if (CellOf(to->X) == CellOf(going.X) && CellOf(to->Y) == CellOf(going.Y)) {
			return false;
		}
	}
	SetDestination(Destination, true);
	return false;
}

// gamemd 0x5206B0 InfantryClass::UpdateFiring() (?)
// Named by behavior; Update (0x51BAB0) calls it.
void InfantryClass::UpdateFiring()
{
	if (Target == nullptr) { // +0x2B4
		IsFiring = false; // +0x68D
		return;
	}
	int const weapon = SelectWeapon(Target); // slot 185
	SequenceStruct const * const sequences = Type->Sequence; // +0xE3C, read unchecked
	// Whether the art has the secondary weapon's sequences (their first
	// frame not 0).
	auto const hasSecondaryFire = [&] { return sequences->Sequences[40].StartFrame != 0; };  // +0x5A4
	auto const hasSecondaryProne = [&] { return sequences->Sequences[41].StartFrame != 0; }; // +0x5C8

	if (!IsFiring) {
		int const error = GetFireError(Target, weapon, true); // slot 240
		if (error == 0) { // OK: the firing sequence starts
			if (Type->JumpJet && LocomotorIs(Locomotor, ClassIds::JumpjetLocomotion)) { // +0xD94; +0x674
				PlayAnim(Sequence::FireFly, false, false); // slot 342
			} else if (IsInDeploySequence()) { // +0x6C4: 27..30, inlined
				PlayAnim(Sequence::DeployedFire, false, false);
			} else if (Airstrike != nullptr // +0x294
				&& (SequenceAnim == Sequence::SecondaryFire || SequenceAnim == Sequence::SecondaryProne)) {
				// Calling in an air strike already in a secondary
				// sequence: the sequence starts over.
				Animation.Value = 0; // +0xF8
			} else if (weapon != 0 && Crawling && hasSecondaryProne()) { // +0x6DB
				PlayAnim(Sequence::SecondaryProne, false, false);
			} else if (weapon != 0 && hasSecondaryFire()) {
				// Quirk kept: a crawling soldier without SecondaryProne
				// plays SecondaryFire (and waits for FireProne below).
				PlayAnim(Sequence::SecondaryFire, false, false);
			} else if (Crawling) {
				PlayAnim(Sequence::FireProne, false, false);
			} else {
				PlayAnim(Sequence::FireUp, false, false);
			}
			// Turned to face the target at once; a soldier firing at its
			// destination stops.
			IsFiring = true;
			DirStruct facing;
			PrimaryFacing.SetCurrent(*GetTargetDirection(&facing, Target)); // 0x5F3DB0; +0x388; 0x4C9300
			if (Target == Destination) { // +0x5A4
				AbortMotion();  // 0x4DF0D0
				StopMoving();   // slot 320
			}
		} else if (error == 5) { // ILLEGAL
			// A healer (negative combat damage) drops a target that is
			// not an object, not infantry, or healed to the rules'
			// fraction (unknown_double_16F8) or more; anyone else keeps it.
			if (CombatDamage(weapon) < 0) { // 0x6F3970
				AbstractClass * const target = Target;
				bool drop = true;
				if (target != nullptr && (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0 // +0x14
					&& target->WhatAmI() == AbstractType::Infantry) { // slot 11
					double const health = static_cast<ObjectClass *>(target)->GetHealthPercentage(); // 0x5F5C60
					drop = health >= RulesClass::Instance->unknown_double_16F8; // 0x8871E0; +0x16F8 (fcomp, C0 keeps)
				}
				if (drop) {
					SetTarget(nullptr); // slot 242
				}
			}
		} else if (error == 9) { // CLOAKED
			if constexpr (Library::Points) {
				// LIBRARY Gamma6 cloakable infantry (Ares 0.7, Type 2): only
				// in range, as a vehicle.
				if (Library::Gamma6::Uncloak_To_Fire(this, weapon)) {
					Uncloak(false);
				}
			} else {
				Uncloak(false); // slot 279
			}
		}
	}

	// The frame of the firing sequence the shot leaves on: FireUp or
	// FireProne; for the secondary weapon SecondaryProne (crawling, when
	// the art has that sequence) or SecondaryFire (standing, when it has
	// that one).
	int fireFrame = Crawling ? Type->FireProne : Type->FireUp; // +0xE44, +0xE40
	if (weapon != 0) {
		if (Crawling) {
			if (hasSecondaryProne()) {
				fireFrame = Type->SecondaryProne; // +0xE4C
			}
		} else if (hasSecondaryFire()) {
			fireFrame = Type->SecondaryFire; // +0xE48
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 Burst.FireWithinSequence= (Phobos 0.4): a later
		// shot of the burst on its own frame.
		fireFrame = Library::Delta4::Burst_Fire_Frame(this, weapon, fireFrame);
	}
	if (!IsFiring || Animation.Value != fireFrame) {
		return;
	}
	// On that frame: the weapon chosen again fires when it may; else the
	// firing ends (Prone crawling, Deployed in a deploy sequence, Ready).
	int const again = SelectWeapon(Target);
	if (GetFireError(Target, again, true) == 0) {
		Fire(Target, again); // slot 243
		if constexpr (Library::Points) {
			Library::Delta4::Burst_Fired(this, again);
			// LIBRARY Delta6 Burst.NoDelay= (Phobos 0.5): the rest of the
			// burst now.
			Library::Delta6::Fire_Burst(this, again);
		}
	} else {
		IsFiring = false;
		if (Crawling) {
			PlayAnim(Sequence::Prone, false, false);
		} else if (IsInDeploySequence()) {
			PlayAnim(Sequence::Deployed, false, false);
		} else {
			PlayAnim(Sequence::Ready, false, false);
		}
	}
	// A primary weapon slower than the rules' Incoming makes whatever
	// stands in the target's cell scatter from the soldier (ignoring the
	// mission). The weapon type is read unchecked.
	if (Target != nullptr) {
		WeaponTypeClass const * const primary = GetWeapon(0)->WeaponType; // slot 254
		bool armed = true;
		if constexpr (Fixes::Enabled) {
			// FIX InfantryFiringNoPrimary: the executable reads the speed of
			// a primary slot without a weapon (null: a fault); this makes
			// nothing scatter for it.
			armed = primary != nullptr;
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma6 PreventScatter= (Ares 0.7): the primary's
			// warhead.
			if (primary != nullptr && Library::Gamma6::Prevent_Scatter(primary->Warhead)) {
				armed = false;
			}
		}
		if (armed && primary->Speed < RulesClass::Instance->Incoming) { // +0xA8; +0x16C0
			CoordStruct const from = Location; // +0x9C
			CoordStruct at;
			Target->GetCoords(&at); // slot 18
			// LIBRARY Delta4 (Phobos 0.4): this warning keeps the elite rule
			// until Delta 5.
			if constexpr (Library::Points) {
				Library::Delta4::Fire_Warning(true);
			}
			MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y})->ScatterContent(from, true, false, false); // 0x565730; 0x481670
			if constexpr (Library::Points) {
				Library::Delta4::Fire_Warning(false);
			}
		}
	}
}

// gamemd 0x520AE0 InfantryClass::UpdateSequence() (?)
// Named by behavior; Update (0x51BAB0) calls it. The switch on the
// sequence is a jump table (0x520EFC, indexed by the bytes at 0x520F1C from
// Die1).
void InfantryClass::UpdateSequence()
{
	SequenceStruct const * const sequences = Type->Sequence; // +0x6C0; +0xE3C, read unchecked
	auto const finished = [&](Sequence sequence) {
		return Animation.Value >= sequences->Sequences[static_cast<int>(sequence)].CountFrames; // +0xF8; +0x04
	};

	Sequence const playing = SequenceAnim; // +0x6C4
	// A sequence still playing (not -1, its frame before its count) is left
	// alone; one that has run through decides what comes next.
	if (playing == Sequence::Nothing || finished(playing)) {
		switch (playing) {
		case Sequence::Die1:
		case Sequence::Die2:
		case Sequence::Die3:
		case Sequence::Die4:
		case Sequence::Die5: {
			// A body is left: one of the type's DeadBodies, or (not
			// NotHuman) one of the rules' (the scenario's random number
			// over the count); the soldier is gone.
			if (!finished(playing)) { // the same test again (kept)
				break;
			}
			AnimTypeClass * body = nullptr;
			bool leave = false;
			if (Type->DeadBodies.Count > 0) { // +0xE60
				body = Type->DeadBodies.Items[static_cast<unsigned>(ScenarioClass::Instance->Random.Random()) // 0xA8B230; +0x218; 0x65C780
					% static_cast<unsigned>(Type->DeadBodies.Count)];
				leave = true;
			} else if (!Type->NotHuman) { // +0xEAD
				unsigned const pick = static_cast<unsigned>(ScenarioClass::Instance->Random.Random());
				DynamicVectorClass<AnimTypeClass *> const & bodies = RulesClass::Instance->DeadBodies; // 0x8871E0; +0x120
				bool picked = true;
				if constexpr (Fixes::Enabled) {
					// FIX InfantryNoDeadBodies: the executable takes the draw
					// modulo an empty [General] DeadBodies list (an integer
					// divide fault); this leaves no body, the number still
					// drawn.
					picked = bodies.Count > 0;
				}
				if (picked) {
					body = bodies.Items[pick % static_cast<unsigned>(bodies.Count)];
					leave = true;
				}
			}
			if (leave) {
				CoordStruct at;
				new AnimClass(body, *GetCoords(&at), 0, 1, 0x600, 0, false); // 0x421EA0; slot 18
			}
			UnInit(); // slot 62
			break;
		}
		case Sequence::WetDie1:
		case Sequence::WetDie2:
		case Sequence::AirDeathFinish:
			if (finished(playing)) {
				UnInit();
			}
			break;
		case Sequence::Deploy:
			// Deployed: crushable no more unless DeployedCrushable; the
			// targeting timer hurried.
			PlayAnim(Sequence::Deployed, true, false); // slot 342
			if (!Type->DeployedCrushable) { // +0xEC9
				Uncrushable = true; // +0x2A4
			}
			HurryTargetingTimer(); // 0x70F770
			break;
		case Sequence::Undeploy:
			PlayAnim(Sequence::Ready, true, false);
			if (!Type->DeployedCrushable) {
				Uncrushable = false;
			}
			break;
		case Sequence::Paradrop:
			break;
		case Sequence::AirDeathStart:
			PlayAnim(Sequence::AirDeathFalling, true, false);
			break;
		case Sequence::Shovel:
			PlayAnim(GetCurrentMission() == Mission::Harvest ? Sequence::Shovel : Sequence::Ready, true, false); // slot 97
			break;
		default: {
			// The sequence's own facing (not -1), in eighths, is taken at
			// once.
			if (playing != Sequence::Nothing) {
				int const facing = sequences->Sequences[static_cast<int>(playing)].Facing; // +0x0C
				if (facing != -1) {
					DirStruct const turned{static_cast<short>(facing << 13)};
					PrimaryFacing.SetCurrent(turned); // +0x388; 0x4C9300
				}
			}
			// Moving faster than 0.1 (0x7E3860): Crawl or Walk. Else a
			// soldier calling in an air strike at a target, still, starts
			// its secondary sequence again (no longer firing); else
			// Deployed, Prone or Ready.
			if (LocomotorMoves(Locomotor) && SpeedPercentage > 0.1) { // +0x674; +0x578 (fcomp, C0|C3 skip)
				PlayAnim(Crawling ? Sequence::Crawl : Sequence::Walk, true, false); // +0x6DB
			} else if ((playing == Sequence::SecondaryFire || playing == Sequence::SecondaryProne)
				&& Airstrike != nullptr && Target != nullptr && !LocomotorMoves(Locomotor)) { // +0x294; +0x2B4
				PlayAnim(Crawling ? Sequence::SecondaryProne : Sequence::SecondaryFire, true, false);
				IsFiring = false; // +0x68D
			} else if (IsInDeploySequence()) { // inlined
				PlayAnim(Sequence::Deployed, true, false);
			} else {
				PlayAnim(Crawling ? Sequence::Prone : Sequence::Ready, true, false);
			}
			break;
		}
		}
	}

	// A paradropping soldier no longer falling stands.
	if (SequenceAnim == Sequence::Paradrop && !IsFallingDown) { // +0x8D
		PlayAnim(Sequence::Ready, true, false);
	}
	// The sequence's sounds (SoundCount of them, from Sound1): each plays
	// at Location when the stage has just stepped onto its frame (the
	// frame modulo the count, at least 1). Quirks kept: no sequence (-1)
	// is read from before the array, and a SoundCount above two reads on
	// into the next sequence's words (the sounds are pairs of words from
	// +0x14 on; the sequences are nine words each, as in the executable).
	int sounds = 2;
	if constexpr (Fixes::Enabled) {
		// FIX InfantrySequenceSoundsBound: the executable reads the words
		// before the sequences for no sequence (-1: heap memory this cannot
		// reproduce) and on into the next sequence for a SoundCount above
		// two; this plays no sounds for no sequence and reads at most the
		// two a sequence has.
		if (SequenceAnim == Sequence::Nothing) {
			return;
		}
	} else {
		sounds = 0x7FFFFFFF;
	}
	int const * const sub = &Type->Sequence->Sequences[0].StartFrame + static_cast<int>(SequenceAnim) * 9; // +0xE3C
	for (int i = 0; i < sub[4] && i < sounds; ++i) { // +0x10, the count read each round
		if (Animation.HasChanged) { // +0xFC
			int const frames = sub[1] < 2 ? 1 : sub[1]; // +0x04
			if (Animation.Value % frames == sub[5 + i * 2]) { // +0x14 + 8 i
				CoordStruct const at = Location; // +0x9C
				VocClass::PlayAt(sub[6 + i * 2], at, nullptr); // +0x18 + 8 i; 0x7509E0
			}
		}
	}
}

// gamemd 0x520F40 InfantryClass::UpdateMovement() (?)
// Named by behavior; Update (0x51BAB0) calls it last.
void InfantryClass::UpdateMovement()
{
	// On Move with the locomotor still: idle without a destination (not
	// initial, following the path), else the destination again at full
	// speed.
	if (GetCurrentMission() == Mission::Move && !LocomotorMoves(Locomotor)) { // slot 97; +0x674
		if (Destination == nullptr) { // +0x5A4
			EnterIdleMode(false, true); // slot 289
		} else {
			SetDestination(Destination, true); // slot 288
			SetSpeedPercentage(1.0);           // slot 337
		}
	}

	// A destination the soldier can no longer reach is dropped: unless its
	// own cell was found blocked (+0x6DC) and the cell it is headed for
	// (slot 113) answers 7 to IsCellOccupied, a soldier that stands still,
	// is not tethered and is in the playfield whose way (slot 19, no
	// docker) and the destination's (slot 19, asked for the soldier) are
	// not in the same zone for its MovementZone (the bridge flags its own,
	// slot 47, and the destination cell's BridgeHead; leaving the usable
	// area as vt_entry_320 says) forgets it (slot 288 with true), unless it
	// infiltrates or is on Enter.
	if (Destination != nullptr) {
		CoordStruct buffer;
		CoordStruct const * const going = Destination->GetDestination(&buffer, this);
		CellStruct const there{CellOf(going->X), CellOf(going->Y)};
		bool const blocked = unknown_bool_6DC // +0x6DC
			&& IsCellOccupied(GetCellAgain(), static_cast<FacingType>(-1), -1, nullptr, true) == 7; // slots 113, 107
		if (!blocked && !LocomotorMoves(Locomotor) && !IsTether && Destination != nullptr && IsInPlayfield) { // +0x418; +0x3D5
			CoordStruct const * const mine = GetDestination(&buffer, nullptr);
			CellStruct const here{CellOf(mine->X), CellOf(mine->Y)};
			bool const mayLeave = vt_entry_320(); // slot 200
			bool const thereOnBridge = (MapClass::Instance.GetCellAt(there)->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0; // 0x5657A0; +0x140
			bool const hereOnBridge = IsOnBridge(nullptr); // slot 47
			if (!MapClass::Instance.AreCellsInSameZone(&here, &there, Type->MovementZone, hereOnBridge, thereOnBridge, mayLeave) // 0x56D100; +0x5B4
				&& !Type->Infiltrate && GetCurrentMission() != Mission::Enter) { // +0xEBE
				SetDestination(nullptr, true);
			}
		}
	}

	// The movement sequence. Not really moving (ILocomotion slot 42): Walk,
	// Fly and Hover stop to Ready, Crawl to Prone, Swim to Tread.
	// A missing locomotor is _com_issue_error in the executable (FIX
	// InfantryNullLocomotor: not moving).
	if ((Fixes::Enabled && Locomotor == nullptr) || !Held(Locomotor)->Is_Really_Moving_Now()) {
		switch (SequenceAnim) { // +0x6C4
		case Sequence::Walk:
		case Sequence::Fly:
		case Sequence::Hover:
			PlayAnim(Sequence::Ready, false, false); // slot 342
			break;
		case Sequence::Crawl:
			PlayAnim(Sequence::Prone, false, false);
			break;
		case Sequence::Swim:
			PlayAnim(Sequence::Tread, false, false);
			break;
		default:
			break;
		}
		return;
	}
	// Moving: a jumpjet soldier on its jumpjet locomotor (IPersist through
	// the IID at 0x818858) flies above 0.8 of its speed (0x7EB5C8) and
	// hovers otherwise, not while firing; anyone else crawls or walks.
	if (Type->JumpJet && LocomotorIs(Locomotor, ClassIds::JumpjetLocomotion)) { // +0xD94
		if (IsFiring) { // +0x68D
			return;
		}
		PlayAnim(SpeedPercentage > 0.8 ? Sequence::Fly : Sequence::Hover, false, false); // +0x578 (fcomp, C0|C3 hover)
		return;
	}
	PlayAnim(Crawling ? Sequence::Crawl : Sequence::Walk, false, false); // +0x6DB
}

// gamemd 0x51BAB0 InfantryClass::Update()
// (Slot 23 of InfantryClass's vtable, 0x7EB058.)
void InfantryClass::Update()
{
	// In a tunnel: only the tube walk, then the radar's tracking.
	if (TubeIndex >= 0) { // +0x684
		UpdateTube();               // 0x51B350
		RadarTrackingUpdate(false); // slot 296
		return;
	}
	// Warping (slots 117, 118): ChronoSparkle1 every 24 frames, 0x78
	// leptons off along both axes (operator new(0x1C8) first; the type read
	// again for the constructor, 0x421EA0).
	// LIBRARY Delta4 ChronoSparkleDisplayDelay= (Phobos 0.4).
	if ((IsBeingWarpedOut() || IsWarpingIn()) // 0xA8ED84
		&& Unsorted::CurrentFrame % (Library::Points ? Library::Delta4::Sparkle_Delay() : 24) == 0
		&& RulesClass::Instance->ChronoSparkle1 != nullptr) { // 0x8871E0; +0x344
		CoordStruct const sparkle{Location.X + 0x78, Location.Y + 0x78, Location.Z}; // +0x9C
		GameNew<AnimClass>(RulesClass::Instance->ChronoSparkle1, sparkle, 0, 1, 0x600u, 0, false);
	}
	if (TemporalTargetingMe != nullptr) { // +0x278
		TemporalTargetingMe->Update(); // slot 23
	}
	if (IsWarpingIn() || (IsBeingWarpedOut() && IsImmobilized)) { // +0x27C
		// A missing locomotor is _com_issue_error (E_POINTER) in the
		// executable (FIX InfantryNullLocomotor: nothing processed).
		if (!Fixes::Enabled || Locomotor != nullptr) { // +0x674
			Held(Locomotor)->Process(); // ILocomotion slot 16
		}
		if (!IsAlive) { // +0x90
			return;
		}
	}
	// Warped out: no target, no destination, nothing more.
	if (IsBeingWarpedOut()) {
		if (Target != nullptr) { // +0x2B4
			SetTarget(nullptr); // slot 242
		}
		if (Destination != nullptr) { // +0x5A4
			SetDestination(nullptr, true); // slot 288
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): the hover dropped.
			Library::Delta4::Hover_Off(this);
		}
		return;
	}
	// The next mission (with nothing current nor queued, idle first: not
	// initial, following the path).
	auto const nextMission = [this] {
		if (ReadyToNextMission()) { // slot 128
			if (GetCurrentMission() == Mission::None && QueuedMission == Mission::None) { // slot 97; +0xB4
				EnterIdleMode(false, true); // slot 289
			}
			NextMission(); // slot 123
		}
	};
	nextMission();
	// No health left outside a death sequence (Die1..Die5, the three air
	// deaths, WetDie1, WetDie2): 1 again.
	if (Health <= 0) { // +0x6C
		switch (SequenceAnim) { // +0x6C4
		case Sequence::Die1:
		case Sequence::Die2:
		case Sequence::Die3:
		case Sequence::Die4:
		case Sequence::Die5:
		case Sequence::AirDeathStart:
		case Sequence::AirDeathFalling:
		case Sequence::AirDeathFinish:
		case Sequence::WetDie1:
		case Sequence::WetDie2:
			break;
		default:
			Health = 1;
			break;
		}
	}
	FootClass::Update(); // 0x4DA530
	if (!IsAlive) {
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma6 Doggie= (Ares 0.8): Tiberian Fiends.
		Library::Gamma6::Doggie_Update(this);
	}

	// Guarding on the map over a building (GetTargetCell of Location,
	// 0x47C520) that counts (not InvisibleInGame; a laser fence post only
	// in frames other than 8 and 12; a firestorm wall only while its
	// owner's firestorm is on; a gate only when it cannot be walked
	// through): the soldier scatters off it (from the zero position,
	// ignoring mission and destination), unless it is its slave owner's
	// building and the cell is its home (SlaveManagerClass::IsHomeCell
	// with slot 111).
	if (!InLimbo && (GetCurrentMission() == Mission::Guard || GetCurrentMission() == Mission::Area_Guard)) { // +0x81
		BuildingClass * building = static_cast<BuildingClass *>(
			MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y})->GetBuilding()); // 0x565730
		if (building != nullptr) {
			BuildingTypeClass const * const type = building->Type; // +0x520
			bool ignored;
			if (type->InvisibleInGame) { // +0x1701
				ignored = true;
			} else if (type->LaserFence) { // +0x16BF
				ignored = building->LaserFenceFrame == 12 || building->LaserFenceFrame == 8; // +0x618
			} else if (type->FirestormWall) { // +0x16C0
				ignored = !building->Owner->FirestormActive; // +0x21C; +0x1FA
			} else {
				ignored = type->Gate && building->IsTraversable(); // +0x16B7; 0x4525F0
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma6 IsPassable= (Ares 0.7): stood on.
				ignored = ignored || Library::Gamma6::Is_Passable(building);
			}
			if (ignored) {
				building = nullptr;
			}
		}
		bool home = false;
		if (SlaveOwner != nullptr && SlaveOwner->SlaveManager != nullptr // +0x2DC; +0x2D8
			&& static_cast<TechnoClass *>(building) == SlaveOwner) {
			home = SlaveOwner->SlaveManager->IsHomeCell(this, GetCell()); // 0x6B0880; slot 111
		}
		if (!home && building != nullptr) {
			Scatter(Nowhere(), true, true); // slot 93
		}
	}
	// On the ground layer (slot 30) or marked changed (slot 73).
	if (InWhichLayer() != Layer::Ground) {
		Mark(MarkType::Change);
	}
	// Firing with a stopped sequence (Animation's Rate 0): firing ends
	// (Deployed in a deploy sequence, else Ready).
	if (IsFiring && Animation.Rate == 0) { // +0x68D; +0x10C
		IsFiring = false;
		PlayAnim(IsInDeploySequence() ? Sequence::Deployed : Sequence::Ready, false, false); // slot 342
	}
	// Quirk kept: a team member in the playfield sets its team's
	// IsLeavingMap (YRpp's name) every frame.
	if (Team != nullptr && IsInPlayfield) { // +0x5D4; +0x3D5
		Team->IsLeavingMap = true; // +0x82
	}
	// A guard without a team that has left the map's diamond goes for
	// good.
	if (Team == nullptr && GetCurrentMission() == Mission::Guard
		&& !MapClass::Instance.CoordinatesLegal(Location)) { // 0x87F7E8; 0x568350
		Stun();   // slot 232
		UnInit(); // slot 62
		return;
	}
	if (UpdateVehicleTheft()) { // 0x5202F0
		return;
	}
	nextMission();
	UpdatePanic(); // 0x5200B0
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): infantry reload.
		if (Library::Gamma1::Reloads()) {
			Reload(); // slot 265
		}
	}
	// unknown_bool_6DA drops when the soldier has no destination, is not
	// crawling and the timer at +0x6C8 has run out (inlined).
	if (Destination == nullptr && !Crawling && unknown_bool_6DA && unknown_Timer_6C8.GetTimeLeft() == 0) { // +0x6DB; +0x6DA
		unknown_bool_6DA = false;
	}
	UpdateFiring(); // 0x5206B0
	if (IsAlive) {
		UpdateSequence(); // 0x520AE0
	}
	if (IsAlive) {
		UpdateMovement(); // 0x520F40
	}
}
