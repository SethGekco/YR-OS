#include "building/buildingclass.h"

#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"

namespace {

// The lid animation of `slot` (SpecialThree or SpecialFour) for the
// building's health: the Damaged name at or below ConditionYellow (and
// for an unordered health), else the plain one; nothing for an empty
// name. The health is asked each time.
void PlayLid(BuildingClass * building, BuildingAnimSlot slot)
{
	double const health = building->GetHealthPercentage(); // 0x5F5C60
	bool const damaged = !(health > RulesClass::Instance->ConditionYellow); // +0x1700
	BuildingTypeClass::BuildingAnimData const & data = building->Type->BuildingAnim[static_cast<int>(slot)]; // +0x520
	char const * const name = damaged ? data.Damaged : data.Anim;
	if (name[0] != '\0') {
		building->PlayAnim(name, slot, damaged, false, 0); // 0x451890
	}
}

// Whether `unit` stands on `building` (defined after UpdateBunker, the
// function its fix is listed under).
bool RestsInside(FootClass * unit, BuildingClass const * building);

} // namespace

// gamemd 0x459470 BuildingClass::ClearBunker()
void BuildingClass::ClearBunker()
{
	DestroyNthAnim(BuildingAnimSlot::Special); // 0x451E40
	DestroyNthAnim(BuildingAnimSlot::SpecialTwo);
	if (BunkerLinkedItem == nullptr) { // +0x2E4
		return;
	}
	if (RulesClass::Instance->BunkerWallsDownSound != -1) { // +0x244
		CoordStruct const where = Location; // +0x9C
		VocClass::PlayAt(RulesClass::Instance->BunkerWallsDownSound, where, nullptr); // 0x7509E0
	}
	PlayLid(this, BuildingAnimSlot::SpecialThree); // +0x127C / +0x128C
	PlayLid(this, BuildingAnimSlot::SpecialFour); // +0x12C0 / +0x12D0
	SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
	BunkerLinkedItem->BunkerLinkedItem = nullptr;
	BunkerLinkedItem = nullptr;
	TankBunkerState = 0; // +0x718
	QueueMission(Mission::Guard, false); // slot 122
}

// gamemd 0x4595C0 BuildingClass::EmptyBunker()
void BuildingClass::EmptyBunker()
{
	DestroyNthAnim(BuildingAnimSlot::Special); // 0x451E40
	DestroyNthAnim(BuildingAnimSlot::SpecialTwo);
	// Unlike ClearBunker, the sound and the open lids come whether a
	// vehicle is inside or not.
	if (RulesClass::Instance->BunkerWallsDownSound != -1) { // +0x244
		CoordStruct const where = Location; // +0x9C
		VocClass::PlayAt(RulesClass::Instance->BunkerWallsDownSound, where, nullptr); // 0x7509E0
	}
	PlayLid(this, BuildingAnimSlot::SpecialThree);
	PlayLid(this, BuildingAnimSlot::SpecialFour);
	TechnoClass * const linked = BunkerLinkedItem; // +0x2E4
	if (linked == nullptr) {
		TankBunkerState = 0; // +0x718
		QueueMission(Mission::Guard, false); // slot 122
		return;
	}
	if (linked->WhatAmI() != AbstractType::Unit) {
		// Quirk kept: anything else stays linked, the state untouched.
		return;
	}
	UnitClass * const unit = static_cast<UnitClass *>(linked);
	unit->BunkerLinkedItem = nullptr;
	// The locomotor is asked twice, each time through the COM support's
	// check: E_POINTER (0x7DC720) for a unit without one.
	bool push = true;
	if constexpr (Fixes::Enabled) {
		// FIX EmptyBunkerNoLocomotor: the executable raises a COM error
		// (E_POINTER, 0x7DC720: the game ends) for a unit without a
		// locomotor (+0x674); this does not push such a unit out.
		push = unit->Locomotor != nullptr;
	}
	if (push) {
		if (unit->Locomotor == nullptr) { // +0x674
			ComSupport::Issue_Error(ComSupport::PointerError);
		}
		unit->Locomotor->Power_On(); // ILocomotion slot 22
		CoordStruct coords;
		GetCoords(&coords); // slot 18
		if (unit->Locomotor == nullptr) {
			ComSupport::Issue_Error(ComSupport::PointerError);
		}
		// One cell toward the south-west, half a cell each way.
		unit->Locomotor->Force_Track(0x47, CoordStruct{coords.X - 128, coords.Y + 128, coords.Z}); // slot 28
	}
	unit->SetSpeedPercentage(1.0); // slot 337
	// The unit then drives to a free cell near the one south-west of the
	// bunker's cell.
	CellStruct mine;
	GetMapCoords(&mine); // slot 110
	CellStruct const near{static_cast<short>(mine.X - 1), static_cast<short>(mine.Y + 1)};
	CellStruct found;
	MapClass::Instance.NearByLocation(found, near, unit->GetTechnoType()->SpeedType, -1, MovementZone::Normal, false, 1,
		1, false, false, false, true, CellStruct{0, 0}, false, false); // 0x56DC20; +0x67C
	unit->SetDestination(MapClass::Instance.GetCellAt(found), true); // slot 288; 0x5657A0
	unit->QueueMission(Mission::Move, false); // slot 122
	BunkerLinkedItem = nullptr;
	TankBunkerState = 0;
	QueueMission(Mission::Guard, false);
	SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
}

