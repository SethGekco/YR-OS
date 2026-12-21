#include "parasite/parasiteclass.h"

#include "library/beta4.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "anim/animclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "runtime/crc.h"
#include "saveload/classids.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"
#include "types/technotypeclass.h"

// gamemd 0x629190 ParasiteClass::Array initializer (?)
// gamemd 0x6291D0 ParasiteClass::Array exit routine (?)
DynamicVectorClass<ParasiteClass *> ParasiteClass::Array;

// gamemd 0x6292B0 ParasiteClass::ParasiteClass(FootClass*)
// The original stores the four vtable pointers and an uninitialized stack
// word in each timer's clock slot (+0x04), which carries no data. A full
// array that cannot grow leaves the parasite out of it.
ParasiteClass::ParasiteClass(FootClass * owner)
{
	Owner = owner;
	Victim = nullptr;
	SuppressionTimer.StartTime = Unsorted::CurrentFrame;
	SuppressionTimer.TimeLeft = 0;
	DamageDeliveryTimer.StartTime = Unsorted::CurrentFrame;
	DamageDeliveryTimer.TimeLeft = 0;
	GrappleAnimGotInvalid = false;
	GrappleAnimFrame = 0;
	GrappleAnimDelay = 0;
	GrappleAnim = nullptr;
	GrappleState = 0;
	// The inlined DynamicVectorClass::AddItem.
	Array.AddItem(this);
}

// gamemd 0x629210 ParasiteClass::ParasiteClass()
ParasiteClass::ParasiteClass(NoInit)
	: AbstractClass() // 0x410170
{
	SuppressionTimer.StartTime = Unsorted::CurrentFrame;    // +0x2C; 0xA8ED84
	SuppressionTimer.TimeLeft = 0;                          // +0x34
	DamageDeliveryTimer.TimeLeft = 0;                       // +0x40
	DamageDeliveryTimer.StartTime = Unsorted::CurrentFrame; // +0x38
	// Not written in the executable: whatever the memory held.
	Owner = nullptr;               // +0x24
	Victim = nullptr;              // +0x28
	GrappleAnim = nullptr;         // +0x44
	GrappleState = 0;              // +0x48
	GrappleAnimFrame = 0;          // +0x4C
	GrappleAnimDelay = 0;          // +0x50
	GrappleAnimGotInvalid = false; // +0x54
	// The four vtable words (0x7EF890, 0x7EF874, 0x7EF86C, 0x7EF864) are
	// the language's part; DynamicVectorClass::AddItem inlined.
	Array.AddItem(this); // 0xAC4910
}

// gamemd 0x629390 ParasiteClass::ParasiteClass(NoInitClass const &) (?)
// (?) no caller in the executable.
ParasiteClass::ParasiteClass(BareNoInit)
	: AbstractClass(AbstractClass::NoInit{}) // 0x4101C0
{
	SuppressionTimer.StartTime = Unsorted::CurrentFrame;    // +0x2C; 0xA8ED84
	SuppressionTimer.TimeLeft = 0;                          // +0x34
	DamageDeliveryTimer.TimeLeft = 0;                       // +0x40
	DamageDeliveryTimer.StartTime = Unsorted::CurrentFrame; // +0x38
	// The four vtable words (0x7EF890, 0x7EF874, 0x7EF86C, 0x7EF864) are
	// the language's part; nothing else is written, and Array is not
	// touched.
}

// gamemd 0x6296D0 ParasiteClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL ParasiteClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x1D016B81, 0x11D3B24B, 0x100016BE, 0x6CA1624B.
	*id = ClassIds::Parasite;
	return 0;
}

// gamemd 0x6294D0 ParasiteClass::ComputeCRC(CRCEngine &) const
void ParasiteClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	if (GrappleAnim != nullptr) {
		crc(GrappleAnim->Fetch_ID());
	}
	crc(GrappleState);
	crc(GrappleAnimFrame);
	crc(GrappleAnimDelay);
	crc(GrappleAnimGotInvalid);
}

// gamemd 0x629720 ParasiteClass::UpdateGrapple()
// The victim's facing is read first, whatever happens next. The animation
// is restarted on every picture: its timer from the current frame with 128
// frames on it and a rate of 128, so that it never steps by itself (the
// timer's clock slot gets an uninitialized stack word that carries no
// data).
bool ParasiteClass::UpdateGrapple()
{
	DirStruct const facing = Victim->PrimaryFacing.Current();
	int block;
	int delay;
	if (GrappleState >= 0 && GrappleState <= 1) {
		block = 0;
		delay = 3;
	} else if (GrappleState == 2) {
		block = 80;
		delay = 4;
	} else {
		block = 160;
		delay = 4;
	}
	++GrappleAnimDelay;
	if (GrappleAnimDelay >= delay) {
		GrappleAnimDelay = 0;
		++GrappleAnimFrame;
		if (GrappleAnimFrame >= 10) {
			return true;
		}
		if (GrappleAnim != nullptr) {
			GrappleAnim->Animation.Timer.StartTime = Unsorted::CurrentFrame;
			GrappleAnim->Animation.Rate = 128;
			GrappleAnim->Animation.Timer.TimeLeft = 128;
			// The facing's top four bits rounded to one of 8 directions.
			int const direction = static_cast<int>((((static_cast<unsigned>(facing.Raw) >> 12) + 1) >> 1) & 7);
			GrappleAnim->Animation.Value = GrappleAnimFrame + direction * 10 + block;
		}
	}
	return false;
}

// gamemd 0x62A8E0 ParasiteClass::CanInfect(FootClass*)
bool ParasiteClass::CanInfect(FootClass * target) const
{
	if (target == nullptr || target->InLimbo || !target->IsAlive || target->Health == 0
		|| target->ParasiteEatingMe != nullptr) {
		return false;
	}
	if (!target->GetTechnoType()->Parasiteable || target->BunkerLinkedItem != nullptr) {
		return false;
	}
	if (Owner != nullptr && Owner->GetTechnoType()->Naval && target->GetCell() != nullptr) {
		if (!target->GetCell()->Tile_Is_Water()) {
			return false;
		}
	}
	return true;
}

