#include "building/buildingclass.h"

#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/alpha3.h"
#include "library/alpha5.h"
#include "library/beta3.h"
#include "library/beta4.h"
#include "library/delta1.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma4.h"
#include "library/gamma5.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "saveload/classids.h"
#include "super/superclass.h"
#include "tactical/tacticalclass.h"
#include "types/technotypeclass.h"  // ClassID

// gamemd 0x451E40 BuildingClass::DestroyNthAnim(BuildingAnimSlot)
void BuildingClass::DestroyNthAnim(BuildingAnimSlot slot)
{
	// The animation is deleted through its vtable (slot 8, the deleting
	// destructor) after its pointer is cleared. No other slot value is
	// checked; None (-1) would read the word before the array.
	if (slot == BuildingAnimSlot::All) {
		for (AnimClass *& anim : Anims) {
			if (anim != nullptr) {
				AnimClass * const doomed = anim;
				anim = nullptr;
				delete doomed;
			}
		}
		return;
	}
	AnimClass *& anim = Anims[static_cast<int>(slot)];
	if (anim != nullptr) {
		AnimClass * const doomed = anim;
		anim = nullptr;
		delete doomed;
	}
}

// gamemd 0x4521C0 BuildingClass::DisableTemporal()
void BuildingClass::DisableTemporal()
{
	HasPower = false;
	for (AnimClass * anim : Anims) {
		if (anim != nullptr) {
			anim->Paused = true;
			anim->Unpaused = false;
			anim->PausedAnimFrame = anim->Animation.Value;
			anim->UnderTemporal = true;
		}
	}
}

// gamemd 0x452210 BuildingClass::EnableTemporal()
void BuildingClass::EnableTemporal()
{
	HasPower = true;
	for (AnimClass * anim : Anims) {
		if (anim != nullptr) {
			anim->Paused = false;
			anim->Unpaused = true;
			anim->UnderTemporal = false;
		}
	}
}

#include "abstracttype/abstracttypeclass.h"
#include "buildingtype/buildingtypeclass.h"

// gamemd 0x457620 BuildingClass::IsStrange() const
// A jump into the type's IsVehicle.
bool BuildingClass::IsStrange() const
{
	return Type->IsVehicle();
}

// gamemd 0x459EE0 BuildingClass::GetType() const
ObjectTypeClass * BuildingClass::GetType() const
{
	return Type;
}

// gamemd 0x459ED0 BuildingClass::GetUIName() const
// The type's UIName, read without a null check.
WideChar const * BuildingClass::GetUIName() const
{
	return Type->UIName;
}

// gamemd 0x452630 BuildingClass::CanBeRepaired() const
// (Ghidra's FUN_00452630; the name is the slot's in YRpp's ObjectClass.h)
bool BuildingClass::CanBeRepaired() const
{
	if (Health == 0) {
		return false;
	}
	if (!Type->ClickRepairable) {
		return false;
	}
	if (IsStrange()) { // slot 32: a deployed vehicle
		return false;
	}
	return TechnoClass::CanBeRepaired();
}

// gamemd 0x459EF0 BuildingClass::GetRenderCoords(CoordStruct *) const
// Location with 128 leptons taken off X and Y.
CoordStruct * BuildingClass::GetRenderCoords(CoordStruct * result) const
{
	result->X = Location.X - 128;
	result->Y = Location.Y - 128;
	result->Z = Location.Z;
	return result;
}

// gamemd 0x44E880 BuildingClass::GetPowerDrain()
int BuildingClass::GetPowerDrain() const
{
	if (IsBeingWarpedOut() || !HasPower) { // slot 117
		return 0;
	}
	int drain = Type->Drain;
	if (HasExtraPowerDrain) {
		drain += Type->ExtraPowerDrain;
	}
	if (UpgradeLevel != 0) {
		for (BuildingTypeClass const * upgrade : Upgrades) {
			if (upgrade != nullptr) {
				drain += upgrade->Drain;
			}
		}
	}
	return drain;
}

#include "cell/cellclass.h"
#include "game/globals.h"
#include "infantry/infantryclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "unit/unitclass.h"

// gamemd 0x447AC0 BuildingClass::GetCoords(CoordStruct *) const
CoordStruct * BuildingClass::GetCoords(CoordStruct * result) const
{
	int const height = Type->GetFoundationHeight(false);
	int const width = Type->GetFoundationWidth();
	result->X = Location.X + width * 128 - 128;
	result->Y = Location.Y + height * 128 - 128;
	result->Z = Location.Z;
	return result;
}

// gamemd 0x449410 BuildingClass::GetYSort() const
int BuildingClass::GetYSort() const
{
	return ObjectClass::GetYSort() + (Type->TurretAnimIsVoxel ? 0x20 : 0) - (Type->Gate ? 0x10 : 0);
}

