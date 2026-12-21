#include "infantry/infantryclass.h"

#include "infantrytype/infantrytypeclass.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/gamma9.h"

// gamemd 0x51FAF0 InfantryClass::GetType() const
ObjectTypeClass * InfantryClass::GetType() const
{
	return Type;
}

#include "cell/cellclass.h"
#include "game/globals.h"
#include "library/alpha7.h"
#include "library/beta3.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"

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
		// LIBRARY Delta6 (Phobos 0.5's fix): a tree's bits (the same
		// 0x4, 0x8, 0x10) are no soldier's; gamemd keeps the owner while
		// a tree stands there, and the cell stays an enemy's to others.
		unsigned const held = Library::Points ? low & ~Library::Delta6::Tree_Bits(cell) : low;
		if ((held & 0x1C) == 0) {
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
		// LIBRARY Delta4 FireOnce.ResetSequence=no (Phobos 0.4): the firing
		// sequence plays on.
		if (Health > 0 && !(Library::Points && Library::Delta4::Keep_Sequence())) {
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
			// LIBRARY Gamma7 Saboteur= (Ares 0.A): a saboteur's target.
			if (building != nullptr && (Library::Points ? Library::Gamma7::Infiltrator_Target(this, building) : building->Type->Capturable)) {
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
#include "saveload/classids.h"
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
	} else if (sequence == static_cast<int>(Sequence::Down)
		&& (!Type->Crawls || (Library::Points && Library::Beta4::No_Prone(this)))) { // +0xEBD
		// LIBRARY Beta4 fix 69 (NPatch Extended): not on water.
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
				if constexpr (Library::Points) {
					// LIBRARY Delta4 (Phobos 0.4): the secondary weapon's
					// sequences too.
					sequence = Library::Delta4::Wet_Sequence(sequence);
				}
				break;
			}
			if constexpr (Library::Points) {
				// LIBRARY Delta4 OnlyUseLandSequences= (Phobos 0.4): the land
				// sequence asked for (the switch changes only `index`'s own).
				sequence = Library::Delta4::Land_Sequence(this, sequence, static_cast<int>(index));
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): riding, no sound (the state kept).
			if (Library::Gamma1::Riding(this)) {
				unknown_int_6E8 = onLand;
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

// gamemd 0x522FE0 InfantryClass::ChronoWarpTo(CoordStruct)
bool InfantryClass::ChronoWarpTo(CoordStruct coords)
{
	if (IsInAir() || IsIronCurtained() || IsImmobilized || IsBeingWarpedOut() || IsWarpingIn()) { // slots 21, 88; +0x27C; slots 117, 118
		return false;
	}
	if constexpr (Fixes::Enabled) {
		// FIX InfantryNullLocomotor: the executable raises a COM error
		// (0x7DC720 with E_POINTER: a C++ exception nothing in the game
		// catches) for a soldier (or another foot it looks at) without a
		// locomotor, or whose locomotor does not answer the interface
		// asked for; this takes no locomotor as one that does nothing
		// (here: the warp refused, nothing changed).
		if (Locomotor == nullptr) { // +0x674
			return false;
		}
	}
	Locomotor->Mark_All_Occupation_Bits(MarkType::Up); // ILocomotion slot 39 with 0
	UnmarkAllOccupationBits(coords);                   // slot 61, the coordinates as given
	FrozenStill = true;                                // +0x6B6
	SetDestination(MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y}), true); // 0x565730; slot 288
	Locomotor->Force_Immediate_Destination(coords);    // ILocomotion slot 30
	// A teleport locomotor (CLSCTX 7) and its IPiggyback.
	ILocomotion * teleport = nullptr;
	LocomotionClass::CreateInstance(&teleport, &ClassIds::TeleportLocomotion, nullptr, 7); // 0x41C250
	IPiggyback * piggy = nullptr;
	if (teleport != nullptr) {
		LocomotionClass::TryPiggyback(&piggy, &teleport); // 0x45AF20
	}
	// The game registers the teleport locomotor, which has IPiggyback, so
	// neither is missing there.
	if constexpr (Fixes::Enabled) {
		// FIX InfantryWarpNoTeleport: the executable raises a COM error
		// (0x7DC720) for a failed creation other than E_NOINTERFACE
		// (0x80004002), and with E_POINTER further on for a missing
		// teleport locomotor or IPiggyback; this ends the warp there,
		// answering false, what was done above staying done.
		if (teleport == nullptr || piggy == nullptr) {
			if (piggy != nullptr) {
				piggy->Release();
			}
			if (teleport != nullptr) {
				teleport->Release();
			}
			return false;
		}
	}
	if ((MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y})->Flags & static_cast<unsigned>(CellFlag::BridgeHead))
		!= 0) { // 0x565730; +0x140
		// The infantry code's own copy of the bridge height (0xA8F234),
		// one variable here.
		coords.Z += Unsorted::BridgeHeight;
	}
	teleport->Link_To_Object(static_cast<ObjectClass *>(this)); // ILocomotion slot 3
	piggy->Begin_Piggyback(Locomotor);                           // IPiggyback slot 3, the old locomotor
	ILocomotion * const old = Locomotor;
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

#include "spawn/slavemanagerclass.h"
#include "target/targetindex.h"
#include "team/teamclass.h"

DynamicVectorClass<InfantryClass *> & InfantryClass::Array = InitialValues::InfantryClass_Array; // 0xA83DE8