// gamemd 0x62AB40 ParasiteClass::CanExistOnVictimCell()
// The owner's type is read before the owner is checked for null (the check
// only guards the UnitClass test): a parasite without an owner faults, as
// in the original. The cell is asked for anew at every step, as in the
// original.
bool ParasiteClass::CanExistOnVictimCell() const
{
	if (Victim == nullptr) {
		return false;
	}
	if (Victim->IsInAir()) {
		return false;
	}
	bool naval;
	if constexpr (Fixes::Enabled) {
		// FIX ParasiteCellNoOwner: the executable reads the owner's type
		// before it tests the owner (a fault for a parasite without one);
		// this counts it as not Naval and not a UnitClass.
		naval = Owner != nullptr && Owner->GetTechnoType()->Naval;
	} else {
		naval = Owner->GetTechnoType()->Naval; // +0x24, slot 33: unchecked
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 Parasite.AllowWaterExit= (Phobos 0.5).
		naval = Library::Delta6::Parasite_Water_Exit(Owner, naval);
	}
	if (!naval) {
		if (Owner != nullptr && Owner->WhatAmI() == AbstractType::Unit) {
			if (Victim->GetCell()->GetTerrain(false) != nullptr) {
				return false;
			}
		}
		LandType const land = Victim->GetCell()->Land;
		if (land == LandType::Water || land == LandType::Beach || land == LandType::Rock) {
			// Off a bridge unless the cell has the bridge flag (0x100) or
			// one of the overlays 74..99; the overlays 205..230 pass
			// either way.
			bool offBridge = (Victim->GetCell()->Flags & 0x100) == 0;
			int const overlay = Victim->GetCell()->OverlayTypeIndex;
			if (overlay > 0x49 && overlay < 100) {
				offBridge = false;
			}
			if ((overlay < 0xCD || overlay > 0xE6) && offBridge) {
				return false;
			}
		}
	}
	return Victim->GetCell()->GetBuilding() == nullptr;
}

#include "object/pointerexpirednotification.h"

// gamemd 0x629530 ParasiteClass::Clear_Grapple() (?)
// (?) no caller in the executable.
void ParasiteClass::Clear_Grapple()
{
	GrappleAnimFrame = 0; // +0x4C
	GrappleAnimDelay = 0; // +0x50
	GrappleState = 0;     // +0x48
	if (GrappleAnim != nullptr) { // +0x44
		GrappleAnim->UnInit(); // slot 62
		GrappleAnim = nullptr;
	}
	if (GrappleAnimGotInvalid) { // +0x54
		// DynamicVectorClass::RemoveItem by value, inlined.
		DynamicVectorClass<AbstractClass *> & watchers = PointerExpiredNotification::NotifyInvalidAnim.Array;
		int const index = watchers.FindItemIndex(this); // slot 4
		if (index != -1 && index < watchers.Count) {
			watchers.RemoveItem(index);
		}
		GrappleAnimGotInvalid = false;
	}
}

// gamemd 0x629710 ParasiteClass::Reset_Grapple_Frame() (?)
// (?) no caller in the executable.
void ParasiteClass::Reset_Grapple_Frame()
{
	GrappleAnimDelay = 0; // +0x50
	GrappleAnimFrame = 0; // +0x4C
}

// gamemd 0x62AF70 ParasiteClass::~ParasiteClass() (deleting)
// gamemd 0x6293E0 ParasiteClass::~ParasiteClass()
ParasiteClass::~ParasiteClass()
{
	GrappleAnimFrame = 0;
	GrappleAnimDelay = 0;
	GrappleState = 0;
	if (GrappleAnim != nullptr) {
		GrappleAnim->UnInit(); // slot 62
		GrappleAnim = nullptr;
	}
	if (GrappleAnimGotInvalid) {
		// DynamicVectorClass::RemoveItem by value, inlined.
		DynamicVectorClass<AbstractClass *> & watchers = PointerExpiredNotification::NotifyInvalidAnim.Array;
		int const index = watchers.FindItemIndex(this); // slot 4
		if (index != -1 && index < watchers.Count) {
			watchers.RemoveItem(index);
		}
		GrappleAnimGotInvalid = false;
	}
	int const index = Array.FindItemIndex(this);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// The AbstractClass destructor (0x4101F0) follows.
}

#include "house/houseclass.h"
#include "map/mapclass.h"
#include "team/teamclass.h"
#include "types/weapontypeclass.h"

