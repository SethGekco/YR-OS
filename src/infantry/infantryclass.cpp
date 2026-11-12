#include "infantry/infantryclass.h"

#include "infantrytype/infantrytypeclass.h"

// gamemd 0x51FAF0 InfantryClass::GetType() const
ObjectTypeClass * InfantryClass::GetType() const
{
	return Type;
}

#include "cell/cellclass.h"
#include "game/globals.h"
#include "map/mapclass.h"

// gamemd 0x5224D0 InfantryClass::IsEngineer() const
bool InfantryClass::IsEngineer() const
{
	// The type is read unchecked in the original; none means no engineer.
	return Type != nullptr && Type->Engineer;
}

// gamemd 0x521850 InfantryClass::UnmarkAllOccupationBits(CoordStruct const &)
void InfantryClass::UnmarkAllOccupationBits(CoordStruct const & coords)
{
	int const bit = CellClass::OccupationBitOfPosition(coords);
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y});
	int const ground = MapClass::Instance.GetZPos(coords);
	// The infantry code's own copy of the bridge height (0xA8F234), one
	// variable here.
	if (coords.Z < Unsorted::BridgeHeight + ground) {
		unsigned const low = (cell->OccupationFlags & 0xFFu) & ~(1u << (bit & 31)) & 0xFFu;
		cell->OccupationFlags = (cell->OccupationFlags & ~0xFFu) | low;
		if ((low & 0x1C) == 0) {
			cell->InfantryOwnerIndex = -1;
		}
	} else {
		unsigned const low = (cell->AltOccupationFlags & 0xFFu) & ~(1u << (bit & 31)) & 0xFFu;
		cell->AltOccupationFlags = (cell->AltOccupationFlags & ~0xFFu) | low;
		if ((low & 0x1C) == 0) {
			cell->AltInfantryOwnerIndex = -1;
		}
	}
}

// gamemd 0x522CB0 InfantryClass::IsDying() const (?)
bool InfantryClass::IsDying() const
{
	switch (SequenceAnim) {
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
		return true;
	default:
		return false;
	}
}

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"

// The four sequences of a deployed infantry (0x1B..0x1E), tested in line
// by the functions below.
static bool Is_Deployed_Sequence(Sequence sequence)
{
	return sequence == Sequence::Deploy || sequence == Sequence::Deployed
		|| sequence == Sequence::DeployedFire || sequence == Sequence::DeployedIdle;
}

// gamemd 0x5228D0 InfantryClass::IsDeployed() const
bool InfantryClass::IsDeployed() const
{
	return Type->Deployer && Is_Deployed_Sequence(SequenceAnim);
}

// gamemd 0x51B1F0 InfantryClass::SetTarget(AbstractClass*)
void InfantryClass::SetTarget(AbstractClass * target)
{
	if (target != Target) {
		if (Health > 0) {
			IsFiring = false;
			// slot 342
			if (Is_Deployed_Sequence(SequenceAnim)) {
				PlayAnim(Sequence::Deployed, false, false);
			} else if (Crawling) {
				PlayAnim(Sequence::Prone, false, false);
			} else {
				PlayAnim(Sequence::Ready, false, false);
			}
		}
		// Target is read again: PlayAnim is a virtual call.
		if (target != Target && DirectRockerLinkedUnit != nullptr) {
			DirectRockerLinkedUnit->DirectRockerLinkedUnit = nullptr;
			DirectRockerLinkedUnit = nullptr;
		}
	}
	if (Is_Deployed_Sequence(SequenceAnim) && !Type->DeployFire) {
		return;
	}
	PathDirections[0] = -1;
	TechnoClass::SetTarget(target);
	if (Destination == nullptr && Type->Infiltrate) {
		BuildingClass * const building = target != nullptr && target->WhatAmI() == AbstractType::Building
			? static_cast<BuildingClass *>(target) : nullptr;
		if (!Type->Agent) {
			if (building != nullptr && building->Type->Capturable) {
				SetDestination(target, true); // slot 288
				unknown_bool_68E = false;
				return;
			}
		} else if (building != nullptr && building->Type->Spyable) {
			SetDestination(target, true);
		}
	}
	unknown_bool_68E = false;
}

#include "audio/vocclass.h"
#include "game/gameoptionsclass.h"
#include "ground/groundtype.h"
#include "scenario/scenarioclass.h"