// gamemd 0x517A50 InfantryClass::InfantryClass(InfantryTypeClass*, HouseClass*)
InfantryClass::InfantryClass(InfantryTypeClass * type, HouseClass * owner)
	: FootClass(owner) // 0x4D31E0
{
	SequenceAnim = Sequence::Nothing;                    // +0x6C4
	Type = type;                                         // +0x6C0
	unknown_Timer_6C8.StartTime = Unsorted::CurrentFrame; // +0x6C8; 0xA8ED84
	// (The clock word +0x6CC is not written.)
	unknown_Timer_6C8.TimeLeft = 0;                      // +0x6D0
	PanicDurationLeft = 0;                               // +0x6D4
	PermanentBerzerk = false;                            // +0x6D8
	Technician = false;                                  // +0x6D9
	unknown_bool_6DA = false;                            // +0x6DA
	Crawling = false;                                    // +0x6DB
	unknown_bool_6DC = false;                            // +0x6DC
	unknown_bool_6DD = false;                            // +0x6DD
	unknown_6E0 = 0;                                     // +0x6E0
	unknown_bool_6E4 = false;                            // +0x6E4
	unknown_int_6E8 = 2;                                 // +0x6E8
	Create_ID(); // 0x410230
	// DynamicVectorClass::AddItem inlined; a soldier the vector cannot
	// take is not listed.
	Array.AddItem(this); // 0xA83DE8
	InfantryClass::Init(); // 0x517CC0, called directly
	if (Type != nullptr) {
		// LocomotionClass::CreateInstance inlined on the holder (+0x674):
		// what it held is released, a locomotor of the type's class is
		// made, run and asked for ILocomotion (a failure is not tested).
		// A holder still empty then raises a COM error (E_POINTER,
		// 0x7DC720: the game ends).
		LocomotionClass::CreateInstance(&Locomotor, &Type->Locomotor, nullptr, 7); // type +0x34C
		if constexpr (Fixes::Enabled) {
			// FIX InfantryNewNoLocomotor: the executable raises a COM
			// error (0x7DC720, the game ends) when the type's locomotor
			// cannot be made (the holder still empty at the link); this
			// leaves the soldier without one (as UnitNewNoLocomotor).
			if (Locomotor != nullptr) {
				Locomotor->Link_To_Object(this); // ILocomotion slot 3
			}
		} else {
			if (Locomotor == nullptr) {
				ComSupport::Issue_Error(ComSupport::PointerError);
			}
			Locomotor->Link_To_Object(this); // ILocomotion slot 3
		}
	}
	PrimaryFacing.SetROT(0x7F); // +0x388; 0x4C9680
	// IndexClass::Add_Index inlined on the table at 0xB0E840; a table that
	// cannot grow leaves the soldier out.
	TargetIndex.Add_Index(Fetch_ID(), this); // 0x410220
	if constexpr (Library::Points) {
		// LIBRARY Delta6 DistributeTargetingFrame= (Phobos 0.5): the first
		// look for a target 0 to 15 frames on.
		Library::Delta6::Distribute_Targeting(this);
	}
}

// gamemd 0x517D90 InfantryClass::~InfantryClass()
// gamemd 0x523350 InfantryClass::~InfantryClass() (deleting)
InfantryClass::~InfantryClass()
{
	if (Game::IsActive && Type != nullptr) { // 0xA8E9A0; +0x6C0
		// The owner is not checked for null here.
		if (Owner->CanBuild(Type, false, false) == CanBuildResult::TemporarilyUnbuildable) { // +0x21C; 0x4F7870
			Owner->RecheckTechTree = true; // +0x1FC
		}
		if (Team != nullptr) { // +0x5D4
			Team->LiberateMember(this, -1, false); // 0x6EA870
			Team = nullptr;
		}
		if (SlaveOwner != nullptr && SlaveOwner->SlaveManager != nullptr) { // +0x2DC; +0x2D8
			SlaveOwner->SlaveManager->LostSlave(this); // 0x6B0A20
		}
		Owner->RemoveTracking(this); // 0x4FF550
		// The original raises a COM error (E_POINTER) without a locomotor;
		// here the call is skipped then.
		if (Locomotor != nullptr) { // +0x674
			Locomotor->Stop_Movement_Animation(); // ILocomotion slot 43
		}
		unknown_int_6E8 = 2;             // +0x6E8
		Crawling = false;                // +0x6DB
		SequenceAnim = Sequence::Ready;  // +0x6C4
		FootClass::Limbo(); // 0x4DB260, called directly
	}
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// The removal is inlined: the index through slot 4, and when it is
	// found (not -1, below Count) the items after it move down.
	int const index = Array.FindItemIndex(this);
	if (index != -1) {
		Array.RemoveItem(index);
	}
	// IndexClass::Remove_Index inlined on TargetIndex (0xB0E840), with
	// TargetIndex's copy of Search_For_Node (0x523440).
	TargetIndex.Remove_Index(Fetch_ID()); // 0x410220
	IsAlive = false; // +0x90
	// FootClass's destructor (0x4D3590) follows.
}

#include "platform/com.h"
#include "rules/rulesclass.h"
#include "types/weapontypeclass.h"
#include "types/warheadtypeclass.h"