// gamemd 0x62A4A0 ParasiteClass::ExitUnit()
// The victim's facing is read through FacingClass::Current (0x4C93D0) once
// more in each branch of the turn; it is read once here (nothing in
// between changes it). Neither Owner nor Victim is checked for null. The
// timers' clock slots (+0x04) get uninitialized stack words in the
// original, which carry no data; they are left alone here. The owner's
// UnInit (slot 62) only lists it for deletion, so the parasite and the
// victim are still there afterwards.
void ParasiteClass::ExitUnit()
{
	bool const naval = Owner->GetTechnoType()->Naval; // slot 33; +0xCCE
	// The facing rounded to one of 8 directions; directions 0..2 turn a
	// quarter forward, the others a quarter back (16 bits, wrapping).
	unsigned short const raw = Victim->PrimaryFacing.Current().Raw; // +0x388
	int const direction = static_cast<int>((((static_cast<unsigned>(raw) >> 12) + 1) >> 1) & 7);
	unsigned short const turned = direction <= 2
		? static_cast<unsigned short>(raw + 0x3FFF)
		: static_cast<unsigned short>(raw - 0x3FFF);

	CellStruct cell;
	if (naval) {
		// The cell beside the victim in the turned direction.
		CellStruct here;
		Victim->GetMapCoords(&here); // slot 110
		int const toward = static_cast<int>((((static_cast<unsigned>(turned) >> 12) + 1) >> 1) & 7);
		cell = here + Unsorted::AdjacentCell[toward]; // 0x89F688
	} else {
		// CDTimerClass::GetTimeLeft inlined: still suppressed, the owner
		// dies where it is.
		if (SuppressionTimer.GetTimeLeft() != 0) { // +0x2C
			Owner->Health = 0; // +0x6C
			Victim->ParalysisTimer.StartTime = Unsorted::CurrentFrame; // +0x6A0
			Victim->ParalysisTimer.TimeLeft = 0;
			Victim->ParasiteEatingMe = nullptr; // +0x694
			Owner->UnInit(); // slot 62
			Victim = nullptr;
			return;
		}
		Victim->GetMapCoords(&cell); // slot 110
	}

	// A cell where the owner cannot stand (as on a bridge at any level,
	// minding infantry and vehicles) is swapped for one nearby.
	CellClass * const place = MapClass::Instance.GetCellAt(cell); // 0x5657A0
	MovementZone const movementZone = static_cast<MovementZone>(Owner->GetTechnoType()->MovementZone); // slot 33; +0x5B4
	int const zone = MapClass::Instance.GetMovementZoneType(cell, movementZone, false); // 0x56D230
	if (!place->IsClearToMove(Owner->GetTechnoType()->SpeedType, false, false, zone, movementZone, -1, true)) { // +0x67C; 0x4834A0
		CellStruct nearby;
		cell = *Victim->NearbyLocation(&nearby, nullptr); // 0x703590
	}

	// The zero cell (the static at 0xAC4928) has the zero coordinates (the
	// static at 0xAC4948); another cell, its own (slot 18).
	bool const zeroCell = cell.X == 0 && cell.Y == 0;
	CoordStruct coords{0, 0, 0};
	if (!zeroCell) {
		CoordStruct at;
		coords = *MapClass::Instance.GetCellAt(cell)->GetCoords(&at);
	}
	bool placed = false;
	if (!zeroCell && !(coords.X == 0 && coords.Y == 0 && coords.Z == 0) && CanExistOnVictimCell()) { // 0x62AB40
		DirType const facing = static_cast<DirType>((((static_cast<unsigned>(turned) >> 7) + 1) >> 1) & 0xFF);
		placed = Owner->Unlimbo(coords, facing); // slot 54
	}

	if (placed) {
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): out of a victim in the air it falls.
			Library::Gamma1::Drop_Parasite(Owner, Victim);
		}
		if (Owner->ShouldBeReselectOnUnlimbo && Owner->Owner->IsControlledByCurrentPlayer()) { // +0x432; +0x21C; 0x50B6F0
			Owner->ShouldBeReselectOnUnlimbo = false;
			Owner->Select(); // slot 83
		}
		if (Owner->OldTeam != nullptr) { // +0x434
			Owner->OldTeam->AddMember(Owner, false); // 0x6EA500
		}
		if (!Owner->HaveMegaMission()) { // slot 299
			Owner->SetArchiveTarget(nullptr); // 0x70C610
			Owner->SetTarget(nullptr); // slot 242
			Owner->SetDestination(nullptr, true); // slot 288
		}
		Owner->EnterIdleMode(false, true); // slot 289
		Owner->UpdateSight(false, false, false, nullptr, 0); // slot 290
		int const rof = Owner->GetWeapon(0)->WeaponType->ROF; // slot 254; +0xB0
		Owner->ParalysisTimer.StartTime = Unsorted::CurrentFrame; // +0x6A0
		Owner->ParalysisTimer.TimeLeft = rof * 3;
		GrappleAnimFrame = 0;
		GrappleAnimDelay = 0;
		GrappleState = 0;
		if (GrappleAnim != nullptr) {
			GrappleAnim->UnInit(); // slot 62
			GrappleAnim = nullptr;
		}
		if (GrappleAnimGotInvalid) {
			// DynamicVectorClass::RemoveItem by value, inlined.
			DynamicVectorClass<AbstractClass *> & watchers = PointerExpiredNotification::NotifyInvalidAnim.Array;
			int const index = watchers.FindItemIndex(this); // slot 4
			if (index != -1 && index < watchers.Count) {
				watchers.RemoveItem(index);
			}
			GrappleAnimGotInvalid = false;
		}
	} else {
		Owner->Health = 0; // +0x6C
		Owner->UnInit(); // slot 62
	}
	Victim->AngleRotatedSideways = 0.0f; // +0x328
	Victim->ParalysisTimer.StartTime = Unsorted::CurrentFrame; // +0x6A0
	Victim->ParalysisTimer.TimeLeft = 0;
	Victim->ParasiteEatingMe = nullptr; // +0x694
	Victim = nullptr;
}

#include "locomotion/locomotionclass.h"

// gamemd 0x62A980 ParasiteClass::TryInfect(FootClass*)
// DamageDeliveryTimer's clock word (+0x3C) gets an uninitialized stack word
// in the original, which carries no data; it is left alone here. The owner
// is not checked for null.
void ParasiteClass::TryInfect(FootClass * target)
{
	GrappleAnimFrame = 0; // +0x4C
	GrappleAnimDelay = 0; // +0x50
	GrappleState = 0;     // +0x48
	if (GrappleAnim != nullptr) { // +0x44
		GrappleAnim->UnInit(); // slot 62
		GrappleAnim = nullptr;
	}
	if (GrappleAnimGotInvalid) { // +0x54
		DynamicVectorClass<AbstractClass *> & watchers = PointerExpiredNotification::NotifyInvalidAnim.Array; // 0xB0F5B8
		int const index = watchers.FindItemIndex(this); // slot 4
		if (index != -1) {
			watchers.RemoveItem(index); // 0x45ADD0
		}
		GrappleAnimGotInvalid = false;
	}
	DamageDeliveryTimer.StartTime = Unsorted::CurrentFrame; // +0x38; 0xA8ED84
	DamageDeliveryTimer.TimeLeft = 0;

	if (CanInfect(target)) { // 0x62A8E0
		CoordStruct const where = target->Location; // +0x9C
		// The original raises a COM error (0x7DC720 with E_POINTER) for an
		// owner without a locomotor; here such an owner is not moved.
		if (Owner->Locomotor != nullptr) { // +0x674
			Owner->Locomotor->Force_Track(-1, where); // ILocomotion slot 28
		}
		target->ParasiteEatingMe = Owner; // +0x694
		Victim = target; // +0x28
		return;
	}

	CoordStruct center;
	CellClass * const cell = MapClass::Instance.GetCellAt(Owner->LastMapCoords); // 0x87F7E8; 0x5657A0; +0x55C
	// LIBRARY Delta4 (Phobos 0.4): a free cell nearby when that one is
	// taken.
	if (!Owner->Unlimbo(*cell->GetCoords(&center), static_cast<DirType>(0)) // slot 54; cell slot 18
		&& !(Library::Points && Library::Delta4::Parasite_Lands_Nearby(Owner))) {
		Owner->UnInit(); // slot 62
		return;
	}
	Owner->vt_entry_48C(false, false, false, nullptr); // slot 291
	CoordStruct location = Owner->Location;
	int const range = Owner->LastSightRange; // +0x260
	MapClass::Instance.RevealArea3(&location, range - 3, range + 2, false); // 0x567DA0
	if (!Owner->HaveMegaMission()) { // slot 299
		Owner->SetTarget(nullptr);              // slot 242
		Owner->SetDestination(nullptr, true);   // slot 288
	}
	Owner->EnterIdleMode(false, true); // slot 289
}