namespace {

// The cell under a lepton position: each coordinate divided by 256
// toward zero, as the two occupation functions inline it.
CellStruct Cell_Of(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

} // namespace

// gamemd 0x453D60 BuildingClass::MarkAllOccupationBits(CoordStruct const &)
void BuildingClass::MarkAllOccupationBits(CoordStruct const & coords)
{
	MapClass::Instance.GetCellAt(Cell_Of(coords))->OccupationFlags |= 0x80;
}

// gamemd 0x453DC0 BuildingClass::UnmarkAllOccupationBits(CoordStruct const &)
void BuildingClass::UnmarkAllOccupationBits(CoordStruct const & coords)
{
	MapClass::Instance.GetCellAt(Cell_Of(coords))->OccupationFlags &= ~0x80u;
}

// gamemd 0x455DA0 BuildingClass::IsUnitFactory() const
bool BuildingClass::IsUnitFactory() const
{
	BuildingTypeClass const * const type = Type;
	if (type->Factory != AbstractType::UnitType && type->Factory != AbstractType::InfantryType
		&& !type->Cloning && !type->UnitRepair) {
		return false;
	}
	return true;
}

// gamemd 0x455D50 BuildingClass::SetDestination(AbstractClass *, bool)
// (Ghidra's FUN_00455D50; the name is the slot's in YRpp's TechnoClass.h)
void BuildingClass::SetDestination(AbstractClass * destination, bool unknown)
{
	if (CurrentMission == Mission::Selling) {
		return;
	}
	if (IsUnitFactory() || Type->ConstructionYard) { // slot 161
		SetArchiveTarget(destination);
	}
	TechnoClass::SetDestination(destination, unknown);
}

// gamemd 0x4500A0 BuildingClass::GetTargetCoords(CoordStruct *) const
CoordStruct * BuildingClass::GetTargetCoords(CoordStruct * result) const
{
	CoordStruct buffer;
	CoordStruct const coords = *GetCoords(&buffer); // slot 18, its answer read
	CoordStruct const & offset = Type->TargetCoordOffset;
	result->X = offset.X + coords.X;
	result->Y = offset.Y + coords.Y;
	result->Z = offset.Z + coords.Z;
	return result;
}

// gamemd 0x44F640 BuildingClass::GetExitCoords(CoordStruct *, int) const
CoordStruct * BuildingClass::GetExitCoords(CoordStruct * result, int unused) const
{
	(void)unused;
	// "No exit" is the CoordStruct at 0x89C848, storage nothing writes but
	// the functions that compare with it, so (0, 0, 0).
	CoordStruct const & exit = Type->ExitCoord;
	if (exit.X == 0 && exit.Y == 0 && exit.Z == 0) {
		// Slot 18 into a local; the three words its answer points at are
		// copied out and the argument answered.
		CoordStruct buffer;
		*result = *GetCoords(&buffer); // slot 18, its answer read
		return result;
	}
	result->X = exit.X + Location.X;
	result->Y = exit.Y + Location.Y;
	result->Z = exit.Z + Location.Z;
	return result;
}

// gamemd 0x458DD0 BuildingClass::CanOccupyFire() const
bool BuildingClass::CanOccupyFire() const
{
	return Type->CanBeOccupied && Type->CanOccupyFire && GetOccupantCount() > 0; // slot 258
}

// gamemd 0x458E00 BuildingClass::GetOccupyRangeBonus() const
int BuildingClass::GetOccupyRangeBonus() const
{
	int const height = Type->GetFoundationHeight(false);
	int const width = Type->GetFoundationWidth();
	if (width < height) {
		return Type->GetFoundationWidth() / 2;
	}
	return Type->GetFoundationHeight(false) / 2;
}

// gamemd 0x44E7B0 BuildingClass::GetPowerOutput()
int BuildingClass::GetPowerOutput() const
{
	if (IsBeingWarpedOut()) { // slot 117
		return 0;
	}
	BuildingTypeClass const * const type = Type;
	int output = type->Power;
	if (HasExtraPowerBonus) {
		output += type->ExtraPowerBonus;
	}
	if ((type->UnitAbsorb || type->InfantryAbsorb) && type->ExtraPowerBonus > 0 && Passengers.NumPassengers > 0) {
		output += type->ExtraPowerBonus * Passengers.NumPassengers;
	}
	if (UpgradeLevel != 0) {
		for (BuildingTypeClass const * upgrade : Upgrades) {
			if (upgrade != nullptr) {
				output += upgrade->Power;
			}
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta3 PowerPlantEnhancer.* (Phobos 0.3).
		output = Library::Delta3::Enhanced_Power(this, output);
	}
	if (output > 0 && HasPower) {
		// Scaled by the health fraction, truncated (the product is the x87's).
		// LIBRARY Delta6 PowerPlant.DamageFactor= (Phobos 0.5).
		return Library::Points ? Library::Delta6::Plant_Output(this, output,
			FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(output), GetHealthPercentage())))
			: FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(output), GetHealthPercentage()));
	}
	return 0;
}

// gamemd 0x457A10 BuildingClass::IsAllFogged()
bool BuildingClass::IsAllFogged() const
{
	CellStruct buffer;
	CellStruct const origin = *GetMapCoords(&buffer); // slot 110, its answer read
	for (CellStruct const * offset = Type->GetFoundationData(false); offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
		// 16-bit sums, as CellStruct's operator+ makes them.
		CellStruct const cell = origin + *offset;
		if ((MapClass::Instance.GetCellAt(cell)->Flags & static_cast<unsigned>(CellFlag::Fogged)) == 0) {
			return false;
		}
	}
	return true;
}

// gamemd 0x4593A0 BuildingClass::UnloadBunker()
void BuildingClass::UnloadBunker()
{
	TechnoClass * const linked = BunkerLinkedItem;
	if (linked == nullptr || linked->WhatAmI() != AbstractType::Unit) {
		return;
	}
	UnitClass * const unit = static_cast<UnitClass *>(linked);
	// The locomotor is asked twice, each time through the COM support's
	// check: E_POINTER (0x7DC720) for a unit without one.
	bool move = true;
	if constexpr (Fixes::Enabled) {
		// FIX UnloadBunkerNoLocomotor: the executable raises a COM error
		// (E_POINTER, 0x7DC720: the game ends) for a unit without a
		// locomotor (+0x674); this unlinks such a unit without moving it.
		move = unit->Locomotor != nullptr;
	}
	if (move) {
		if (unit->Locomotor == nullptr) { // +0x674
			ComSupport::Issue_Error(ComSupport::PointerError);
		}
		unit->Locomotor->Power_On(); // ILocomotion slot 22
		CoordStruct buffer;
		CoordStruct const coords = *GetCoords(&buffer); // slot 18, its answer read
		if (unit->Locomotor == nullptr) {
			ComSupport::Issue_Error(ComSupport::PointerError);
		}
		// One cell toward the south-west, half a cell each way.
		unit->Locomotor->Force_Track(0x47, CoordStruct{coords.X - 128, coords.Y + 128, coords.Z}); // slot 28
	}
	unit->SetSpeedPercentage(1.0); // slot 337
	unit->BunkerLinkedItem = nullptr;
	BunkerLinkedItem = nullptr;
	SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
}

// gamemd 0x455B90 BuildingClass::GetFWFlags()
unsigned BuildingClass::GetFWFlags() const
{
	// The cell under the position (its X and Y read as a Point2D).
	CellClass const * const here = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y});
	unsigned flags = 0;
	for (int facing = 0; facing < 8; facing += 2) {
		ObjectClass const * const object = here->GetNeighbourCell(static_cast<FacingType>(facing))->GetBuilding();
		if (object == nullptr) {
			continue;
		}
		// The neighbour's type is read from its Type field (+0x520).
		BuildingClass const * const building = static_cast<BuildingClass const *>(object);
		if (building->Type->FirestormWall && !building->InLimbo && building->IsAlive) {
			flags |= 1u << ((facing >> 1) & 0x1F);
		}
	}
	return flags;
}