// gamemd 0x51C8B0 InfantryClass::GetFireError(AbstractClass*, int, bool)
int InfantryClass::GetFireError(AbstractClass * target, int weaponIndex, bool checkRange)
{
	// From the disassembly. The ten death sequences are compared inline
	// (the ones IsDying names).
	if (IsDying()) { // +0x6C4
		return 6; // CANT
	}
	if (CombatDamage(-1) < 0) { // 0x6F3970
		// A healer: only infantry below the rules' fraction. Unordered
		// (fcom's C0) counts as below.
		// LIBRARY Gamma9 mechanics and ambulances (Ares 0.D): any techno
		// the warhead's Verses reach.
		if (Library::Points ? !Library::Gamma9::Fire_Kind(this, target,
								  target != nullptr && target->WhatAmI() == AbstractType::Infantry)
							: (target == nullptr || target->WhatAmI() != AbstractType::Infantry)) { // slot 11
			return 5; // ILLEGAL
		}
		double const health = static_cast<ObjectClass *>(target)->GetHealthPercentage(); // 0x5F5C60
		if (health >= RulesClass::Instance->unknown_double_16F8) { // 0x8871E0; +0x16F8
			return 5;
		}
	}
	if (target != nullptr && target->WhatAmI() == AbstractType::Unit && GetTechnoType()->Pushy) { // slot 33; +0x692
		FootClass * const rocker = static_cast<TechnoClass *>(target)->DirectRockerLinkedUnit; // +0x2A8
		if (rocker != nullptr) {
			// This object as a techno (AbstractFlags bit 0), else null.
			AbstractClass * const self = (AbstractFlags & 1u) != 0 ? this : nullptr; // +0x14
			if (rocker != self) {
				return 5;
			}
		}
	}
	int const answer = TechnoClass::GetFireError(target, weaponIndex, checkRange); // 0x6FC0B0
	if (answer != 0) {
		return answer;
	}
	if (SpeedPercentage > 0.1) { // +0x578; 0x7E3860
		return 7; // MOVING
	}
	if (Destination != nullptr && SequenceAnim != Sequence::Nothing // +0x5A4; +0x6C4
		&& !SequenceControls[static_cast<int>(SequenceAnim)].Interrupt) { // 0x7EAF7C
		return 7;
	}
	if (Type->JumpJet) { // +0x6C0; +0xD94
		// The locomotor's class id through IPersist (0x45AEA0, asked only
		// of a locomotor held; released by 0x4B4D50): a jumpjet locomotor
		// ({92612C46-F71F-11D1-AC9F-006008055BB5} at 0x7E9AC0). The
		// executable raises a COM error for a failed query other than
		// E_NOINTERFACE, and E_POINTER for no answer (no locomotor
		// either).
		COM::IPersist * persist = nullptr;
		if (Locomotor != nullptr) { // +0x674
			LocomotionClass::AssignPersist(&persist, &Locomotor);
		}
		bool jumpjet = false;
		bool asked = true;
		if constexpr (Fixes::Enabled) {
			asked = persist != nullptr; // FIX InfantryNullLocomotor, no answer is no jumpjet's class
		}
		if (asked) {
			ClassID id;
			persist->GetClassID(&id); // IPersist slot 3
			jumpjet = Platform_SameId(id, ClassIds::JumpjetLocomotion);
		}
		LocomotionClass::ReleaseHolder(&persist);
		if (jumpjet && Type->JumpJetTurn && Locomotor->Is_Moving_Now()) { // +0xECB; ILocomotion slot 32
			return 7;
		}
	}
	// The slot's weapon type is read unchecked.
	WeaponStruct const * const slot = GetWeapon(weaponIndex); // slot 254
	WeaponTypeClass const * weapon = nullptr;
	if constexpr (Fixes::Enabled) {
		// FIX InfantryNullWeaponSlot: the executable reads the weapon type
		// of a null slot (index -1: a fault); this takes it as no weapon.
		weapon = slot != nullptr ? slot->WeaponType : nullptr;
	} else {
		weapon = slot->WeaponType;
	}
	if (weapon != nullptr) {
		if (weapon->UseFireParticles && Destination != nullptr) { // +0x129; +0x5A4
			return 7;
		}
		if (weapon->AreaFire && target != GetCell()) { // +0x150; slot 111
			return 5;
		}
		WarheadTypeClass const * const warhead = weapon->Warhead; // +0xAC
		if (warhead != nullptr && warhead->IvanBomb && target != nullptr // +0x157
			&& (target->AbstractFlags & 2u) != 0 && static_cast<ObjectClass *>(target)->AttachedBomb != nullptr) { // +0x14; +0x38
			return 5;
		}
	}
	if constexpr (Fixes::Enabled) {
		// FIX InfantryNullLocomotor, without a locomotor (E_POINTER in the
		// executable) TechnoClass's answer (0) stands.
		if (Locomotor == nullptr) {
			return answer;
		}
	}
	int const locomotor = Locomotor->Can_Fire(); // ILocomotion slot 35
	return locomotor != 0 ? locomotor : answer;
}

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
	if constexpr (Library::Points) {
		// LIBRARY Gamma6 Academy.* (Ares 0.8).
		Library::Gamma6::Academy(this);
	}
	// LIBRARY Delta3 InitialStrength= (Phobos 0.3).
	Health = Library::Points ? Library::Delta3::Initial_Strength(type) : type->Strength;
	EstimatedHealth = Library::Points ? Library::Delta3::Initial_Strength(type) : type->Strength;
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