// 0x7EAF7C, read from the executable: one row per Sequence.
InfantryClass::SequenceControl const InfantryClass::SequenceControls[42] = {
	{true, 0, 0, 0},  // Ready
	{true, 0, 0, 0},  // Guard
	{true, 0, 0, 6},  // Prone
	{true, 1, 1, 3},  // Walk
	{true, 0, 0, 1},  // FireUp
	{false, 1, 0, 1}, // Down
	{true, 1, 1, 1},  // Crawl
	{false, 0, 0, 1}, // Up
	{true, 0, 0, 1},  // FireProne
	{true, 0, 0, 3},  // Idle1
	{true, 0, 0, 3},  // Idle2
	{false, 0, 0, 1}, // Die1
	{false, 0, 0, 1}, // Die2
	{false, 0, 0, 1}, // Die3
	{false, 0, 0, 1}, // Die4
	{false, 0, 0, 1}, // Die5
	{true, 0, 0, 3},  // Tread
	{true, 1, 1, 1},  // Swim
	{true, 0, 0, 3},  // WetIdle1
	{true, 0, 0, 3},  // WetIdle2
	{false, 0, 0, 1}, // WetDie1
	{false, 0, 0, 1}, // WetDie2
	{true, 0, 0, 1},  // WetAttack
	{true, 1, 0, 2},  // Hover
	{true, 1, 0, 1},  // Fly
	{true, 1, 0, 1},  // Tumble
	{true, 1, 0, 1},  // FireFly
	{false, 0, 0, 1}, // Deploy
	{true, 0, 0, 1},  // Deployed
	{true, 0, 0, 1},  // DeployedFire
	{true, 0, 0, 1},  // DeployedIdle
	{false, 0, 0, 1}, // Undeploy
	{false, 0, 0, 3}, // Cheer
	{true, 0, 0, 1},  // Paradrop
	{false, 0, 0, 3}, // AirDeathStart
	{false, 0, 0, 1}, // AirDeathFalling
	{false, 0, 0, 3}, // AirDeathFinish
	{true, 1, 1, 4},  // Panic
	{true, 0, 0, 6},  // Shovel
	{true, 1, 1, 3},  // Carry
	{true, 0, 0, 1},  // SecondaryFire
	{true, 0, 0, 1},  // SecondaryProne
};