// gamemd 0x4598A0 BuildingClass::IsAbsorbAllowed() (YRpp: TechnoClass::IsAbsorbAllowed)
bool BuildingClass::IsAbsorbAllowed() const
{
	return Type->UnitAbsorb || Type->InfantryAbsorb;
}

// gamemd 0x457C90 BuildingClass::IronCurtain(int, HouseClass *, bool)
void BuildingClass::IronCurtain(int duration, HouseClass * source, bool forceShield)
{
	if (C4Applied) {
		C4Applied = false;
		C4AppliedBy = nullptr;
		// The timer is started on the current frame with nothing left; its
		// clock word takes an uninitialized stack word in the original, left
		// alone here.
		C4Timer.StartTime = Unsorted::CurrentFrame;
		C4Timer.TimeLeft = 0;
	}
	TechnoClass::IronCurtain(duration, source, forceShield);
}

// gamemd 0x458DB0 BuildingClass::IsArmed() const
bool BuildingClass::IsArmed() const
{
	if (CanOccupyFire()) { // slot 256
		return true;
	}
	return TechnoClass::IsArmed();
}

// gamemd 0x459E80 BuildingClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL BuildingClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x0E272DC6, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24.
	*id = ClassIds::Building;
	return 0;
}

// gamemd 0x449A40 BuildingClass::Mission_AreaGuard()
int BuildingClass::Mission_AreaGuard()
{
	return Mission_Guard(); // through the vtable (slot 135)
}

// gamemd 0x449A50 BuildingClass::Mission_Construction()
int BuildingClass::Mission_Construction()
{
	if (MissionStatus == 0) { // +0xBC
		BeginMode(0); // 0x447780
		SendToFirstLink(RadioCommand::RequestBeginProduction); // slot 157
		int sound = Type->BuildupSound; // +0x520; +0xE6C
		if (sound == -1) {
			sound = RulesClass::Instance->Construction; // +0x6C8
		}
		if (sound != -1) {
			CoordStruct const where = Location; // +0x9C, copied
			VocClass::PlayAt(sound, where, &Audio7); // 0x7509E0; +0x6A0
		}
		NeedsRedraw = true; // +0x80
		MissionStatus = 1;
	} else if (MissionStatus == 1) {
		NeedsRedraw = true;
		CoordStruct const where = Location;
		VocClass::UpdateAt(where, &Audio7); // 0x750D40
		if (IsReadyToCommence) { // +0x6DD
			SendToFirstLink(RadioCommand::RequestEndProduction);
			SendToFirstLink(RadioCommand::NotifyUnlink);
			BeginMode(1);
			Place(false); // slot 311
			QueueMission(Mission::Guard, false); // slot 122
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 (Ares 0.1): a built post lights its fences.
				Library::Gamma1::Finish_Post(this);
				// LIBRARY Delta1 Deployed.RememberTarget= (Phobos 0.1).
				Library::Delta1::Construction_Done(this);
			}
			if (!Type->LaserFence) { // +0x16BF
				// The byte becomes the high byte of the facing; the upper
				// word of the stack temporary is not set (0 here).
				DirStruct const facing{static_cast<unsigned short>((Type->field_ED8 & 0xFF) << 8), 0}; // +0xED8
				PrimaryFacing.SetCurrent(facing); // 0x4C9300; +0x388
			}
			Type->ClearBuildUp(); // 0x465AF0
			Audio7.EndLooping(); // 0x406060
		}
	}
	return 1;
}

// gamemd 0x4525F0 BuildingClass::IsTraversable()
bool BuildingClass::IsTraversable() const
{
	if (!Type->Gate) {
		return true;
	}
	if (GetCurrentMission() == Mission::Open && UnloadTimer.AreStates01()) { // slot 97
		return true;
	}
	return false;
}

// gamemd 0x452540 BuildingClass::MakeTraversable()
bool BuildingClass::MakeTraversable()
{
	if (!Type->Gate) {
		return true;
	}
	if (GetCurrentMission() != Mission::Open || UnloadTimer.AreStates10() || UnloadTimer.AreStates00()) {
		ForceMission(Mission::None);        // slot 124
		QueueMission(Mission::Open, false); // slot 122
		NextMission();                      // slot 123
		return false;
	}
	// IsTraversable inlined (its gate test cannot fail here).
	if (!Type->Gate) {
		return true;
	}
	if (GetCurrentMission() != Mission::Open) {
		return false;
	}
	return UnloadTimer.AreStates01();
}

// gamemd 0x43E900 BuildingClass::GetZAdjustment() const
int BuildingClass::GetZAdjustment() const
{
	int const adjustment = -TacticalClass::AdjustForZ(GetZ()); // slot 116
	if (Type->TurretAnimIsVoxel) {
		return Type->BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)].ZAdjust + adjustment;
	}
	return adjustment;
}

// gamemd 0x4527D0 BuildingClass::HasTurret() const
bool BuildingClass::HasTurret() const
{
	if (Type->Turret) {
		return true;
	}
	// The count is a signed byte in the executable, and nothing keeps the
	// loop inside the three upgrade slots; a count over 3 would read the
	// fields behind them there, here the walk ends with the array.
	int const count = static_cast<signed char>(UpgradeLevel);
	for (int i = 0; i < count && i < 3; ++i) {
		if (Upgrades[i] != nullptr && Upgrades[i]->Turret) {
			return true;
		}
	}
	return false;
}

// gamemd 0x456F80 BuildingClass::GetFlashingIntensity(int) const
int BuildingClass::GetFlashingIntensity(int intensity) const
{
	if ((Flashing.DurationRemaining & 2) == 2) {
		if (intensity > 1500) {
			return intensity - 500;
		}
		intensity += 500;
	}
	return intensity;
}