// gamemd 0x520260 InfantryClass::Check_Off_Map() (?)
// gamemd 0x520270 InfantryClass::Check_Off_Map() (?) (no function starts there: part of 0x520260)
// (0x520270 is the cut-off rest of this body.)
bool InfantryClass::Check_Off_Map()
{
	if (Team != nullptr && IsInPlayfield) { // +0x5D4; +0x3D5
		Team->IsLeavingMap = true; // +0x82
	}
	if (Team == nullptr && GetCurrentMission() == Mission::Guard) { // slot 97 (+0x184), compared with 5
		CoordStruct const where = Location; // +0x9C
		if (!MapClass::Instance.CoordinatesLegal(where)) { // 0x568350
			Stun();   // slot 232 (+0x3A0)
			UnInit(); // slot 62 (+0xF8)
			return true;
		}
	}
	return false;
}

// gamemd 0x522540 InfantryClass::Is_Deploy_Fire() const (?)
bool InfantryClass::Is_Deploy_Fire() const
{
	return Type->DeployFire; // +0x6C0; type +0x6AC
}

// gamemd 0x522C30 InfantryClass::Is_Idle_Sequence(Sequence) (?)
bool InfantryClass::Is_Idle_Sequence(Sequence sequence)
{
	switch (sequence) {
	case Sequence::Idle1:    // 9
	case Sequence::Idle2:    // 10
	case Sequence::WetIdle1: // 0x12
	case Sequence::WetIdle2: // 0x13
	case Sequence::Hover:    // 0x17
	case Sequence::Cheer:    // 0x20
		return true;
	default:
		return false;
	}
}

// gamemd 0x522C60 InfantryClass::Is_Death_Sequence(Sequence) (?)
bool InfantryClass::Is_Death_Sequence(Sequence sequence)
{
	switch (sequence) {
	case Sequence::Die1:            // 0xB
	case Sequence::Die2:            // 0xC
	case Sequence::Die3:            // 0xD
	case Sequence::Die4:            // 0xE
	case Sequence::Die5:            // 0xF
	case Sequence::AirDeathStart:   // 0x22
	case Sequence::AirDeathFalling: // 0x23
	case Sequence::AirDeathFinish:  // 0x24
	case Sequence::WetDie1:         // 0x14
	case Sequence::WetDie2:         // 0x15
		return true;
	default:
		return false;
	}
}

// gamemd 0x5224F0 InfantryClass::HasUndeployDelay() const (?)
bool InfantryClass::HasUndeployDelay() const
{
	return Type->UndeployDelay >= 0; // +0x6C0, +0x6C4 (unsigned below 0x80000000)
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

// gamemd 0x522D30 InfantryClass::IsFullyLoaded() const (?)
bool InfantryClass::IsFullyLoaded() const
{
	// fcompl 1.0 (0x7E1718), then C3 alone is tested: equal, or unordered
	// (a NaN answer counts as full).
	double const share = GetStoragePercentage(); // slot 173
	return share == 1.0 || share != share;
}

#include "runtime/fpu.h"
#include "session/sessionclass.h"

// gamemd 0x522D50 InfantryClass::UnloadTiberiumTo(TechnoClass *) (?)
void InfantryClass::UnloadTiberiumTo(TechnoClass * master)
{
	if constexpr (Library::Points) {
		// LIBRARY Delta4 DisplayIncome= (Phobos 0.4).
		Library::Delta4::Income_Start(master);
	}
	bool gave = false;
	int slot = Tiberium.FirstUsedSlot(); // +0x33C; 0x6C9820
	while (slot != -1) {
		HouseClass * const house = master->Owner; // +0x21C
		int purifiers = house->NumOrePurifiers; // +0x538C
		if (!house->IsHumanPlayer && SessionClass::Instance.GameMode != 0) { // +0x1EC; 0xA8B238
			// The AI's virtual purifiers for its difficulty. The original
			// reads the entry unchecked; an index outside the list adds
			// nothing here.
			DynamicVectorClass<int> const & virtuals = RulesClass::Instance->AIVirtualPurifiers; // +0x1320
			int const difficulty = house->AIDifficulty; // +0x184
			if (difficulty >= 0 && difficulty < virtuals.Count) {
				purifiers += virtuals.Items[difficulty];
			}
		}
		// The loop only runs for a used slot; the original still tests
		// it for -1 each time.
		float const amount = Tiberium.GetAmount(slot); // 0x6C9680
		// fild purifiers, fmul PurifierBonus, fmul amount, fstp DWORD.
		float const bonus = FPU::Chop_To_Float(FPU::Chop_Multiply(
			FPU::Chop_Multiply(static_cast<double>(purifiers), RulesClass::Instance->PurifierBonus), amount)); // +0xF3C
		float const removed = Tiberium.RemoveAmount(amount, slot); // 0x6C96B0
		if (removed > 0.0f) {
			gave = true;
			house->GiveTiberium(removed, slot); // 0x4F9610
			if (bonus > 0.0f) {
				house->GiveTiberium(bonus, slot);
			}
		}
		// Quirk kept: a used slot whose whole amount comes off as 0 or
		// less would be found again for ever (RemoveAmount of a slot's
		// own amount always takes it).
		slot = Tiberium.FirstUsedSlot();
	}
	if (gave) {
		master->UpdateRefinerySmokeSystems(); // slot 282
	}
	if constexpr (Library::Points) {
		Library::Delta4::Income_Shown(master);
	}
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
		if constexpr (Library::Points) {
			// LIBRARY Alpha7 FourthDisguise (CE): the fourth side's.
			if (InfantryTypeClass * const fourth = Library::Alpha7::Fourth_Disguise(Owner->SideIndex)) {
				Disguise = fourth;
			}
		}
		break;
	}
	if constexpr (Library::Points) {
		// LIBRARY Beta3 side Disguise= (NPatch AE): any side's own.
		if (InfantryTypeClass * const own = Library::Beta3::Disguise(Owner->SideIndex)) {
			Disguise = own;
		}
		// LIBRARY Gamma1 side DefaultDisguise= (Ares 0.1): the same.
		if (InfantryTypeClass * const own = Library::Gamma1::Default_Disguise(Owner->SideIndex)) {
			Disguise = own;
		}
		// LIBRARY Delta3 DefaultDisguise= per InfantryType (Phobos 0.3): over all.
		if (InfantryTypeClass * const own = Library::Delta3::Default_Disguise(Type)) {
			Disguise = own;
		}
	}
}