// gamemd 0x51D6F0 InfantryClass::PlayAnim(Sequence, bool, bool)
bool InfantryClass::PlayAnim(Sequence index, bool force, bool randomStartFrame)
{
	int sequence = static_cast<int>(index);
	if (sequence == -1) {
		return false;
	}
	// The type and its sequence table are read without a null check, the
	// index without a bound.
	if (Type->Sequence->Sequences[sequence].CountFrames == 0) {
		return false;
	}
	if (SequenceAnim == Sequence::Paradrop && IsFallingDown) { // +0x6C4, +0x8D
		return false;
	}
	// A slave with a full load walks in the Carry sequence. (An unordered
	// comparison counts as equal: the test is the x87's C3 flag.)
	bool full = false;
	if (SlaveOwner != nullptr && GetTechnoType()->Storage != 0) { // +0x2DC; slot 33, +0x800
		double const load = GetStoragePercentage(); // slot 173
		full = load == 1.0 || load != load;
	}
	if (full && sequence == static_cast<int>(Sequence::Walk)) {
		sequence = static_cast<int>(Sequence::Carry);
	} else if (sequence == static_cast<int>(Sequence::Down) && !Type->Crawls) { // +0xEBD
		return false;
	}

	if (Type->MovementZone == 3) { // +0x5B4
		CellStruct where;
		CellClass const * const under = MapClass::Instance.GetCellAt(*GetMapCoords(&where)); // slot 110
		int onLand = 1;
		if ((under->Land == LandType::Beach || under->Land == LandType::Water) && !OnBridge) { // +0xEC, +0x8C
			onLand = 0;
			switch (static_cast<Sequence>(sequence)) {
			case Sequence::Walk:
			case Sequence::Crawl:
				sequence = static_cast<int>(Sequence::Swim);
				break;
			case Sequence::Prone:
			case Sequence::Ready:
				sequence = static_cast<int>(Sequence::Tread);
				break;
			case Sequence::Idle1:
				sequence = static_cast<int>(Sequence::WetIdle1);
				break;
			case Sequence::Idle2:
				sequence = static_cast<int>(Sequence::WetIdle2);
				break;
			case Sequence::Die1:
				sequence = static_cast<int>(Sequence::WetDie1);
				break;
			case Sequence::Die2:
				sequence = static_cast<int>(Sequence::WetDie2);
				break;
			case Sequence::FireUp:
			case Sequence::FireProne:
				sequence = static_cast<int>(Sequence::WetAttack);
				break;
			default:
				break;
			}
		}
		if (unknown_int_6E8 == 0 && onLand == 1) {
			CoordStruct const at = Location; // +0x9C, copied
			VocClass::PlayAt(Type->LeaveWaterSound, at, nullptr); // +0xEA8
		} else if (unknown_int_6E8 == 1 && onLand == 0) {
			CoordStruct const at = Location;
			VocClass::PlayAt(Type->EnterWaterSound, at, nullptr); // +0xEA4
		}
		unknown_int_6E8 = onLand; // +0x6E8
	}

	if (IsInAir() && !OnBridge && Type->Sequence->Sequences[static_cast<int>(Sequence::Hover)].StartFrame > 0
		&& sequence == static_cast<int>(Sequence::Ready)) { // slot 21; the table's +0x33C
		sequence = static_cast<int>(Sequence::Hover);
	} else if (sequence == static_cast<int>(Sequence::Walk) && PanicDurationLeft >= 200) { // +0x6D4
		sequence = static_cast<int>(Sequence::Panic);
	}

	int const playing = static_cast<int>(SequenceAnim);
	if (sequence == playing) {
		return false;
	}
	if (playing != -1 && !force && !SequenceControls[playing].Interrupt) {
		return false;
	}

	if (sequence == static_cast<int>(Sequence::Deploy)) {
		if (GetTechnoType()->DeploySound != -1) { // +0x56C
			CoordStruct const at = Location;
			VocClass::PlayAt(GetTechnoType()->DeploySound, at, nullptr);
		}
	} else if (sequence == static_cast<int>(Sequence::Undeploy)) {
		if (GetTechnoType()->UndeploySound != -1) { // +0x570
			CoordStruct const at = Location;
			VocClass::PlayAt(GetTechnoType()->UndeploySound, at, nullptr);
		}
	}

	SequenceAnim = static_cast<Sequence>(sequence);
	int rate = SequenceControls[sequence].Rate;
	switch (static_cast<Sequence>(sequence)) {
	case Sequence::Idle1:
	case Sequence::Idle2:
	case Sequence::WetIdle1:
	case Sequence::WetIdle2:
	case Sequence::Hover:
	case Sequence::Cheer:
		rate = GameOptionsClass::Instance.GetAnimSpeed(rate); // 0xA8EB60
		break;
	default:
		break;
	}
	// The animation's timer restarted at that rate. (The executable also
	// stores an uninitialized stack word in the timer's clock slot,
	// +0x104; it is left alone here.)
	Animation.Timer.StartTime = Unsorted::CurrentFrame; // +0x100
	Animation.Timer.TimeLeft = rate;                    // +0x108
	Animation.Rate = rate;                              // +0x10C
	if (randomStartFrame) {
		int frames = Type->Sequence->Sequences[sequence].CountFrames;
		if (frames <= 1) {
			frames = 1;
		}
		Animation.Value = ScenarioClass::Instance->Random.RandomRanged(0, frames - 1); // +0xF8
	} else {
		Animation.Value = 0;
	}
	if (Health == 0) { // +0x6C
		StopMoving(); // slot 320
	}
	if (sequence == static_cast<int>(Sequence::Down)) {
		Crawling = true; // +0x6DB
	} else if (sequence == static_cast<int>(Sequence::Up) || sequence == static_cast<int>(Sequence::Deploy)) {
		Crawling = false;
	}
	return true;
}

// gamemd 0x51DAF0 InfantryClass::StopMoving()
void InfantryClass::StopMoving()
{
	Sequence const playing = SequenceAnim; // +0x6C4
	if (playing == Sequence::Deploy || playing == Sequence::Deployed || playing == Sequence::DeployedFire
		|| playing == Sequence::DeployedIdle) {
		PlayAnim(Sequence::Deployed, false, false); // slot 342
	} else if (Crawling) { // +0x6DB
		PlayAnim(Sequence::Prone, false, false);
	} else {
		PlayAnim(Sequence::Ready, false, false);
	}
	// The facing it looks in, as one of eight: only the top four bits of
	// the direction decide.
	DirStruct const looking = PrimaryFacing.Current(); // +0x388
	int const facing = (((looking.Raw >> 12) + 1) >> 1) & 7;
	CoordStruct const at = Location; // +0x9C
	int const level = GetCellLevel();
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y});
	unknown_bool_6DC = IsCellOccupied(cell, static_cast<FacingType>(facing), level, nullptr, true) != 0; // slot 107
	FootClass::StopMoving();
}