#include "animtype/animtypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "types/warheadtypeclass.h"

namespace {

// Not a game function: the grapple's reset as UpdateSquid inlines it twice
// (frame, delay and state zeroed, the animation's UnInit, slot 62, and the
// parasite out of the animation notification list when GotInvalid says it
// is in: DynamicVectorClass::RemoveItem by value, inlined).
void DropGrapple(ParasiteClass & parasite)
{
	parasite.GrappleAnimFrame = 0; // +0x4C
	parasite.GrappleAnimDelay = 0; // +0x50
	parasite.GrappleState = 0;     // +0x48
	if (parasite.GrappleAnim != nullptr) { // +0x44
		parasite.GrappleAnim->UnInit(); // slot 62
		parasite.GrappleAnim = nullptr;
	}
	if (parasite.GrappleAnimGotInvalid) { // +0x54
		DynamicVectorClass<AbstractClass *> & watchers = PointerExpiredNotification::NotifyInvalidAnim.Array; // 0xB0F5B8
		int const index = watchers.FindItemIndex(&parasite); // slot 4
		if (index != -1 && index < watchers.Count) {
			watchers.RemoveItem(index);
		}
		parasite.GrappleAnimGotInvalid = false;
	}
}

} // namespace

// gamemd 0x6297F0 ParasiteClass::UpdateSquid()
// Neither Owner nor Victim is checked for null before they are read, nor
// the owner's first weapon type. The paralysis timers' clock slots (+0x04)
// get an uninitialized stack word in the original, which carries no data;
// they are left alone here.
void ParasiteClass::UpdateSquid()
{
	WeaponTypeClass const * const weapon = Owner->GetWeapon(0)->WeaponType; // slot 254
	WarheadTypeClass * const warhead = weapon->Warhead; // +0xAC
	CoordStruct const where = Victim->Location; // +0x9C

	// Off the water (a victim on a cell whose tile is not water) the squid
	// lets go; the owner is held no longer.
	CellClass * const cell = Victim->GetCell(); // slot 111
	// LIBRARY Beta4 fix 58 (NPatch Extended): also for a defeated owner.
	if ((cell != nullptr && !cell->Tile_Is_Water()) // 0x485060
		|| (Library::Points && Library::Beta4::Squid_Lets_Go(Owner))) {
		ExitUnit(); // 0x62A4A0
		if (Owner != nullptr) {
			Owner->ParalysisTimer.StartTime = Unsorted::CurrentFrame; // +0x6A0; 0xA8ED84
			Owner->ParalysisTimer.TimeLeft = 0;
		}
		return;
	}
	Victim->ParalysisTimer.StartTime = Unsorted::CurrentFrame; // +0x6A0
	Victim->ParalysisTimer.TimeLeft = warhead->Paralyzes; // +0x170

	// The next round of the struggle: the shake one way or the other
	// (state 2 or 3) from its first picture, and wakes around the victim
	// where it stood when the frame began.
	auto const struggle = [this, &where]() {
		int const pick = ScenarioClass::Instance->Random.RandomRanged(0, 1); // 0xA8B230 +0x218; 0x65C7E0
		GrappleAnimDelay = 0;
		GrappleState = pick != 0 ? 2 : 3;
		GrappleAnimFrame = 0;
		UpdateGrapple(); // 0x629720
		Victim->CreateWakes(where); // 0x629E90
	};

	double sign = 1.0; // the double at +0x10 of the frame
	switch (GrappleState) { // +0x48; the jump table at 0x629E74 (0..4, unsigned)
	case 0: {
		// The grab: the SQDG animation on the victim, watched for its end.
		Victim->AngleRotatedSideways = 0.0f; // +0x328
		int const index = AnimTypeClass::FindIndex("SQDG"); // 0x83665C; 0x427CB0
		AnimTypeClass * type = index != -1 ? AnimTypeClass::ArrayItems[index] : nullptr; // 0x8B4154
		// LIBRARY Delta6 Parasite.GrappleAnim= (Phobos 0.5).
		if constexpr (Library::Points) {
			type = Library::Delta6::Grapple_Anim(warhead, type);
		}
		if (type != nullptr) {
			// operator new(0x1C8); GrappleAnimGotInvalid is not set here.
			GrappleAnim = new AnimClass(type, where, 0, 1, 0x600, 0, false); // 0x421EA0
			PointerExpiredNotification::NotifyInvalidAnim.Array.AddItem(this); // 0xB0F5B8, inlined
		}
		GrappleState = 1;
		GrappleAnimDelay = 0;
		GrappleAnimFrame = 0;
		UpdateGrapple();
		break;
	}
	case 1:
		if (UpdateGrapple()) {
			struggle();
		}
		break;
	case 2:
		sign = -1.0;
		[[fallthrough]];
	case 3: {
		if (UpdateGrapple()) {
			GrappleState = 4;
			GrappleAnimDelay = 0;
			GrappleAnimFrame = 0;
			UpdateGrapple();
		}
		// The victim rolls sideways: sin(frame * sign * pi / 10) times a
		// quarter turn (the float at 0x7EF8F8), stored as a float.
		double const turn = FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(GrappleAnimFrame), sign),
			0.3141592653589793); // 0x7E8AF0
		Victim->AngleRotatedSideways =
			FPU::Chop_To_Float(FPU::Chop_Multiply(Math::sin(turn), static_cast<double>(0.7853982f))); // 0x4CACB0
		break;
	}
	case 4: {
		// The bite: three splashes in a row across the victim's facing,
		// then the damage.
		Victim->AngleRotatedSideways = 0.0f;
		int const splashes = RulesClass::Instance->SplashList.Count; // 0x8871E0; +0xBD0
		DirStruct const facing = Victim->PrimaryFacing.Current(); // +0x388; 0x4C93D0
		// The facing less a quarter turn, times the double at 0x7E2810
		// (-2 pi / 65534), negated.
		double const angle =
			-FPU::Chop_Multiply(static_cast<double>(static_cast<short>(facing.Raw) - 0x3FFF), -9.587672516830327e-05);
		double const cosine = Math::cos(angle); // 0x4CAD00
		double const sine = Math::sin(angle);   // 0x4CACB0
		for (int i = 0; i < 3; ++i) {
			double const along = FPU::Chop_Subtract(FPU::Chop_Multiply(static_cast<double>(i), 128.0), 128.0); // 0x7E2808
			double const across = ScenarioClass::Instance->Random.RandomRanged(0, 1) != 0 ? -64.0 : 64.0; // 0x7EF8F0
			int const dx = FPU::Ftol(FPU::Chop_Subtract(FPU::Chop_Multiply(along, cosine), FPU::Chop_Multiply(across, sine))); // 0x7C5F00
			int const dy = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(along, sine), FPU::Chop_Multiply(across, cosine)));
			CoordStruct const at{where.X + dx, where.Y + dy, where.Z};
			int const pick = ScenarioClass::Instance->Random.RandomRanged(0, splashes - 1);
			// An empty SplashList is read outside (a fault). The pick is
			// drawn all the same.
			// FIX SquidEmptySplashList: the executable makes a splash of
			// SplashList's entry at the pick unchecked (outside the list
			// when it is empty); this makes no splash then.
			if (!Fixes::Enabled || (pick >= 0 && pick < splashes)) {
				// operator new(0x1C8); the animation lists itself.
				new AnimClass(RulesClass::Instance->SplashList.Items[pick], at, 2, 1, 0x600, -10, false); // +0xBC4
			}
		}

		// A Culling warhead finishes a victim in the red, or in the yellow
		// for an elite owner: the owner gains the kill (a Trainable type),
		// lets go, and the victim sinks.
		// LIBRARY Gamma12 Culling.* (Ares 3.0): the warhead's lines and
		// chances by the owner's rank.
		if (warhead->Culling // +0x174
			&& (Library::Points && Library::Gamma12::In_Series()
					? Library::Gamma12::Culls(Victim, warhead, Owner)
					: (Victim->GetHealthStatus() == HealthState::Red // 0x5F5DD0, asked again for the second test
						|| (Victim->GetHealthStatus() == HealthState::Yellow && Owner->Veterancy.IsElite())))) { // +0x150; 0x750010
			// LIBRARY Gamma12 "Parasites Gaining Experience From Killing
			// Allies" (Ares 3.0): none for an allied victim.
			if (Owner->GetTechnoType()->Trainable // slot 33; +0xC8E
				&& (Library::Points ? !Library::Gamma12::Ally_Kill(Owner, Victim) : true)) {
				TechnoTypeClass const * const victimType = Victim->GetTechnoType();
				TechnoTypeClass const * const ownerType = Owner->GetTechnoType();
				int const victimCost = victimType->GetActualCost(Victim->Owner); // TechnoTypeClass slot 33; +0x21C
				int const ownerCost = ownerType->GetActualCost(Owner->Owner);
				Owner->Veterancy.Add(ownerCost, victimCost); // 0x74FF50
			}
			FootClass * const victim = Victim;
			ExitUnit();
			if constexpr (Library::Points) {
				// LIBRARY Delta6 Sinkable.SquidGrab=no (Phobos 0.5): the
				// victim is dealt its health; its death follows Sinkable=.
				if (!Library::Delta6::Squid_Sinks(victim)) {
					int damage = victim->Health;
					victim->ReceiveDamage(&damage, 0, warhead, Owner, true, false, nullptr);
					DropGrapple(*this);
					Owner->ParalysisTimer.StartTime = Unsorted::CurrentFrame;
					Owner->ParalysisTimer.TimeLeft = 0;
					return;
				}
			}
			victim->IsSinking = true; // +0x3CD
			victim->Destroyed(Owner); // slot 238
			victim->Stun(); // slot 232
			DropGrapple(*this);
			Owner->ParalysisTimer.StartTime = Unsorted::CurrentFrame;
			Owner->ParalysisTimer.TimeLeft = 0;
			return;
		}

		int damage = weapon->Damage; // +0xA4
		Victim->ReceiveDamage(&damage, 0, warhead, Owner, false, true, nullptr); // slot 91
		if (Victim == nullptr) {
			// The victim died (and let go of the owner on the way).
			DropGrapple(*this);
		} else {
			struggle();
		}
		break;
	}
	default:
		ExitUnit();
		break;
	}

	// The grapple animation follows the victim, in the owner's colours and
	// the light of the victim's cell.
	AnimClass * const anim = GrappleAnim;
	if (anim != nullptr && Owner != nullptr && Victim != nullptr) {
		CellClass const * const under = Victim->GetCell(); // slot 111
		if (Victim != anim->OwnerObject) { // +0xCC
			anim->SetOwnerObject(Victim); // 0x424B50
			anim->LightConvert = Owner->GetRemapColour(); // slot 121; +0xD4
			if (under != nullptr) {
				anim->TintColor = static_cast<short>(under->Intensity_Normal); // +0x10A, sign-extended; +0xFC
			}
		}
	}
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for ParasiteClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x62B330 VectorClass<ParasiteClass *>::~VectorClass() (deleting)
// gamemd 0x62B380 DynamicVectorClass<ParasiteClass *>::~DynamicVectorClass() (deleting)
template VectorClass<ParasiteClass *>::~VectorClass();
// gamemd 0x62B0D0 VectorClass<ParasiteClass *>::operator==(VectorClass<ParasiteClass *> const &) const
template bool VectorClass<ParasiteClass *>::operator==(VectorClass<ParasiteClass *> const &) const;
// gamemd 0x62B110 VectorClass<ParasiteClass *>::SetCapacity(int, ParasiteClass * *)
template bool VectorClass<ParasiteClass *>::SetCapacity(int, ParasiteClass * *);
// gamemd 0x62B250 DynamicVectorClass<ParasiteClass *>::SetCapacity(int, ParasiteClass * *)
template bool DynamicVectorClass<ParasiteClass *>::SetCapacity(int, ParasiteClass * *);
// gamemd 0x62B1C0 VectorClass<ParasiteClass *>::Clear()
template void VectorClass<ParasiteClass *>::Clear();
// gamemd 0x62B070 DynamicVectorClass<ParasiteClass *>::Clear()
template void DynamicVectorClass<ParasiteClass *>::Clear();
// gamemd 0x62B1F0 VectorClass<ParasiteClass *>::FindItemIndex(ParasiteClass * const &) const
template int VectorClass<ParasiteClass *>::FindItemIndex(ParasiteClass * const &) const;
// gamemd 0x62B300 DynamicVectorClass<ParasiteClass *>::FindItemIndex(ParasiteClass * const &) const
template int DynamicVectorClass<ParasiteClass *>::FindItemIndex(ParasiteClass * const &) const;
// gamemd 0x62B230 VectorClass<ParasiteClass *>::GetItemIndex(ParasiteClass * const *) const
// gamemd 0x62B0A0 VectorClass<ParasiteClass *>::GetItemIndex(ParasiteClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ParasiteClass *>::GetItemIndex(ParasiteClass * const *) const;
// gamemd 0x62B0C0 VectorClass<ParasiteClass *>::GetItem(int) const
template ParasiteClass * VectorClass<ParasiteClass *>::GetItem(int) const;