// gamemd 0x51DF10 InfantryClass::Limbo()
bool InfantryClass::Limbo()
{
	// The executable raises E_POINTER (0x7DC720) without a locomotor.
	// FIX InfantryNullLocomotor, the call is skipped.
	if (!Fixes::Enabled || Locomotor != nullptr) { // +0x674
		Locomotor->Stop_Movement_Animation(); // ILocomotion slot 43
	}
	unknown_int_6E8 = 2;            // +0x6E8
	Crawling = false;               // +0x6DB
	SequenceAnim = Sequence::Ready; // +0x6C4, 0
	return FootClass::Limbo();      // 0x4DB260
}

// gamemd 0x51DF60 InfantryClass::Fire(AbstractClass *, int)
BulletClass * InfantryClass::Fire(AbstractClass * target, int weaponIndex)
{
	IsFiring = false; // +0x68D
	BulletClass * const bullet = TechnoClass::Fire(target, weaponIndex); // 0x6FDD50
	if (bullet != nullptr && !InLimbo && Type->Fraidycat && Ammo == 0) { // +0x81; +0x6C0, +0xEBF; +0x2FC
		PanicDurationLeft = 300; // +0x6D4
		Mission const mission = GetCurrentMission(); // slot 97
		if (mission == Mission::Attack || mission == Mission::Hunt) {
			QueueMission(Mission::Guard, false); // slot 122
		}
	}
	return bullet;
}

#include "text/stringtable.h"

// gamemd 0x523300 InfantryClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL InfantryClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords 0x0E272DC4, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24.
	*id = ClassIds::Infantry;
	return 0;
}

// gamemd 0x51F2C0 InfantryClass::GetUIName() const
WideChar const * InfantryClass::GetUIName() const
{
	if (Technician) { // +0x6D9
		return StringTable::LoadString("TXT_TECHNICIAN", nullptr, "D:\\ra2mdpost\\Infantry.CPP", 0x121C); // 0x825550; 0x734E60
	}
	if (IsDisguised() && !Owner->IsAlliedWith(HouseClass::CurrentPlayer)) { // slot 49; +0x21C; 0xA83D4C; 0x4F9A50
		// Read unchecked, as there (the rules name all three disguises).
		return GetDisguise(true)->UIName; // slot 51; +0x60
	}
	return Type->UIName; // +0x6C0; +0x60
}

// gamemd 0x521B60 InfantryClass::ReadyToNextMission() const
bool InfantryClass::ReadyToNextMission() const
{
	if (CurrentMission == Mission::Sticky || CurrentMission == Mission::Rescue) { // +0xAC
		return false;
	}
	if (IsFiring || IsFallingDown) { // +0x68D; +0x8D
		return false;
	}
	// The executable raises E_POINTER (0x7DC720) without a locomotor.
	// FIX InfantryNullLocomotor, it counts as not moving.
	if ((!Fixes::Enabled || Locomotor != nullptr) && Locomotor->Is_Moving_Now()) { // +0x674; ILocomotion slot 32
		Mission const mission = GetCurrentMission(); // slot 97, asked again for each test
		if (mission != Mission::Guard && GetCurrentMission() != Mission::Hunt) {
			if (GetCurrentMission() != Mission::Attack || Target != nullptr) { // +0x2B4
				return false;
			}
		}
	}
	return SequenceAnim == Sequence::Nothing || SequenceControls[static_cast<int>(SequenceAnim)].Interrupt; // +0x6C4; 0x7EAF7C
}

// gamemd 0x523250 InfantryClass::GetFLH(CoordStruct *, int, CoordStruct) const
CoordStruct * InfantryClass::GetFLH(CoordStruct * result, int weaponIndex, CoordStruct base) const
{
	(void)base;
	CoordStruct flh;
	CoordStruct const origin{0, 0, 0};
	int place = 0;
	if (InOpenToppedTransport && Transporter != nullptr) { // +0x82; +0x11C
		place = Transporter->Passengers.IndexOf(this); // +0x114; 0x473500
	}
	if (place != 0) {
		Transporter->GetFLH(&flh, -place, origin); // slot 44
	} else {
		TechnoClass::GetFLH(&flh, weaponIndex, origin); // 0x6F3AD0
	}
	*result = flh;
	return result;
}

// gamemd 0x5227F0 InfantryClass::IsDisguisedAs(HouseClass *) const
bool InfantryClass::IsDisguisedAs(HouseClass * house) const
{
	if (!IsDisguised()) { // slot 49
		return false;
	}
	CoordStruct where;
	GetCoords(&where); // slot 18
	// Each lepton coordinate divided by 256 toward zero.
	CellStruct const cellAt{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
	CellClass * const cell = MapClass::Instance.GetCellAt(cellAt); // 0x87F7E8; 0x5657A0
	if (Owner->IsAlliedWith(house)) { // +0x21C; 0x4F9A50
		return false;
	}
	if (cell->DisguiseSensors_InclHouse(static_cast<unsigned>(house->ArrayIndex))) { // +0x30; 0x4870F0
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): not to the observer.
		if (Library::Delta4::Observer_House(house)) {
			return false;
		}
	}
	HouseClass * const shown = DisguisedAsHouse; // +0x51C
	return shown == house || shown == nullptr || house->IsAlliedWith(shown);
}