#include "locomotion/locomotionclass.h"

namespace {

// The id of TeleportLocomotionClass, {4A582747-9839-11D1-B709-
// 00A024DDAFD1} (0x7E9A90).
ClassID const TeleportID{0x4A582747u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

} // namespace

// gamemd 0x522FE0 InfantryClass::ChronoWarpTo(CoordStruct)
bool InfantryClass::ChronoWarpTo(CoordStruct coords)
{
	if (IsInAir() || IsIronCurtained() || IsImmobilized || IsBeingWarpedOut() || IsWarpingIn()) { // slots 21, 88; +0x27C; slots 117, 118
		return false;
	}
	// Deliberate change: the original raises a COM error (0x7DC720 with
	// E_POINTER) for a soldier without a locomotor; here the warp is
	// refused with nothing changed.
	if (Locomotor == nullptr) { // +0x674
		return false;
	}
	Locomotor->Mark_All_Occupation_Bits(MarkType::Up); // ILocomotion slot 39 with 0
	UnmarkAllOccupationBits(coords);                   // slot 61, the coordinates as given
	FrozenStill = true;                                // +0x6B6
	SetDestination(MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y}), true); // 0x565730; slot 288
	Locomotor->Force_Immediate_Destination(coords);    // ILocomotion slot 30
	// A teleport locomotor (CLSCTX 7) and its IPiggyback.
	LocomotionClass * teleport = nullptr;
	LocomotionClass::CreateInstance(&teleport, &TeleportID, nullptr, 7); // 0x41C250
	IPiggyback * piggy = nullptr;
	if (teleport != nullptr) {
		LocomotionClass::TryPiggyback(&piggy, &teleport); // 0x45AF20
	}
	// Deliberate change: the original raises a COM error (0x7DC720) here
	// for a failed creation other than E_NOINTERFACE (0x80004002), and with
	// E_POINTER further on for a missing teleport locomotor or IPiggyback.
	// Here the warp ends there, answering false; what was done above
	// stays done, as it does before the original's error. The game
	// registers the teleport locomotor, which has IPiggyback, so none of
	// this happens there.
	if (teleport == nullptr || piggy == nullptr) {
		if (piggy != nullptr) {
			piggy->Release();
		}
		if (teleport != nullptr) {
			teleport->Release();
		}
		return false;
	}
	if ((MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y})->Flags & static_cast<unsigned>(CellFlag::BridgeHead))
		!= 0) { // 0x565730; +0x140
		// The infantry code's own copy of the bridge height (0xA8F234),
		// one variable here.
		coords.Z += Unsorted::BridgeHeight;
	}
	teleport->Link_To_Object(static_cast<ObjectClass *>(this)); // ILocomotion slot 3
	piggy->Begin_Piggyback(Locomotor);                           // IPiggyback slot 3, the old locomotor
	LocomotionClass * const old = Locomotor;
	if (old != teleport) {
		Locomotor = teleport;
		teleport->AddRef();
		if (old != nullptr) {
			old->Release();
		}
	}
	IsImmobilized = true;     // +0x27C
	ChronoDestCoords = coords; // +0x288
	SetDestination(MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y}), true); // slot 288
	// The teleport locomotor, now the soldier's, lets go of the cells too.
	Locomotor->Mark_All_Occupation_Bits(MarkType::Up); // ILocomotion slot 39 with 0
	piggy->Release();
	teleport->Release();
	return true;
}

#include "game/initialvalues.h"