// gamemd 0x6295B0 ParasiteClass::Load(IStream *)
long OPENYR_SYSTEM_CALL ParasiteClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor's stores, inline (0x4101C0, then the
	// timers and the four vtable words).
	SuppressionTimer.TimeLeft = 0;                          // +0x34
	SuppressionTimer.StartTime = Unsorted::CurrentFrame;    // +0x2C; 0xA8ED84
	DamageDeliveryTimer.StartTime = Unsorted::CurrentFrame; // +0x38
	DamageDeliveryTimer.TimeLeft = 0;                       // +0x40
	if (GrappleAnim != nullptr) { // +0x44, still the saved game's id
		PointerExpiredNotification::NotifyInvalidAnim.Array.AddItem(this); // 0xB0F5B8, inlined
	}
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110; 0x6CF240
	swizzle.Swizzle(reinterpret_cast<void **>(&Owner));       // +0x24
	swizzle.Swizzle(reinterpret_cast<void **>(&Victim));      // +0x28
	swizzle.Swizzle(reinterpret_cast<void **>(&GrappleAnim)); // +0x44
	return result;
}

void ParasiteClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	Put32(image, 0x24, IdOf(Owner));
	Put32(image, 0x28, IdOf(Victim));
	Put32(image, 0x2C, static_cast<unsigned>(SuppressionTimer.StartTime));
	Put32(image, 0x30, static_cast<unsigned>(SuppressionTimer.Clock));
	Put32(image, 0x34, static_cast<unsigned>(SuppressionTimer.TimeLeft));
	Put32(image, 0x38, static_cast<unsigned>(DamageDeliveryTimer.StartTime));
	Put32(image, 0x3C, static_cast<unsigned>(DamageDeliveryTimer.Clock));
	Put32(image, 0x40, static_cast<unsigned>(DamageDeliveryTimer.TimeLeft));
	Put32(image, 0x44, IdOf(GrappleAnim));
	Put32(image, 0x48, static_cast<unsigned>(GrappleState));
	Put32(image, 0x4C, static_cast<unsigned>(GrappleAnimFrame));
	Put32(image, 0x50, static_cast<unsigned>(GrappleAnimDelay));
	image[0x54] = GrappleAnimGotInvalid ? 1 : 0;
}

void ParasiteClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	// The saved game's ids; Load hands them to the swizzle manager.
	Owner = FromId<FootClass>(Get32(image, 0x24));
	Victim = FromId<FootClass>(Get32(image, 0x28));
	SuppressionTimer.StartTime = static_cast<int>(Get32(image, 0x2C));
	SuppressionTimer.Clock = static_cast<int>(Get32(image, 0x30));
	SuppressionTimer.TimeLeft = static_cast<int>(Get32(image, 0x34));
	DamageDeliveryTimer.StartTime = static_cast<int>(Get32(image, 0x38));
	DamageDeliveryTimer.Clock = static_cast<int>(Get32(image, 0x3C));
	DamageDeliveryTimer.TimeLeft = static_cast<int>(Get32(image, 0x40));
	GrappleAnim = FromId<AnimClass>(Get32(image, 0x44));
	GrappleState = static_cast<int>(Get32(image, 0x48));
	GrappleAnimFrame = static_cast<int>(Get32(image, 0x4C));
	GrappleAnimDelay = static_cast<int>(Get32(image, 0x50));
	GrappleAnimGotInvalid = image[0x54] != 0;
}

// gamemd 0x6296B0 ParasiteClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL ParasiteClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty); // 0x410320
}

#include "game/initialvalues.h"
#include "particle/particlesystemclass.h"
#include "runtime/gamenew.h"