// gamemd 0x457CE0 BuildingClass::CanBeOccupiedBy(InfantryClass*)
bool BuildingClass::CanBeOccupiedBy(InfantryClass const * infantry) const
{
	// LIBRARY Delta4 (Phobos 0.4): not one taken off the map.
	if (infantry == nullptr || !Type->CanBeOccupied
		|| CurrentMission == Mission::Construction || CurrentMission == Mission::Selling
		|| (Library::Points && Library::Delta4::Removed_Building(this))) {
		return false;
	}
	CoordStruct center;
	if (!MapClass::Instance.IsWithinUsableArea(*GetCoords(&center)) || IsBeingWarpedOut()) {
		return false;
	}
	InfantryTypeClass const * const soldier = infantry->Type;
	if (soldier->Occupier) {
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 CanBeOccupiedBy= (Ares 0.2): only the listed
			// infantry.
			if (!Library::Gamma2::May_Occupy(Type, soldier)) {
				return false;
			}
			// LIBRARY Gamma11 Passengers.Allowed=, .Disallowed= on any type
			// (Ares 2.0; Gamma 7's lists).
			if (!Library::Gamma7::Passenger_Allowed(Type, infantry)) {
				return false;
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 Bunker.Raidable= (Ares 0.1): an empty one takes
			// anybody's.
			if (Library::Gamma1::Raidable_By(this, infantry)) {
				return GetOccupantCount() != Type->MaxNumberOccupants
					&& !(Library::Gamma6::Red_Refuses(this) && !Library::Beta4::Red_Takes(this))
					&& !infantry->IsMindControlled();
			}
		}
		// Room is tested with "not equal", so a building that somehow holds
		// more than MaxNumberOccupants would still let people in. LIBRARY
		// Gamma6 (Ares 0.6), Beta4 fix 34 (NPatch Extended): a Battle Bunker
		// at red health takes infantry.
		// LIBRARY Gamma12 (Ares 3.0p1): in a campaign, player-controlled
		// allies' infantry count as the owner's.
		// LIBRARY Beta6 (NPSE 2.0): not a neutral one with a TechLevel.
		return (Owner == infantry->Owner
				   || (Owner->Type->MultiplayPassive && !(Library::Points && Library::Beta4::Neutral_Locked(this)))
				   || (Library::Points && Library::Gamma12::Campaign_Occupier(this, infantry)))
			&& GetOccupantCount() != Type->MaxNumberOccupants
			&& !(Library::Points ? Library::Gamma6::Red_Refuses(this) && !Library::Beta4::Red_Takes(this) : IsRedHP())
			&& !infantry->IsMindControlled();
	}
	if (soldier->Assaulter) {
		if constexpr (Library::Points) {
			// LIBRARY Gamma7 Assaulter.Level= (Ares 0.A).
			if (!Library::Gamma7::May_Assault(Type, soldier)) {
				return false;
			}
		}
		return !Owner->IsAlliedWith(infantry) && GetOccupantCount() != 0;
	}
	return false;
}

// gamemd 0x43EF90 BuildingClass::GetShapeNumber()
int BuildingClass::GetShapeNumber() const
{
	BuildingTypeClass const * const type = Type;
	int frame = Animation.Value;
	if (type->LaserFence) {
		return static_cast<int>(LaserFenceFrame);
	}
	if (type->FirestormWall) {
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): its connections, lit while on.
			return Library::Gamma1::Firestorm_Frame(this, static_cast<int>(FirestormWallFrame));
		} else {
			return static_cast<int>(FirestormWallFrame);
		}
	}
	RulesClass const * const rules = RulesClass::Instance;
	if (BState == 0) {
		// The construction animation (state 0). A gate's runs backward, and
		// so does the one of a building that is being sold; a gate being
		// sold is therefore reversed twice and plays forward again.
		auto const & buildup = type->BuildingAnimFrame[0];
		if (type->Gate) {
			frame = buildup.Count + buildup.Start - frame - 1;
		}
		if (GetCurrentMission() != Mission::Selling) {
			return frame;
		}
		// The original indexes the frames by BState here, which is 0.
		return buildup.Count + buildup.Start - frame - 1;
	}
	if (type->CanBeOccupied) {
		// A garrisonable building has four frames: empty, empty and
		// damaged, garrisoned, garrisoned and damaged. Damaged is red
		// health, or yellow for a type with a positive TechLevel.
		frame = GetOccupantCount() > 0 ? 2 : 0;
		if (GetHealthPercentage() <= rules->ConditionRed
			|| (GetTechnoType()->TechLevel > 0 && GetHealthPercentage() <= rules->ConditionYellow)) {
			++frame;
		}
		// A type nobody can build (TechLevel -1) has no fourth frame.
		if (type->TechLevel == -1 && frame == 3) {
			return 1;
		}
		return frame;
	}
	if (type->Gate) {
		// A gate at rest: the first frame, or the first of the damaged
		// set that follows the GateStages + 1 frames of the healthy one.
		if (rules->ConditionYellow < GetHealthPercentage()) {
			return 0;
		}
		return type->GateStages + 1;
	}
	if (rules->ConditionYellow < GetHealthPercentage()) {
		return frame;
	}
	if (BState != 1) {
		// The damaged frames follow the last frame of the idle, active,
		// and the two auxiliary animations (states 1, 2, 4 and 5; 3 is
		// not looked at).
		int last = type->BuildingAnimFrame[1].Start + type->BuildingAnimFrame[1].Count;
		static int const Others[] = {2, 4, 5};
		for (int const state : Others) {
			int const end = type->BuildingAnimFrame[state].Start + type->BuildingAnimFrame[state].Count;
			if (last <= end) {
				last = end;
			}
		}
		return frame + last;
	}
	// Idle (state 1) and damaged: the next frame.
	return frame + 1;
}

// gamemd 0x459870 BuildingClass::GetAntiAirValue() const
int BuildingClass::GetAntiAirValue() const
{
	return Type->AntiAirValue;
}

// gamemd 0x459880 BuildingClass::GetAntiArmorValue() const
int BuildingClass::GetAntiArmorValue() const
{
	return Type->AntiArmorValue;
}

// gamemd 0x459890 BuildingClass::GetAntiInfantryValue() const
int BuildingClass::GetAntiInfantryValue() const
{
	return Type->AntiInfantryValue;
}