// gamemd 0x522640 InfantryClass::GetDisguise(bool) const
ObjectTypeClass * InfantryClass::GetDisguise(bool disguisedAgainstAllies) const
{
	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	// LIBRARY Delta4 (Phobos 0.4): the observer as an ally.
	if ((Owner->IsAlliedWith(player) || (Library::Points && Library::Delta4::Observer_Watching()))
		&& !disguisedAgainstAllies) { // +0x21C; 0x4F9A50
		return Type; // +0x6C0
	}
	if (Disguise != nullptr) { // +0x518
		return Disguise;
	}
	RulesClass const * const rules = RulesClass::Instance;
	if (player != nullptr) {
		if constexpr (Library::Points) {
			// LIBRARY Beta3 side Disguise= (NPatch AE): any side's own;
			// Gamma1 side DefaultDisguise= (Ares 0.1) the same.
			if (InfantryTypeClass * const own = Library::Beta3::Disguise(player->SideIndex)) {
				return own;
			}
			if (InfantryTypeClass * const own = Library::Gamma1::Default_Disguise(player->SideIndex)) {
				return own;
			}
		}
		if (player->SideIndex == 0) { // +0x1E8
			return rules->AlliedDisguise; // +0xD58
		}
		if (player->SideIndex == 1) {
			return rules->SovietDisguise; // +0xD5C
		}
		if constexpr (Library::Points) {
			// LIBRARY Alpha7 FourthDisguise (CE): the fourth side's.
			if (InfantryTypeClass * const fourth = Library::Alpha7::Fourth_Disguise(player->SideIndex)) {
				return fourth;
			}
		}
	}
	return rules->ThirdDisguise; // +0xD60
}

// gamemd 0x5226C0 InfantryClass::GetDisguiseHouse(bool) const
HouseClass * InfantryClass::GetDisguiseHouse(bool disguisedAgainstAllies) const
{
	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	// LIBRARY Delta4 (Phobos 0.4): the observer as an ally.
	if ((Owner->IsAlliedWith(player) || (Library::Points && Library::Delta4::Observer_Watching()))
		&& !disguisedAgainstAllies) { // +0x21C; 0x4F9A50
		return Owner;
	}
	return DisguisedAsHouse != nullptr ? DisguisedAsHouse : player; // +0x51C
}

// gamemd 0x5217C0 InfantryClass::MarkAllOccupationBits(CoordStruct const &)
void InfantryClass::MarkAllOccupationBits(CoordStruct const & coords)
{
	int const bit = CellClass::OccupationBitOfPosition(coords); // 0x4810A0
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y}); // 0x565730
	int const ground = MapClass::Instance.GetZPos(coords); // 0x578080
	// The bit is shifted in a byte register: a position bit of 8 or more
	// sets nothing.
	unsigned const mask = (1u << (bit & 31)) & 0xFFu;
	// The infantry code's own copy of the bridge height (0xA8F234), one
	// variable here.
	if (ground + Unsorted::BridgeHeight <= coords.Z
		&& (cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) { // +0x140
		cell->AltOccupationFlags = (cell->AltOccupationFlags & ~0xFFu) | ((cell->AltOccupationFlags | mask) & 0xFFu); // +0x128
		cell->AltInfantryOwnerIndex = GetOwningHouseIndex(); // +0x58; slot 14
		return;
	}
	cell->OccupationFlags = (cell->OccupationFlags & ~0xFFu) | ((cell->OccupationFlags | mask) & 0xFFu); // +0x124
	cell->InfantryOwnerIndex = GetOwningHouseIndex(); // +0x54
}

// gamemd 0x522600 InfantryClass::IronCurtain(int, HouseClass *, bool)
void InfantryClass::IronCurtain(int duration, HouseClass * source, bool forceShield)
{
	if constexpr (Library::Points) {
		// LIBRARY Delta4 IronCurtain.Effect=, ForceShield.Effect= (Phobos
		// 0.4): shielded as a vehicle is, or nothing happens.
		int const effect = Library::Delta4::Curtain_Effect(this, forceShield);
		if (effect == 1) {
			ParalysisTimer.Start(0);
			TechnoClass::IronCurtain(duration, source, forceShield);
			return;
		}
		if (effect == 2) {
			return;
		}
	}
	(void)duration;
	(void)forceShield;
	int damage = Type->Strength; // +0x6C0; +0xA0
	// LIBRARY Delta4 IronCurtain.KillWarhead= (Phobos 0.4).
	ReceiveDamage(&damage, 0,
		Library::Points ? Library::Delta4::Curtain_Warhead(this, forceShield, RulesClass::Instance->C4Warhead)
						: RulesClass::Instance->C4Warhead,
		nullptr, true, false, source); // slot 91; +0xFA8
}