// gamemd 0x458E50 BuildingClass::UpdateBunker()
void BuildingClass::UpdateBunker()
{
	TechnoClass * linked = BunkerLinkedItem; // +0x2E4
	if (linked == nullptr) {
		linked = GetNthLink(0); // 0x65AD30
	}
	if (linked == nullptr || linked->WhatAmI() != AbstractType::Unit) { // slot 11
		TankBunkerState = 0; // +0x718
		QueueMission(Mission::Guard, false); // slot 122
		return;
	}
	FootClass * const unit = static_cast<FootClass *>(linked);
	switch (TankBunkerState) {
	case 0: {
		// The unit has driven in: whatever else stands on the foundation
		// is scattered away from the bunker.
		if (!RestsInside(unit, this)) {
			return;
		}
		CellStruct const * offset = GetFoundationData(false); // slot 66
		CellStruct origin;
		GetMapCoords(&origin); // slot 110
		for (; offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
			CellStruct const where{static_cast<short>(offset->X + origin.X), static_cast<short>(offset->Y + origin.Y)};
			CellClass * const cell = MapClass::Instance.GetCellAt(where); // 0x5657A0
			ObjectClass * const other = cell->FindTechnoNearestTo(Point2D{0x80, 0x80}, false, this); // 0x47C3D0
			if (other != nullptr && other != linked) {
				CoordStruct coords;
				GetCoords(&coords); // slot 18
				other->Scatter(coords, true, false); // slot 93
			}
		}
		TankBunkerState = 1;
		return;
	}
	case 1: {
		// Waits while anything but the unit is on the foundation; then the
		// unit turns to face the bunker's centre.
		CellStruct const * offset = GetFoundationData(false);
		CellStruct origin;
		GetMapCoords(&origin);
		bool occupied = false;
		for (; offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
			CellStruct const where{static_cast<short>(offset->X + origin.X), static_cast<short>(offset->Y + origin.Y)};
			CellClass * const cell = MapClass::Instance.GetCellAt(where);
			ObjectClass * const other = cell->FindTechnoNearestTo(Point2D{0x80, 0x80}, false, this);
			if (other != nullptr && other != linked) {
				occupied = true;
				// A foot object without a destination ends the search
				// early; the state stays 1 either way.
				if ((other->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0 // +0x14
					&& static_cast<FootClass *>(other)->Destination == nullptr) { // +0x5A4
					TankBunkerState = 1;
					return;
				}
			}
		}
		if (occupied) {
			return;
		}
		CoordStruct theirs;
		linked->GetCoords(&theirs); // slot 18
		CoordStruct ours;
		GetCoords(&ours);
		// atan2(this Y - unit Y, unit X - this X); the differences are exact
		// in double. pi / 2 (0x7E2820) and -65536 / (2 pi) (0x7E2818).
		double const angle = Math::atan2(static_cast<double>(ours.Y) - static_cast<double>(theirs.Y),
			static_cast<double>(theirs.X) - static_cast<double>(ours.X)); // 0x4CAE30
		double const quarterTurn = 0x1.921fb54442d18p+0;
		double const unitsPerRadian = -0x1.45f07af68ecefp+13;
		int const raw = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian)); // 0x7C5F00
		DirStruct facing;
		// Half a turn less one unit from the direction from the bunker to the
		// unit (so from the unit toward the bunker); the high word is the
		// stack word under it, the high half of the unit's X.
		facing.Raw = static_cast<unsigned short>(raw + 0x7FFF);
		facing.Padding = static_cast<unsigned short>(static_cast<unsigned>(theirs.X) >> 16);
		unit->PrimaryFacing.SetDesired(facing); // +0x388; 0x4C9220
		TankBunkerState = 2;
		return;
	}
	case 2: {
		// Turned: the unit is tracked into the bunker's centre with the
		// track of its facing rounded to an eighth (north-east 0x43,
		// south-east 0x44, north-west 0x46, any other 0x45).
		if (unit->PrimaryFacing.IsRotating()) { // 0x4C9480
			return;
		}
		unsigned const eighth = ((static_cast<unsigned>(unit->PrimaryFacing.Current().Raw) >> 7) + 1) & 0x1FE; // 0x4C93D0
		int track;
		if (eighth == 0x40) {
			track = 0x43;
		} else if (eighth == 0x1C0) {
			track = 0x46;
		} else if (eighth == 0xC0) {
			track = 0x44;
		} else {
			track = 0x45;
		}
		CoordStruct coords;
		GetCoords(&coords);
		// E_POINTER (0x7DC720) without a locomotor, as in RestsInside.
		bool tracked = true;
		if constexpr (Fixes::Enabled) {
			// FIX UpdateBunkerNoLocomotor (see RestsInside below)
			tracked = unit->Locomotor != nullptr;
		}
		if (tracked) {
			if (unit->Locomotor == nullptr) {
				ComSupport::Issue_Error(ComSupport::PointerError);
			}
			unit->Locomotor->Force_Track(track, coords); // slot 28
		}
		unit->SetSpeedPercentage(1.0); // slot 337
		TankBunkerState = 3;
		return;
	}
	case 3:
		// In place: the unit turns to face south.
		if (!RestsInside(unit, this)) {
			return;
		}
		unit->PrimaryFacing.SetDesired(DirStruct{0x8000, 0}); // the high word is never read here
		TankBunkerState = 4;
		return;
	case 4:
		// Facing south: the lids close (Special and SpecialTwo, damaged at
		// or below ConditionYellow).
		if (unit->PrimaryFacing.IsRotating()) {
			return;
		}
		PlayLid(this, BuildingAnimSlot::Special); // +0x11F4 / +0x1204
		PlayLid(this, BuildingAnimSlot::SpecialTwo); // +0x1238 / +0x1248
		TankBunkerState = 5;
		return;
	case 5:
		// Closed: the two are linked, the unit leaves its group and the
		// selection, guards, and the walls-up sound plays.
		BunkerLinkedItem = linked;
		linked->BunkerLinkedItem = this;
		linked->Group = -1; // +0x214
		linked->Deselect(); // slot 84
		TankBunkerState = 6;
		BunkerLinkedItem->QueueMission(Mission::Guard, true);
		if (RulesClass::Instance->BunkerWallsUpSound != -1) { // +0x240
			CoordStruct const where = Location; // +0x9C
			VocClass::PlayAt(RulesClass::Instance->BunkerWallsUpSound, where, nullptr); // 0x7509E0
		}
		return;
	default:
		return;
	}
}

namespace {

// Whether `unit` stands on `building` (slot 111, then the cell's
// building) with its locomotor at rest (ILocomotion slot 4), the
// locomotor asked through the COM support's check: E_POINTER (0x7DC720)
// for a unit without one.
bool RestsInside(FootClass * unit, BuildingClass const * building)
{
	if (unit->GetCell()->GetBuilding() != building) { // 0x47C520
		return false;
	}
	if constexpr (Fixes::Enabled) {
		// FIX UpdateBunkerNoLocomotor: the executable raises a COM error
		// (E_POINTER, 0x7DC720: the game ends) for a unit without a
		// locomotor (+0x674); this counts such a unit as at rest and
		// tracks it nowhere.
		if (unit->Locomotor == nullptr) {
			return true;
		}
	}
	if (unit->Locomotor == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError);
	}
	return !unit->Locomotor->Is_Moving(); // +0x674
}

} // namespace