#include "game/initialvalues.h"
#include "infantrytype/infantrytypeclass.h"
#include "unittype/unittypeclass.h"

DynamicVectorClass<BuildingClass *> & BuildingClass::Array = InitialValues::BuildingClass_Array;

// gamemd 0x459840 BuildingClass::GetSecretProduction() const
TechnoTypeClass * BuildingClass::GetSecretProduction() const
{
	BuildingTypeClass const * const type = Type;
	if (type->SecretInfantry != nullptr) {
		return type->SecretInfantry;
	}
	if (type->SecretUnit != nullptr) {
		return type->SecretUnit;
	}
	if (type->SecretBuilding != nullptr) {
		return type->SecretBuilding;
	}
	return SecretProduction;
}

// gamemd 0x457630 BuildingClass::FirstActiveSWIdx()
int BuildingClass::FirstActiveSWIdx() const
{
	int const index = Type->SuperWeapon;
	if (index != -1) {
		// Unchecked, as in the original: the index of a superweapon type
		// reads the array of superweapon instances.
		BuildingTypeClass const * const aux = SuperClass::Array.Items[index]->Type->AuxBuilding;
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): an upgrade in place will do;
			// Gamma7 (Ares 0.9): no longer.
			if (aux != nullptr && Owner->ActiveBuildingTypes.GetItemCount(aux->ArrayIndex) == 0
				&& !(Library::Gamma7::Upgrade_Aux_Counts() && Library::Gamma1::Has_Upgrade(Owner, aux))) {
				return -1;
			}
		} else {
			if (aux != nullptr && Owner->ActiveBuildingTypes.GetItemCount(aux->ArrayIndex) == 0) {
				return -1;
			}
		}
	}
	return Type->SuperWeapon;
}

// gamemd 0x457690 BuildingClass::SecondActiveSWIdx()
int BuildingClass::SecondActiveSWIdx() const
{
	int const index = Type->SuperWeapon2;
	if (index != -1) {
		BuildingTypeClass const * const aux = SuperClass::Array.Items[index]->Type->AuxBuilding;
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): an upgrade in place will do;
			// Gamma7 (Ares 0.9): no longer.
			if (aux != nullptr && Owner->ActiveBuildingTypes.GetItemCount(aux->ArrayIndex) == 0
				&& !(Library::Gamma7::Upgrade_Aux_Counts() && Library::Gamma1::Has_Upgrade(Owner, aux))) {
				return -1;
			}
		} else {
			if (aux != nullptr && Owner->ActiveBuildingTypes.GetItemCount(aux->ArrayIndex) == 0) {
				return -1;
			}
		}
	}
	return Type->SuperWeapon2;
}

#include "bullettype/bullettypeclass.h"
#include "scenario/scenarioclass.h"
#include "types/weapontypeclass.h"

// gamemd 0x44EB10 BuildingClass::GetCrew() const
InfantryTypeClass * BuildingClass::GetCrew() const
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma5 Crew.EngineerChance=, Crew.TechnicianChance=,
		// Survivor.Side#=, [Side] Engineer=, Technician= (Ares 0.5).
		if (Library::Gamma5::In_Series()) {
			return Library::Gamma5::Building_Crew(this);
		}
	}
	// The number is drawn before the type is looked at (kept: every
	// building that never changed hands advances the generator).
	if (!HasBeenCaptured
		&& ScenarioClass::Instance->Random.RandomRanged(0, 99) < 25
		&& Type->Factory == AbstractType::BuildingType) {
		return RulesClass::Instance->Engineer;
	}
	return TechnoClass::GetCrew();
}

// gamemd 0x451330 BuildingClass::GetCrewCount() const
int BuildingClass::GetCrewCount() const
{
	if (NoCrew || !Type->Crewed) { // +0x6E0, +0xCCD
		return 0;
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha3 FourthSurvivorDivisor (1.06): the fourth side's
		// building gives one survivor (the help: the key "is only known to
		// allow one survivor"); gamemd none.
		// LIBRARY Beta3 side SurvivorDivisor= (NPatch AE): any side's own
		// divisor, counted as gamemd counts with its own; Gamma1 (Ares 0.1)
		// the same.
		int own = Library::Beta3::Survivors(this);
		if (own == -1) {
			own = Library::Gamma1::Survivors(this);
		}
		if (own != -1) {
			return own;
		}
		int const survivors = Library::Alpha3::Fourth_Survivors(Owner->SideIndex);
		if (survivors != -1) {
			return survivors;
		}
	}
	int divisor;
	switch (Owner->SideIndex) { // +0x1E8
	case 0:
		divisor = RulesClass::Instance->AlliedSurvivorDivisor; // +0x14F8
		break;
	case 1:
		divisor = RulesClass::Instance->SovietSurvivorDivisor; // +0x14FC
		break;
	case 2:
		divisor = RulesClass::Instance->ThirdSurvivorDivisor; // +0x1500
		break;
	default:
		return 0;
	}
	if (divisor == 0) {
		return 0;
	}
	if (HasBeenCaptured) { // +0x6E3
		divisor += divisor;
	}
	int const crew = Type->GetRefund(Owner, false) / divisor; // slot 46 of the type
	if (crew < 1) {
		return 1;
	}
	return crew > 5 ? 5 : crew;
}

// gamemd 0x4555D0 BuildingClass::IsPowerOnline() const
bool BuildingClass::IsPowerOnline() const
{
	if (!HasPower && Overpowerers.Count < 2) {
		return false;
	}
	if (static_cast<int>(EMPLockRemaining) > 0) {
		return false;
	}
	if (Health == 0) {
		return false;
	}
	// fcomp against 1.0 (0x7E1718) with the C0 flag: less than, or not a
	// number. GetPowerPercentage answers exactly 1.0 for a house with
	// enough power.
	// LIBRARY Gamma12 Battery.KeepOnline= (Ares 3.0): whatever the power.
	if (Type->Powered && Type->Drain > 0 && !(Owner->GetPowerPercentage() >= 1.0) && Overpowerers.Count < 2
		&& (Library::Points ? !Library::Gamma12::Kept_Online(this) : true)) {
		return false;
	}
	if (Type->PoweredSpecial && (Library::Points ? !Library::Gamma12::Kept_Online(this) : true)) {
		// What is left of the house's blackout (the timer read in line).
		CDTimerClass const & blackout = Owner->PowerBlackoutTimer;
		int left = blackout.TimeLeft;
		if (blackout.StartTime != -1) {
			int const passed = Unsorted::CurrentFrame - blackout.StartTime;
			left = passed < left ? left - passed : 0;
		}
		if (left != 0) {
			return false;
		}
		if (Owner->IsBeingDrained) {
			return false;
		}
	}
	if (Type->NeedsEngineer && !HasEngineer) {
		return false;
	}
	if (GetCurrentMission() == Mission::Construction) { // slot 97
		return false;
	}
	return GetCurrentMission() != Mission::Selling; // asked again
}