// gamemd 0x5218E0 InfantryClass::SelectWeapon(AbstractClass *) const
int InfantryClass::SelectWeapon(AbstractClass * target) const
{
	if (!Type->DeployFire) { // +0x6C0; +0x6AC
		return TechnoClass::SelectWeapon(target); // 0x6F3330
	}
	// LIBRARY Delta3 (Phobos 0.3): DeployFireWeapon=-1 chooses by the
	// target, deployed or not.
	if (IsInDeploySequence()) { // +0x6C4: 27..30
		return Library::Points ? Library::Delta3::Infantry_Weapon(this, target, Type->DeployFireWeapon) : Type->DeployFireWeapon; // +0x6A8
	}
	if (InOpenToppedTransport && GetTechnoType()->OpenTransportWeapon != -1) { // +0x82; slot 33; +0xD50
		return GetTechnoType()->OpenTransportWeapon;
	}
	return Library::Points ? Library::Delta3::Infantry_Weapon(this, target, 0) : 0;
}

// gamemd 0x522BC0 InfantryClass::CanCheer() const
bool InfantryClass::CanCheer() const
{
	if (GetCurrentMission() != Mission::Guard && GetCurrentMission() != Mission::Area_Guard) { // slot 97
		return false;
	}
	switch (SequenceAnim) { // +0x6C4
	case Sequence::Ready:
	case Sequence::Idle1:
	case Sequence::Idle2:
	case Sequence::Cheer:
		return true;
	default:
		return false;
	}
}

// gamemd 0x522C00 InfantryClass::Cheer(bool)
void InfantryClass::Cheer(bool force)
{
	if (!force && !CanCheer()) { // slot 225
		return;
	}
	// LIBRARY Delta6 (Phobos 0.5's fix): an enslaved slave does not answer
	// its house's cheer (the slave manager's forced cheer for the freed
	// stays).
	if (Library::Points && !force && Library::Delta6::In_Series() && SlaveOwner != nullptr) { // +0x2DC
		return;
	}
	PlayAnim(Sequence::Cheer, false, false); // slot 342
}

// gamemd 0x5216D0 InfantryClass::IsItTimeForIdleActionYet() const
bool InfantryClass::IsItTimeForIdleActionYet() const
{
	if (!TechnoClass::IsItTimeForIdleActionYet()) { // 0x7099E0
		return false;
	}
	// The executable raises E_POINTER (0x7DC720) without a locomotor.
	// FIX InfantryNullLocomotor, it counts as not moving.
	if ((!Fixes::Enabled || Locomotor != nullptr) && Locomotor->Is_Moving()) { // +0x674; ILocomotion slot 4
		return false;
	}
	if (Crawling || IsFiring) { // +0x6DB; +0x68D
		return false;
	}
	if (IsInDeploySequence()) { // +0x6C4: 27..30
		return false;
	}
	return SequenceAnim == Sequence::Guard || SequenceAnim == Sequence::Ready || SequenceAnim == Sequence::Tread;
}

// gamemd 0x5228B0 InfantryClass::CanUseWaypoint() const
bool InfantryClass::CanUseWaypoint() const
{
	return TechnoClass::CanUseWaypoint(); // a jump to 0x70F070
}

// gamemd 0x5228C0 InfantryClass::CanAttackOnTheMove() const
bool InfantryClass::CanAttackOnTheMove() const
{
	return TechnoClass::CanAttackOnTheMove(); // a jump to 0x70F090
}

// gamemd 0x521DD0 InfantryClass::vt_entry_4F4()
void InfantryClass::vt_entry_4F4()
{
	FootClass::vt_entry_4F4(); // 0x4DC030
	if (Destination == nullptr || DistanceFrom3D(Destination) >= 0x400) { // +0x5A4; 0x5F6360
		return;
	}
	if (!Type->JumpJet) { // +0xD94
		return;
	}
	// The locomotor's IPersist (QueryInterface inline; a failure other
	// than E_NOINTERFACE raises a COM error there) is asked its class id,
	// which nothing reads, and released. The executable raises E_POINTER
	// (0x7DC720) without a locomotor (+0x674) or its IPersist.
	COM::IPersist * persist = nullptr;
	if (Locomotor != nullptr) {
		LocomotionClass::AssignPersist(&persist, &Locomotor);
	}
	bool asked = true;
	if constexpr (Fixes::Enabled) {
		// FIX InfantryNullLocomotor, nothing is asked then.
		asked = persist != nullptr;
	}
	if (asked) {
		ClassID id;
		persist->GetClassID(&id); // IPersist slot 3
	}
	LocomotionClass::ReleaseHolder(&persist);
}

// gamemd 0x521D80 InfantryClass::GetCurrentSpeed() const
int InfantryClass::GetCurrentSpeed() const
{
	int speed = FootClass::GetCurrentSpeed(); // 0x4DB1A0
	if (Crawling) { // +0x6DB
		// LIBRARY Delta6 ProneSpeed= (Phobos 0.5): its multiplier.
		if (Library::Points && Library::Delta6::In_Series()) {
			speed = Library::Delta6::Prone_Speed(Type, speed);
		} else if (Type->Crawls) { // +0xEBD
			speed += speed / -3; // imul by 0x55555555: division by -3 toward zero
		} else {
			speed += speed / 2;
		}
	}
	return speed;
}

#include "runtime/comholder.h"

