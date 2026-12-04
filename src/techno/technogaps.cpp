// TechnoClass: the code between the functions (wave 25b, upper range).
// Small members no caller reaches; most are the out-of-line copies of
// tests the bigger members (Update, ReceiveDamage, Look_For_Target) write
// inline, which keep their own copies. Converted from the disassembly.
#include "techno/technoclass.h"

#include "foot/footclass.h"
#include "planning/planningtokenclass.h"
#include "rules/rulesclass.h"
#include "tactical/tacticalclass.h"
#include "team/teamclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <climits>

// gamemd 0x6F6F40 TechnoClass::GetHeightSightBonus(CoordStruct const &) (?)
int TechnoClass::GetHeightSightBonus(CoordStruct const & coords)
{
	return coords.Z / RulesClass::Instance->LeptonsPerSightIncrease * 10; // +0x08; 0x8871E0, +0x16BC
}

// gamemd 0x705D30 TechnoClass::HasPlanningNodes() const (?)
bool TechnoClass::HasPlanningNodes() const
{
	if (PlanningToken == nullptr) { // +0x514
		return false;
	}
	return PlanningToken->GetNodeCount() > 0; // 0x636DC0
}

// gamemd 0x707750 TechnoClass::SetSinkClipLine(int, short) (?)
void TechnoClass::SetSinkClipLine(int offset, short y)
{
	// The 16-bit sum: the view's top is read as its low word.
	SinkClipLine = static_cast<short>(static_cast<short>(TacticalClass::Instance->TacticalPos.Y) + y + offset - 10); // 0x887324, +0xB4; +0x3CA
	DirStruct const facing = PrimaryFacing.Current(); // +0x388; 0x4C93D0
	unsigned const eighth = (((static_cast<unsigned>(facing.Raw) >> 12) + 1) >> 1) & 7;
	if (eighth == 0 || eighth == 6) {
		SinkClipLine = static_cast<short>(SinkClipLine - 8);
	} else if (eighth == 7) {
		SinkClipLine = static_cast<short>(SinkClipLine - 12);
	}
}

// gamemd 0x709460 TechnoClass::IsScanMission(Mission) (?)
bool TechnoClass::IsScanMission(Mission mission)
{
	return mission != Mission::Guard && mission != Mission::Sticky && mission != Mission::Capture;
}

// gamemd 0x709800 TechnoClass::IsScanMission2(Mission) (?)
bool TechnoClass::IsScanMission2(Mission mission)
{
	return mission != Mission::Guard && mission != Mission::Sticky;
}

// gamemd 0x7094E0 TechnoClass::IsInScanningMission() const (?)
bool TechnoClass::IsInScanningMission() const
{
	return CurrentMission == Mission::Move || CurrentMission == Mission::Harvest || CurrentMission == Mission::Guard; // +0xAC
}

// gamemd 0x709500 TechnoClass::IsInPeacefulMission() const (?)
bool TechnoClass::IsInPeacefulMission() const
{
	switch (CurrentMission) { // +0xAC, tested in this order
	case Mission::Sleep:
	case Mission::Enter:
	case Mission::Stop:
	case Mission::Ambush:
	case Mission::Unload:
	case Mission::Construction:
	case Mission::Selling:
	case Mission::Repair:
	case Mission::Missile:
	case Mission::Harmless:
	case Mission::Wait:
	case Mission::Open:
		return true;
	default:
		return false;
	}
}

// gamemd 0x70DD00 TechnoClass::TurretNumberChanged() (?)
bool TechnoClass::TurretNumberChanged()
{
	int const last = unknown_int_128; // +0x128
	unknown_int_128 = CurrentTurretNumber; // +0x124
	return CurrentTurretNumber != last;
}

// gamemd 0x70DE20 TechnoClass::IncreaseGattlingValue(int) (?)
void TechnoClass::IncreaseGattlingValue(int amount)
{
	GattlingValue += amount; // +0x144
}

// gamemd 0x70E260 TechnoClass::HasTurretWeapon() (?)
bool TechnoClass::HasTurretWeapon()
{
	WeaponStruct const * const weapon = GetTurretWeapon(); // slot 253
	return weapon != nullptr && weapon->WeaponType != nullptr;
}

// gamemd 0x70F740 TechnoClass::StartTargetingTimer(int) (?)
void TechnoClass::StartTargetingTimer(int frames)
{
	// A timer temporary copied in; its clock word is a stack word nothing
	// writes (the clock carries no data), left as it is here.
	TargetingTimer.Start(frames); // +0x180; 0xA8ED84
}

// gamemd 0x70F890 TechnoClass::GoBerzerk(int) (?)
void TechnoClass::GoBerzerk(int frames)
{
	BerzerkDurationLeft = frames; // +0x29C
	if (Berzerk) { // +0x298
		return;
	}
	Berzerk = true;
	if ((AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) { // +0x14
		FootClass * const foot = static_cast<FootClass *>(this);
		if (foot->Team != nullptr) { // +0x5D4
			foot->Team->LiberateMember(foot, -1, false); // 0x6EA870
		}
	}
	SetTarget(nullptr); // slot 242
	QueueMission(Mission::Hunt, false); // slot 122
}

// gamemd 0x70FE40 TechnoClass::SetDrainer(TechnoClass *) (?)
void TechnoClass::SetDrainer(TechnoClass * drainer)
{
	DrainingMe = drainer; // +0x1D0
}

// gamemd 0x70FED0 TechnoClass::IsDrainable() const (?)
bool TechnoClass::IsDrainable() const
{
	return GetTechnoType()->Drainable; // slot 33; +0x5EF
}

// gamemd 0x710590 TechnoClass::GetPassengersMinRange() (?)
int TechnoClass::GetPassengersMinRange()
{
	int range = INT_MAX; // 0x7FFFFFFF
	ObjectClass * passenger = Passengers.GetFirstPassenger(); // +0x114; 0x473450
	while (passenger != nullptr) {
		WeaponTypeClass const * const weapon = static_cast<TechnoClass *>(passenger)->GetTurretWeapon()->WeaponType; // slot 253
		if (weapon != nullptr && weapon->Range < range) { // +0xB4
			range = weapon->Range;
		}
		passenger = passenger->NextObject; // +0x30
		if (passenger == nullptr || (passenger->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
			break;
		}
	}
	return range;
}