// gamemd 0x443B90 BuildingClass::SetTarget(AbstractClass*)
void BuildingClass::SetTarget(AbstractClass * target)
{
	if (CurrentMission == Mission::Selling || !IsPowerOnline()) { // slot 212
		TechnoClass::SetTarget(nullptr);
		return;
	}
	if (target == nullptr
		|| GetWeapon(0)->WeaponType == nullptr                 // slot 254
		|| GetWeapon(0)->WeaponType->Projectile->AA            // asked again
		|| IsCloseEnoughToAttack(target)) {                    // slot 235
		TechnoClass::SetTarget(target);
		return;
	}
	TechnoClass::SetTarget(nullptr);
	if (!Type->TickTank && !Type->Artillary) {
		return;
	}
	if (Owner->IsControlledByHuman()) {
		return;
	}
	if (IsUnderEMP()) { // slot 223
		return;
	}
	QueueMission(Mission::Selling, false); // slot 122
	NextMission();                         // slot 123
}

// gamemd 0x4513D0 BuildingClass::GetImage() const
SHPStruct * BuildingClass::GetImage() const
{
	// Both are tail jumps through the type's vtable.
	if (BState != 0 && ActuallyPlacedOnMap) { // +0x534, +0x6E4
		return Type->GetImage(); // +0x520; slot 39
	}
	return Type->LoadBuildup(); // slot 48
}

#include "game/initialvalues.h"

namespace {

// What both disguise-detector slots share: the cell to work from and the
// walk over the circle.
template<class Visit>
void AroundBuilding(BuildingClass const * building, CellStruct cell, int range, Visit visit)
{
	// 0x89C818: this file's copy of the zero cell.
	if (cell.X == InitialValues::g_89c818 && cell.Y == InitialValues::g_89c81a) {
		CoordStruct where;
		building->GetCoords(&where); // slot 18
		cell.X = static_cast<short>((where.X + ((where.X >> 31) & 0xFF)) >> 8);
		cell.Y = static_cast<short>((where.Y + ((where.Y >> 31) & 0xFF)) >> 8);
	}
	for (int dy = -range; dy < range; ++dy) {
		for (int dx = -range; dx < range; ++dx) {
			if (dx * dx + dy * dy < range * range) {
				CellStruct const at{static_cast<short>(cell.X + dx), static_cast<short>(cell.Y + dy)};
				visit(MapClass::Instance.GetCellAt(at));
			}
		}
	}
}

} // namespace

// gamemd 0x455A80 BuildingClass::DisguiseDetectorActivate(CellStruct)
void BuildingClass::DisguiseDetectorActivate(CellStruct cell)
{
	if (!IsPowerOnline()) { // slot 212
		return;
	}
	int const range = Type->DetectDisguiseRange;                      // +0x520, +0x5F4
	unsigned const owner = static_cast<unsigned>(Owner->ArrayIndex);  // +0x21C, +0x30
	AroundBuilding(this, cell, range, [owner](CellClass * under) { under->DisguiseSensors_AddOfHouse(owner); });
}

// gamemd 0x455980 BuildingClass::DisguiseDetectorDeactivate(CellStruct)
void BuildingClass::DisguiseDetectorDeactivate(CellStruct cell)
{
	int const range = Type->DetectDisguiseRange;
	unsigned const owner = static_cast<unsigned>(Owner->ArrayIndex);
	AroundBuilding(this, cell, range, [owner](CellClass * under) { under->DisguiseSensors_RemOfHouse(owner); });
}

#include "foggedobject/foggedobjectclass.h"

// gamemd 0x457AA0 BuildingClass::FreezeInFog(DynamicVectorClass<FoggedObjectClass*>*, CellClass*, bool)
void BuildingClass::FreezeInFog(DynamicVectorClass<FoggedObjectClass *> * list, CellClass * cell, bool flag)
{
	CellStruct const * foundation = Type->GetFoundationData(false); // +0x520; type slot 36
	Deselect(); // slot 84
	// A failed allocation leaves a null entry in the lists, as in the
	// original.
	FoggedObjectClass * const fogged = new (std::nothrow) FoggedObjectClass(this, flag);
	CellStruct buffer;
	CellStruct const origin = *GetMapCoords(&buffer); // slot 110: its answer read
	for (; !(foundation->X == 0x7FFF && foundation->Y == 0x7FFF); ++foundation) {
		// 16-bit sums.
		CellStruct const at{static_cast<short>(foundation->X + origin.X), static_cast<short>(foundation->Y + origin.Y)};
		CellClass * const here = MapClass::Instance.GetCellAt(at); // 0x87F7E8
		if (cell != nullptr && here == cell) {
			list->AddItem(fogged); // inlined
			continue;
		}
		if (here->FoggedObjects == nullptr) { // +0x28
			here->FoggedObjects = new (std::nothrow) DynamicVectorClass<FoggedObjectClass *>();
			if constexpr (Fixes::Enabled) {
				// FIX FogListNotMade: the executable calls through the null
				// list when this allocation fails (a fault); this skips the
				// cell.
				if (here->FoggedObjects == nullptr) {
					continue;
				}
			}
			here->FoggedObjects->SetCapacity(1, nullptr); // slot 2
			here->FoggedObjects->CapacityIncrement = 1;    // +0x14
		}
		here->FoggedObjects->AddItem(fogged); // inlined
	}
}