namespace {

// The bridge height a parasite coming out on a bridge is raised by: the
// int at 0xAC497C, computed at start-up (4 times the cell height,
// rounded; the generated initializer).
int const & ExitBridgeHeight = InitialValues::g_ac497c;

// The zero coordinates, the static at 0xAC4948 (0xAC494C, 0xAC4950).
CoordStruct ZeroCoords()
{
	return CoordStruct{InitialValues::g_ac4948, InitialValues::g_ac494c, InitialValues::g_ac4950};
}

bool Is_Zero(CoordStruct const & coords)
{
	CoordStruct const zero = ZeroCoords();
	return coords.X == zero.X && coords.Y == zero.Y && coords.Z == zero.Z;
}

// A facing rounded to one of the 8 directions (its top bits).
int Direction8(unsigned short raw)
{
	return static_cast<int>((((static_cast<unsigned>(raw) >> 12) + 1) >> 1) & 7);
}

// The centre of the cell under `coords` (MapClass::GetTargetCell 0x565730,
// then the cell's slot 18).
CoordStruct Cell_Centre(CoordStruct const & coords)
{
	CoordStruct centre;
	return *MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y})->GetCoords(&centre); // 0x87F7E8
}

} // namespace

// gamemd 0x62AC30 ParasiteClass::ExitCoords(CoordStruct *) const (?)
// The owner's OnBridge is written and its type read without a null check.
CoordStruct * ParasiteClass::ExitCoords(CoordStruct * result) const
{
	// FIX ParasiteExitNoOwner: the executable asks the owner's kind, writes
	// its OnBridge and reads its type unchecked (through null without an
	// owner); this leaves those out and counts no owner as not Naval.
	bool const owned = !Fixes::Enabled || Owner != nullptr;
	if (Victim == nullptr) { // +0x28
		*result = ZeroCoords();
		return result;
	}
	bool const vehicleOwner = owned && Owner->WhatAmI() == AbstractType::Unit; // +0x24; slot 11
	if (CanExistOnVictimCell()) { // 0x62AB40
		CoordStruct where = Victim->Location; // +0x9C
		if (vehicleOwner) {
			where = Cell_Centre(where);
			if (Victim->OnBridge) { // +0x8C
				where.Z += ExitBridgeHeight; // 0xAC497C
			}
		}
		if (owned) {
			Owner->OnBridge = Victim->OnBridge;
		}
		*result = where;
		return result;
	}

	// The cell beside the victim the way it faces.
	int const direction = Direction8(Victim->PrimaryFacing.Current().Raw); // +0x388; 0x4C93D0
	CellClass * const victimCell = Victim->GetCell(); // slot 111
	CellClass * const beside = victimCell->GetNeighbourCell(static_cast<FacingType>(direction)); // 0x481810
	// LIBRARY Delta6 Parasite.AllowWaterExit= (Phobos 0.5).
	if (!owned || !(Library::Points ? Library::Delta6::Parasite_Water_Exit(Owner, Owner->GetTechnoType()->Naval)
								   : Owner->GetTechnoType()->Naval)) { // slot 33; +0xCCE
		LandType const land = beside->Land; // +0xEC
		if (land == LandType::Water || land == LandType::Beach || land == LandType::Rock) {
			// Quirk kept: the land is the cell beside's, the bridge test the
			// victim's own cell's (asked anew each time, slot 111), as
			// CanExistOnVictimCell has it.
			bool offBridge = (Victim->GetCell()->Flags & 0x100) == 0; // +0x140
			int const overlay = Victim->GetCell()->OverlayTypeIndex; // +0x44
			if (overlay > 0x49 && overlay < 100) {
				offBridge = false;
			}
			if ((overlay < 0xCD || overlay > 0xE6) && offBridge) {
				*result = ZeroCoords();
				return result;
			}
		}
	}
	CoordStruct centre;
	CoordStruct spot;
	CoordStruct where = *beside->FindInfantrySubposition(&spot, *beside->GetCoords(&centre), false, false, false); // slot 18; 0x481180
	if (vehicleOwner) {
		where = Cell_Centre(where);
	}
	bool raised = false;
	if ((MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y})->Flags & 0x100) != 0) { // 0x565730; +0x140
		if (Victim->OnBridge) {
			raised = true;
		} else {
			CoordStruct own;
			raised = where.Z < victimCell->GetCoords(&own)->Z; // slot 18
		}
	}
	if (raised) {
		where.Z += ExitBridgeHeight;
	}
	if (Owner != nullptr) {
		Owner->OnBridge = raised; // +0x8C
	}
	// The zero coordinates are answered as such (the same values).
	*result = where;
	return result;
}

// gamemd 0x62A260 ParasiteClass::PointerExpired(AbstractClass *, bool)
// The owner is not checked for null on the way out (the victim's going
// is only announced while it is eaten). Quirk kept: the object is compared
// with the owner, the victim and the grapple animation as they are, so a
// null object matches the first of them that is null (no victim in a
// running game: the owner dies, UnInit; no grapple animation:
// GrappleAnimGotInvalid is set).
void ParasiteClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	if (object == Owner) { // +0x24
		Owner = nullptr;
		return;
	}
	if (object != Victim) { // +0x28
		if (object == GrappleAnim) { // +0x44
			GrappleAnim = nullptr;
			GrappleAnimGotInvalid = true; // +0x54
		}
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma5 (Ares 0.5): a victim that cloaks keeps its parasite.
		if (Library::Gamma5::Parasite_Stays(Victim, removed)) {
			return;
		}
	}
	if (!Game::ScenarioStarted) { // 0xA8ED5C
		Victim = nullptr;
		return;
	}
	// CDTimerClass::GetTimeLeft inlined, tested as signed above 0: still
	// suppressed, an owner that is not iron-curtained dies with the victim.
	// LIBRARY Beta6 (NPSE 2.0): a SuppressionThreshold= below 0 survives.
	if (SuppressionTimer.GetTimeLeft() > 0 && !Owner->IsIronCurtained() // +0x2C; slot 88
		&& !(Library::Points && Library::Beta4::Parasite_Survives(Owner))) {
		// A null object announced to a parasite without a victim lands
		// here too, and the victim is written through unchecked.
		if constexpr (Fixes::Enabled) {
			// FIX ParasiteExpiredNoVictim: the executable clears the
			// victim's ParasiteEatingMe through the null victim (a null
			// object announced to a suppressed parasite without one); this
			// writes nothing then.
			if (Victim != nullptr) {
				Victim->ParasiteEatingMe = nullptr; // +0x694
			}
		} else {
			Victim->ParasiteEatingMe = nullptr; // +0x694
		}
		Victim = nullptr;
		Owner->UnInit(); // slot 62
		return;
	}
	CoordStruct buffer;
	CoordStruct const where = *ExitCoords(&buffer); // 0x62AC30
	++Unsorted::ScenarioInit; // 0xA8E7AC
	if (!Is_Zero(where)) {
		unsigned const raw = Victim->PrimaryFacing.Current().Raw; // +0x388; 0x4C93D0
		DirType const facing = static_cast<DirType>((((raw >> 7) + 1) >> 1) & 0xFF);
		if (Owner->Unlimbo(where, facing)) { // slot 54
			--Unsorted::ScenarioInit;
			if (Owner->ShouldBeReselectOnUnlimbo && Owner->Owner->IsControlledByCurrentPlayer()) { // +0x432; +0x21C; 0x50B6F0
				Owner->ShouldBeReselectOnUnlimbo = false;
				Owner->Select(); // slot 83
			}
			if (Owner->OldTeam != nullptr) { // +0x434
				Owner->OldTeam->AddMember(Owner, false); // 0x6EA500
			}
			if (!Owner->HaveMegaMission()) { // slot 299
				Owner->SetArchiveTarget(nullptr); // 0x70C610
				Owner->SetTarget(nullptr); // slot 242
				Owner->SetDestination(nullptr, true); // slot 288
			}
			Owner->EnterIdleMode(false, true); // slot 289
			Owner->UpdateSight(false, false, false, nullptr, 0); // slot 290
			CoordStruct location = Owner->Location; // +0x9C
			int const range = Owner->LastSightRange; // +0x260
			MapClass::Instance.RevealArea3(&location, range - 3, range + 3, false); // 0x567DA0
			Victim = nullptr;
			return;
		}
	}
	--Unsorted::ScenarioInit;
	Owner->Health = 0; // +0x6C
	Owner->UnInit(); // slot 62
	Victim = nullptr;
}