// gamemd 0x521EB0 InfantryClass::vt_entry_4F8()
bool InfantryClass::vt_entry_4F8()
{
	// With a destination, a path of four steps or more (counted up to the
	// first -1 or 8, at most 24) keeps the flight.
	if (Destination != nullptr) { // +0x5A4
		int steps = 0;
		for (int i = 0; i < 24; ++i) {
			int const step = PathDirections[i]; // +0x5E0
			if (step == -1 || step == 8) {
				break;
			}
			++steps;
		}
		if (steps >= 4) {
			return false;
		}
	}
	if (!Type->JumpJet) { // +0x6C0; +0xD94
		return false;
	}
	// The locomotor's class id through IPersist (0x5233D0, then IPersist
	// slot 3, the holder let go through 0x4B4D50). The executable raises
	// E_POINTER (0x7DC720) without a locomotor or its IPersist.
	COM::IPersist * persist = nullptr;
	ComHolder::Construct_Persist(&persist, &Locomotor); // +0x674
	bool jumpjet = false;
	bool asked = true;
	if constexpr (Fixes::Enabled) {
		asked = persist != nullptr; // FIX InfantryNullLocomotor, no answer counts as no jumpjet
	}
	if (asked) {
		ClassID id;
		persist->GetClassID(&id);
		jumpjet = Platform_SameId(id, ClassIds::JumpjetLocomotion); // repe cmpsb over the 16 bytes
	}
	LocomotionClass::ReleaseHolder(&persist);
	if (!jumpjet || Locomotor == nullptr) {
		return false;
	}
	// The jumpjet's IPiggyback; one already carrying a locomotor is left
	// alone. (A query failure other than E_NOINTERFACE raises a COM error
	// in the executable; here it leaves the holder empty: false.)
	IPiggyback * piggy = nullptr;
	LocomotionClass::TryPiggyback(&piggy, &Locomotor); // 0x45AF20
	if (piggy == nullptr) {
		return false;
	}
	if (piggy->Is_Piggybacking()) { // IPiggyback slot 7
		piggy->Release();
		return false;
	}
	// A walking locomotor (CLSCTX 7), linked to the soldier, takes over;
	// the jumpjet rides on it. The game registers the walking locomotor,
	// which has IPiggyback, so the walker is never missing there; the swap
	// is given up (false) when the walker has no IPiggyback.
	ILocomotion * walker = nullptr;
	LocomotionClass::CreateInstance(&walker, &ClassIds::WalkLocomotion, nullptr, 7); // 0x41C250
	if constexpr (Fixes::Enabled) {
		// FIX InfantryLandNoWalker: the executable raises a COM error
		// (0x7DC720) for a failed creation other than E_NOINTERFACE and
		// E_POINTER without the walker; this gives the swap up (false).
		if (walker == nullptr) {
			piggy->Release();
			return false;
		}
	}
	walker->Link_To_Object(static_cast<ObjectClass *>(this)); // ILocomotion slot 3
	// The holder takes the walker's IPiggyback in place of the jumpjet's
	// (0x45AF20 into a second holder, 0x5233A0, that holder let go).
	IPiggyback * walkerPiggy = nullptr;
	LocomotionClass::TryPiggyback(&walkerPiggy, &walker);
	LocomotionClass::AssignPiggyback(&piggy, walkerPiggy);
	if (walkerPiggy != nullptr) {
		walkerPiggy->Release(); // 0x45A160
	}
	if (piggy == nullptr) {
		walker->Release();
		return false;
	}
	PathDirections[0] = -1; // +0x5E0
	piggy->Begin_Piggyback(Locomotor); // IPiggyback slot 3, the jumpjet
	ComHolder::Assign(&Locomotor, walker); // 0x523370
	// The walker heads for the destination's coordinates (ILocomotion
	// slot 17), the destination read unchecked.
	bool told = true;
	if constexpr (Fixes::Enabled) {
		// FIX InfantryLandNoDestination: the executable reads a null
		// destination's vtable (a fault); this does not tell the walker.
		told = Destination != nullptr;
	}
	if (told) {
		CoordStruct to;
		Destination->GetCoords(&to); // slot 18
		Locomotor->Move_To(to);
	}
	walker->Release();
	piggy->Release();
	return true;
}

#include "game/initialvalues.h"

// gamemd 0x522A60 InfantryClass::Receive_Notice(int, int) (?)
bool InfantryClass::Receive_Notice(int code, int value)
{
	// The executable never reads `value`.
	(void)value;
	if ((Type->BalloonHover || Type->JumpJet) && code == 0x117B) { // +0x6C0; +0xD6A, +0xD94
		if (HasAnyLink()) { // 0x65AE30
			SendToFirstLink(RadioCommand::NotifyUnloaded); // slot 157, 8
			if (ArchiveTarget != nullptr && ArchiveTarget != Destination) { // +0x218, +0x5A4
				SetDestination(ArchiveTarget, true); // slot 288
				return true;
			}
			AbortMotion(); // 0x4DF0D0
			CoordStruct const nowhere{InitialValues::g_a8f200, InitialValues::g_a8f204, InitialValues::g_a8f208}; // 0xA8F200
			Scatter(nowhere, true, false); // slot 93
			return true;
		}
	}
	if (Type->Crashable && code == 0x117C) { // +0xD95
		CoordStruct where;
		CoordStruct const * const at = GetCoords(&where); // slot 18
		// Each coordinate over 256 toward zero, cut to a word.
		CellStruct const cell{static_cast<short>((at->X + ((at->X >> 31) & 0xFF)) >> 8),
			static_cast<short>((at->Y + ((at->Y >> 31) & 0xFF)) >> 8)};
		if ((MapClass::Instance.GetCellAt(cell)->Flags & 0x100u) != 0) { // 0x5657A0; +0x140, the bridge flag
			SetHeight(InitialValues::g_a8f234); // slot 115; 0xA8F234
		} else {
			SetHeight(0);
		}
		PlayAnim(Sequence::AirDeathFinish, true, false); // slot 342, 0x24
		return true;
	}
	return false;
}