// gamemd 0x51DFF0 InfantryClass::Unlimbo(CoordStruct const &, DirType)
bool InfantryClass::Unlimbo(CoordStruct const & coords, DirType facing)
{
	int const ground = MapClass::Instance.GetZPos(coords);
	CoordStruct at = coords;
	if (at.Z == ground) {
		bool anySpot = true;
		if (Unsorted::ScenarioInit == 0) { // 0xA8E7AC
			CellStruct const cell{
				static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
				static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
			if (MapClass::Instance.IsWithinUsableArea(cell, true)) {
				anySpot = false;
			}
		}
		CoordStruct spot;
		CellClass * const under = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y});
		CoordStruct const * const found = under->FindInfantrySubposition(&spot, coords, anySpot, false, false);
		at.X = found->X;
		at.Y = found->Y;
		at.Z = ground;
		// The zero position (this file's copy at 0xA8F200) is "no room".
		if (found->X == InitialValues::g_a8f200 && found->Y == InitialValues::g_a8f204 && found->Z == InitialValues::g_a8f208) {
			return false;
		}
	}
	if (!FootClass::Unlimbo(at, facing)) {
		return false;
	}
	if (Type->Sight == 0) { // +0x6C0, +0x5E8
		DiscoveredByCurrentPlayer = false; // +0x41B
	}
	// The infantry code's own copy of the bridge height (0xA8F234).
	if (at.Z <= Unsorted::BridgeHeight + ground) {
		MarkAllOccupationBits(at); // slot 60
	}
	unknown_int_6E8 = 2; // +0x6E8
	return true;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for InfantryClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x45AA60 VectorClass<InfantryClass *>::~VectorClass() (deleting)
// gamemd 0x45AAB0 DynamicVectorClass<InfantryClass *>::~DynamicVectorClass() (deleting)
template VectorClass<InfantryClass *>::~VectorClass();
// gamemd 0x45A3E0 VectorClass<InfantryClass *>::operator==(VectorClass<InfantryClass *> const &) const
template bool VectorClass<InfantryClass *>::operator==(VectorClass<InfantryClass *> const &) const;
// gamemd 0x45A420 VectorClass<InfantryClass *>::SetCapacity(int, InfantryClass * *)
template bool VectorClass<InfantryClass *>::SetCapacity(int, InfantryClass * *);
// gamemd 0x45A560 DynamicVectorClass<InfantryClass *>::SetCapacity(int, InfantryClass * *)
template bool DynamicVectorClass<InfantryClass *>::SetCapacity(int, InfantryClass * *);
// gamemd 0x45A4D0 VectorClass<InfantryClass *>::Clear()
template void VectorClass<InfantryClass *>::Clear();
// gamemd 0x459FF0 DynamicVectorClass<InfantryClass *>::Clear()
template void DynamicVectorClass<InfantryClass *>::Clear();
// gamemd 0x45A500 VectorClass<InfantryClass *>::FindItemIndex(InfantryClass * const &) const
template int VectorClass<InfantryClass *>::FindItemIndex(InfantryClass * const &) const;
// gamemd 0x45A610 DynamicVectorClass<InfantryClass *>::FindItemIndex(InfantryClass * const &) const
template int DynamicVectorClass<InfantryClass *>::FindItemIndex(InfantryClass * const &) const;
// gamemd 0x45A540 VectorClass<InfantryClass *>::GetItemIndex(InfantryClass * const *) const
// gamemd 0x45A020 VectorClass<InfantryClass *>::GetItemIndex(InfantryClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<InfantryClass *>::GetItemIndex(InfantryClass * const *) const;
// gamemd 0x45A040 VectorClass<InfantryClass *>::GetItem(int) const
template InfantryClass * VectorClass<InfantryClass *>::GetItem(int) const;

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"

// gamemd 0x517CC0 InfantryClass::Init()
// (Ghidra's FUN_00517CC0; slot 9 of InfantryClass's vtable.)
void InfantryClass::Init()
{
	TechnoClass::Init();
	if (Owner != nullptr) {
		Owner->AddTracking(this);
	}
	InfantryTypeClass const * const type = Type;
	if (type == nullptr) {
		return;
	}
	if (Owner != nullptr) {
		// The country's list, walked up to the first match.
		DynamicVectorClass<InfantryTypeClass *> const & veterans = Owner->Type->VeteranInfantry;
		for (int i = 0; i < veterans.Count; ++i) {
			if (veterans.Items[i] == Type) {
				Veterancy.SetVeteran(true);
				break;
			}
		}
	}
	if (Owner != nullptr && Owner->BarracksInfiltrated && Type->Trainable) {
		Veterancy.SetVeteran(true);
	}
	Health = type->Strength;
	EstimatedHealth = type->Strength;
	Ammo = type->InitialAmmo == -1 ? type->Ammo : type->InitialAmmo;
	Cloakable = type->Cloakable;
}