// gamemd 0x629FD0 ParasiteClass::Update()
// Neither the owner nor its first weapon is checked for null. The timers'
// clock words get uninitialized stack words in the original, which carry
// no data; they are left alone here.
void ParasiteClass::Update()
{
	if (Victim == nullptr) { // +0x28
		return;
	}
	if (Owner->GetTechnoType()->Naval && Owner->GetTechnoType()->Organic) { // slot 33; +0xCCE, +0xD97
		UpdateSquid(); // 0x6297F0
		return;
	}
	WeaponTypeClass * const weapon = Owner->GetWeapon(0)->WeaponType; // slot 254
	WarheadTypeClass * const warhead = weapon->Warhead; // +0xAC
	CoordStruct const where = Victim->Location; // +0x9C, read before the timer
	if (DamageDeliveryTimer.GetTimeLeft() != 0) { // +0x38, in line
		return;
	}
	DamageDeliveryTimer.StartTime = Unsorted::CurrentFrame; // 0xA8ED84
	DamageDeliveryTimer.TimeLeft = weapon->ROF; // +0xB0
	Victim->ParalysisTimer.StartTime = Unsorted::CurrentFrame; // +0x6A0
	Victim->ParalysisTimer.TimeLeft = warhead->Paralyzes; // +0x170

	// LIBRARY Delta6 Parasite.CullingTarget= (Phobos 0.5): the kinds dealt
	// their whole health.
	bool cull = Victim->WhatAmI() == AbstractType::Infantry; // slot 11
	if constexpr (Library::Points) {
		cull = Library::Delta6::Parasite_Culls(warhead, Victim, cull);
	}
	if (cull) {
		// The infantryman's whole health, defenses ignored.
		int damage = Victim->Health; // +0x6C
		Victim->ReceiveDamage(&damage, 0, warhead, Owner, true, true, nullptr); // slot 91
		return;
	}

	// operator new(0x100) and the constructor; the system lists itself and
	// is not kept.
	CoordStruct const none = ZeroCoords();
	// LIBRARY Delta6 Parasite.ParticleSystem=, Parasite.DisableParticleSystem=
	// (Phobos 0.5): another system, or none.
	ParticleSystemTypeClass * sparks = RulesClass::Instance->DefaultSparkSystem; // +0x1020
	if constexpr (Library::Points) {
		sparks = Library::Delta6::Parasite_Sparks(warhead, sparks);
	}
	if (!Library::Points || sparks != nullptr) {
		GameNew<ParticleSystemClass>(sparks, where, nullptr, nullptr, none, nullptr); // 0x62DC50
	}
	unsigned const raw = Victim->PrimaryFacing.Current().Raw; // +0x388; 0x4C93D0
	if (weapon->Anim.Count != 0) { // +0x104
		AnimTypeClass * const muzzle = weapon->Anim.Items[Direction8(static_cast<unsigned short>(raw))]; // +0xF8
		if (muzzle != nullptr) {
			// operator new(0x1C8); the animation lists itself.
			new AnimClass(muzzle, where, 0, 1, 0x600, 0, false); // 0x421EA0
		}
	}
	// A rock from 2 leptons to one side or the other across the facing:
	// the facing less a quarter turn as a short, less a quarter turn again,
	// times the double at 0x7E2810 (-2 pi / 65534).
	double const side = ScenarioClass::Instance->Random.RandomRanged(0, 1) != 0 ? -2.0 : 2.0; // +0x218; 0x65C7E0
	int const turned = static_cast<short>(static_cast<unsigned short>(raw - 0x3FFF)) - 0x3FFF;
	double const angle = FPU::Chop_Multiply(static_cast<double>(turned), -9.587672516830327e-05);
	double const sine = Math::sin(angle);   // 0x4CACB0
	double const cosine = Math::cos(angle); // 0x4CAD00
	CoordStruct from;
	from.Y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(where.Y), FPU::Chop_Multiply(sine, side))); // 0x7C5F00
	from.X = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(cosine, side), static_cast<double>(where.X)));
	from.Z = where.Z;
	Victim->vt_entry_3D8(&from, 1.5f, false); // slot 246
	int damage = weapon->Damage; // +0xA4
	Victim->ReceiveDamage(&damage, 0, warhead, Owner, false, true, nullptr); // slot 91
}