namespace {

// Every unit, infantry and aircraft standing on the cell hears of the
// change in sensing (TechnoClass slot 264).
void TellFeetSensed(CellClass * under)
{
	for (ObjectClass * object = under->FirstObject; object != nullptr; object = object->NextObject) { // +0xE4; +0x30
		AbstractType const kind = object->WhatAmI();
		if (kind == AbstractType::Unit || kind == AbstractType::Infantry || kind == AbstractType::Aircraft) {
			static_cast<TechnoClass *>(object)->Sensed();
		}
	}
}

} // namespace

// gamemd 0x455820 BuildingClass::SensorArrayActivate(CellStruct)
void BuildingClass::SensorArrayActivate(CellStruct cell)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma5 sensor arrays (Ares 0.5): on once, the owner and
		// the range kept for switching off. LIBRARY Beta4 fix 12 (NPatch
		// Extended): the same, so a powered array senses while powered.
		if (Library::Gamma5::Sensors_Tracked()) {
			unsigned house = 0;
			int range = 0;
			if (Library::Gamma5::Sensor_Start(this, &house, &range)) {
				AroundBuilding(this, cell, range, [house](CellClass * under) {
					under->Sensors_AddOfHouse(house);
					TellFeetSensed(under);
				});
			}
			return;
		}
	}
	if (!IsPowerOnline()) { // slot 212
		return;
	}
	int const range = Type->SensorsSight;                             // +0x520, +0x5F0
	unsigned const owner = static_cast<unsigned>(Owner->ArrayIndex);  // +0x21C, +0x30
	AroundBuilding(this, cell, range, [owner](CellClass * under) {
		under->Sensors_AddOfHouse(owner);
		TellFeetSensed(under);
	});
}

// gamemd 0x4556D0 BuildingClass::SensorArrayDeactivate(CellStruct)
void BuildingClass::SensorArrayDeactivate(CellStruct cell)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma5 sensor arrays (Ares 0.5): off with the owner and
		// range it went on with (Beta 4's fix 12 too).
		if (Library::Gamma5::Sensors_Tracked()) {
			unsigned house = 0;
			int range = 0;
			if (Library::Gamma5::Sensor_Stop(this, &house, &range)) {
				AroundBuilding(this, cell, range, [house](CellClass * under) {
					under->Sensors_RemOfHouse(house);
					TellFeetSensed(under);
				});
			}
			return;
		}
	}
	// Quirk: the radius is the type's CloakRadiusInCells, read as a signed
	// byte, where Activate used SensorsSight.
	int const range = static_cast<signed char>(Type->CloakRadiusInCells); // type +0x1707
	unsigned const owner = static_cast<unsigned>(Owner->ArrayIndex);
	AroundBuilding(this, cell, range, [owner](CellClass * under) {
		under->Sensors_RemOfHouse(owner);
		TellFeetSensed(under);
	});
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for BuildingClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4EF580 VectorClass<BuildingClass *>::~VectorClass() (deleting)
// gamemd 0x4EF5D0 DynamicVectorClass<BuildingClass *>::~DynamicVectorClass() (deleting)
template VectorClass<BuildingClass *>::~VectorClass();
// gamemd 0x4E9460 VectorClass<BuildingClass *>::operator==(VectorClass<BuildingClass *> const &) const
template bool VectorClass<BuildingClass *>::operator==(VectorClass<BuildingClass *> const &) const;
// gamemd 0x4E94A0 VectorClass<BuildingClass *>::SetCapacity(int, BuildingClass * *)
template bool VectorClass<BuildingClass *>::SetCapacity(int, BuildingClass * *);
// gamemd 0x4E95E0 DynamicVectorClass<BuildingClass *>::SetCapacity(int, BuildingClass * *)
template bool DynamicVectorClass<BuildingClass *>::SetCapacity(int, BuildingClass * *);
// gamemd 0x4E9550 VectorClass<BuildingClass *>::Clear()
template void VectorClass<BuildingClass *>::Clear();
// gamemd 0x4E82F0 DynamicVectorClass<BuildingClass *>::Clear()
template void DynamicVectorClass<BuildingClass *>::Clear();
// gamemd 0x4E9580 VectorClass<BuildingClass *>::FindItemIndex(BuildingClass * const &) const
template int VectorClass<BuildingClass *>::FindItemIndex(BuildingClass * const &) const;
// gamemd 0x4E9690 DynamicVectorClass<BuildingClass *>::FindItemIndex(BuildingClass * const &) const
template int DynamicVectorClass<BuildingClass *>::FindItemIndex(BuildingClass * const &) const;
// gamemd 0x4E95C0 VectorClass<BuildingClass *>::GetItemIndex(BuildingClass * const *) const
// gamemd 0x4E8320 VectorClass<BuildingClass *>::GetItemIndex(BuildingClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<BuildingClass *>::GetItemIndex(BuildingClass * const *) const;
// gamemd 0x4E8340 VectorClass<BuildingClass *>::GetItem(int) const
template BuildingClass * VectorClass<BuildingClass *>::GetItem(int) const;
// gamemd 0x45AE10 DynamicVectorClass<BuildingClass *>::RemoveItem(int)
// (the same instructions as 0x45ADD0; the destructor's removal from Array
// and SecretLabs)
template bool DynamicVectorClass<BuildingClass *>::RemoveItem(int);

#include "game/initialvalues.h"

DynamicVectorClass<BuildingClass *> & BuildingClass::SecretLabs = InitialValues::g_8b41e0; // 0x8B41E0