// gamemd 0x5220F0 InfantryClass::GoBerzerk()
// (Ghidra's FUN_005220F0; slot 325 of InfantryClass's vtable.)
void InfantryClass::GoBerzerk()
{
	PermanentBerzerk = true;
}

// gamemd 0x521C40 InfantryClass::UnPanic()
// (Ghidra's FUN_00521C40; slot 327.)
void InfantryClass::UnPanic()
{
	if (!Type->Fearless) {
		PanicDurationLeft = 0;
	}
}

// gamemd 0x521C60 InfantryClass::PlayIdleAnim(int)
// (Ghidra's FUN_00521C60; slot 328.)
void InfantryClass::PlayIdleAnim(int number)
{
	if (number != 1) {
		PlayAnim(Sequence::Idle1, false, false); // slot 342
		return;
	}
	PlayAnim(Sequence::Idle2, false, false);
}

// gamemd 0x521B20 InfantryClass::vt_entry_548()
// (Ghidra's FUN_00521B20; slot 338.)
void InfantryClass::vt_entry_548()
{
	if (SequenceAnim == Sequence::Crawl || SequenceAnim == Sequence::Walk || SequenceAnim == Sequence::Swim) {
		SequenceAnim = Sequence::Nothing;
	}
}

// gamemd 0x521B40 InfantryClass::vt_entry_54C()
// (Ghidra's FUN_00521B40; slot 339.)
void InfantryClass::vt_entry_54C()
{
	if (unknown_bool_6E4) {
		unknown_bool_6E4 = false;
		PlayAnim(Sequence::Deploy, false, false); // slot 342
	}
}

// gamemd 0x522510 InfantryClass::IsInDeploySequence() const (?)
bool InfantryClass::IsInDeploySequence() const
{
	return SequenceAnim == Sequence::Deploy || SequenceAnim == Sequence::Deployed
		|| SequenceAnim == Sequence::DeployedFire || SequenceAnim == Sequence::DeployedIdle;
}

// gamemd 0x5224E0 InfantryClass::IsDeployer() const (?)
bool InfantryClass::IsDeployer() const
{
	return Type->Deployer;
}

// gamemd 0x522D00 InfantryClass::QueueHarvest() (?)
void InfantryClass::QueueHarvest()
{
	if (CurrentMission != Mission::Harvest) { // +0xAC
		QueueMission(Mission::Harvest, false); // slot 122
	}
}

// gamemd 0x522D20 InfantryClass::QueueGuard() (?)
void InfantryClass::QueueGuard()
{
	QueueMission(Mission::Guard, false); // slot 122
}

// gamemd 0x522FC0 InfantryClass::IsHarvesting() const (?)
bool InfantryClass::IsHarvesting() const
{
	return GetCurrentMission() == Mission::Harvest; // slot 97
}

// gamemd 0x521C10 InfantryClass::Panic()
// (Ghidra's FUN_00521C10; slot 326.)
void InfantryClass::Panic()
{
	if (!Type->Fearless && !HasAbility(13)) {
		PanicDurationLeft = 300;
	}
}

#include "rules/rulesclass.h"

// gamemd 0x522780 InfantryClass::ClearDisguise()
// (Ghidra's FUN_00522780; slot 284.)
void InfantryClass::ClearDisguise()
{
	if (!Type->PermaDisguise) { // +0x6C0; type +0xD30
		// Only the flag: Disguise and DisguisedAsHouse keep their values.
		Disguised = false; // +0x1D8
		return;
	}
	Disguised = true;
	DisguisedAsHouse = Owner; // +0x51C; +0x21C (not checked for null)
	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
	switch (Owner->SideIndex) { // +0x1E8
	case 0:
		Disguise = rules->AlliedDisguise; // +0x518; +0xD58
		break;
	case 1:
		Disguise = rules->SovietDisguise; // +0xD5C
		break;
	default:
		Disguise = rules->ThirdDisguise; // +0xD60
		break;
	}
}

// gamemd 0x51DF10 InfantryClass::Limbo()
bool InfantryClass::Limbo()
{
	// See the header for the missing locomotor.
	if (Locomotor != nullptr) { // +0x674
		Locomotor->Stop_Movement_Animation(); // ILocomotion slot 43
	}
	unknown_int_6E8 = 2;            // +0x6E8
	Crawling = false;               // +0x6DB
	SequenceAnim = Sequence::Ready; // +0x6C4, 0
	return FootClass::Limbo();      // 0x4DB260
}