// gamemd 0x442C40 BuildingClass::Init()
// (Ghidra's FUN_00442C40; slot 9 of BuildingClass's vtable.)
void BuildingClass::Init()
{
	TechnoClass::Init();
	if (Owner != nullptr) {
		OwnerCountryIndex = Owner->Type->ArrayIndex;
		Owner->AddTracking(this);
	}
	if (BuildingTypeClass const * const type = Type) {
		// LIBRARY Delta3 InitialStrength= (Phobos 0.3).
		Health = Library::Points ? Library::Delta3::Initial_Strength(type) : type->Strength;
		EstimatedHealth = Library::Points ? Library::Delta3::Initial_Strength(type) : type->Strength;
		if constexpr (Library::Points) {
			// LIBRARY Alpha5 Cloakable (1.08): buildings too.
			// Gamma2 (Ares 0.2) too.
			if (Library::Alpha5::Cloakable_Any() || Library::Gamma2::Cloakable_Any()) {
				Cloakable = type->Cloakable;
			}
		}
		Ammo = type->InitialAmmo == -1 ? type->Ammo : type->InitialAmmo;
		PrimaryFacing.SetROT(type->ROT);
		if (Type->LoadBuildup() == nullptr) { // slot 48
			AI_Sellable = false; // the low byte of the null answer
		} else {
			Type->ClearBuildUp();
			HasBuildUp = true;
		}
		if (Owner != nullptr && Owner->WarFactoryInfiltrated && !Type->Naval && Type->Trainable
			&& Type->UndeploysInto != nullptr) {
			Veterancy.SetVeteran(true);
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma4 VeteranBuildings= (Ares 0.4).
			if (Owner != nullptr && Library::Gamma4::Veteran_Building(Owner->Type, Type)) {
				Veterancy.SetVeteran(true);
			}
			// LIBRARY Gamma6 Academy.* (Ares 0.8).
			Library::Gamma6::Academy(this);
		}
	}
	if (Type == nullptr || !Type->SecretLab) {
		return;
	}
	SecretLabs.AddItem(this); // inlined in the executable
}

// gamemd 0x457770 BuildingClass::IsReadyToCloak() const
// (Ghidra's FUN_00457770; slot 168 of BuildingClass's vtable.)
bool BuildingClass::IsReadyToCloak() const
{
	if (!TechnoClass::IsReadyToCloak()) {
		return false;
	}
	CellStruct temporary;
	CellStruct const base = *GetMapCoords(&temporary); // slot 110
	int const width = Type->GetFoundationWidth();
	int const height = Type->GetFoundationHeight(false);
	for (int dx = -1; dx <= width; ++dx) {
		for (int dy = -1; dy <= height; ++dy) {
			CellStruct const where{static_cast<short>(base.X + dx), static_cast<short>(base.Y + dy)};
			Point2D const corner{0, 0};
			ObjectClass * found = MapClass::Instance.GetCellAt(where)->FindTechnoNearestTo(corner, false, nullptr);
			if (found == this) {
				found = MapClass::Instance.GetCellAt(where)->GetInfantry(false);
			}
			if (found != nullptr) {
				TechnoClass * const techno = static_cast<TechnoClass *>(found);
				if (techno->Owner != Owner && techno->GetTechnoType()->Sensors) { // slot 33
					return false;
				}
			}
		}
	}
	return true;
}

// gamemd 0x4578C0 BuildingClass::ShouldNotBeCloaked() const
// (Ghidra's FUN_004578C0; slot 169 of BuildingClass's vtable.)
bool BuildingClass::ShouldNotBeCloaked() const
{
	if (TechnoClass::ShouldNotBeCloaked()) { // 0x6FBC90
		return true;
	}
	CellStruct temporary;
	CellStruct const base = *GetMapCoords(&temporary); // slot 110
	int const width = Type->GetFoundationWidth();          // +0x520; 0x45EC90
	int const height = Type->GetFoundationHeight(false);   // 0x45ECA0
	for (int dx = -1; dx <= width; ++dx) {
		for (int dy = -1; dy <= height; ++dy) {
			// The cell's words are the 16-bit sums (the original adds the
			// counters to the packed cell and keeps the low words).
			CellStruct const where{static_cast<short>(base.X + dx), static_cast<short>(base.Y + dy)};
			Point2D const corner{0, 0};
			ObjectClass * found = MapClass::Instance.GetCellAt(where)->FindTechnoNearestTo(corner, false, nullptr); // 0x5657A0; 0x47C3D0
			if (found == this) {
				found = MapClass::Instance.GetCellAt(where)->GetInfantry(false); // 0x47EC40
			}
			if (found != nullptr) {
				TechnoClass * const techno = static_cast<TechnoClass *>(found);
				if (techno->Owner != Owner && techno->GetTechnoType()->Sensors) { // +0x21C; slot 33; +0xC9D
					return true;
				}
			}
		}
	}
	return false;
}

#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "tactical/tacticalclass.h"

// gamemd 0x43CEA0 BuildingClass::DrawIfVisible(RectangleStruct *, bool, DWORD)
// (Ghidra's FUN_0043CEA0; slot 65 of BuildingClass's vtable, YRpp's name.
// From the disassembly: the pseudocode drops the arguments of the calls.)
bool BuildingClass::DrawIfVisible(RectangleStruct * bounds, bool force, unsigned unknown)
{
	if (!Unsorted::ArmageddonMode && Game::hWnd != nullptr) { // 0xA8ED6B, 0xB73550
		if (!force && !NeedsRedraw) { // +0x80
			return false;
		}
		if (!IsOnMap) { // +0x74
			return false;
		}
		if (InLimbo) { // +0x81
			return false;
		}
	}
	NeedsRedraw = false;
	RectangleStruct cut;
	Drawing::Intersect(&cut, *bounds, DSurface::ViewBounds, nullptr, nullptr); // 0x886FA0
	*bounds = cut;

	int const viewX = DSurface::ViewBounds.X;
	int const viewY = DSurface::ViewBounds.Y;
	RectangleStruct picture;
	GetRenderDimensions(&picture); // slot 75
	int const left = picture.X + viewX;
	int const top = picture.Y + viewY;
	int const right = picture.Width + left;
	int const bottom = picture.Height + top;
	if (bounds->X >= right || bounds->Y >= bottom || bounds->X + bounds->Width <= left
		|| bounds->Y + bounds->Height <= top) {
		return false;
	}

	CoordStruct where;
	Point2D point;
	TacticalClass::Instance->CoordsToClient(GetRenderCoords(&where), &point); // slot 43
	if (bounds->X > DSurface::ViewBounds.X) {
		point.X += DSurface::ViewBounds.X - bounds->X;
	}
	if (bounds->Y > DSurface::ViewBounds.Y) {
		point.Y += DSurface::ViewBounds.Y - bounds->Y;
	}
	if (static_cast<unsigned char>(unknown) != 0) {
		if (!IsFogged) { // +0x6E7
			Draw(point, *bounds); // slot 313
		}
	} else {
		DrawIt(&point, bounds); // slot 69
	}
	return true;
}
