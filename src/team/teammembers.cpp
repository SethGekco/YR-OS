#include "team/teamclass.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "layer/logicclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "mission/missionclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "swizzle/swizzlemanagerclass.h"
#include "team/scriptclass.h"
#include "team/taskforceclass.h"
#include "team/teamtypeclass.h"
#include "trigger/tagclass.h"
#include "trigger/triggerimage.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

// gamemd 0x6EA500 TeamClass::AddMember(FootClass*, bool)
bool TeamClass::AddMember(FootClass * foot, bool force)
{
	if (foot == nullptr) {
		return false;
	}
	int entryIndex;
	if (!CanAddMember(foot, &entryIndex, force)) {
		return false;
	}
	if (foot->Team != nullptr) {
		foot->Team->LiberateMember(foot, -1, false); // on the old team
	}
	if (!force) {
		++CountObjects[entryIndex]; // +0x88
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 TeamMember.ConsideredAs= (Phobos 0.5): the entry kept.
		Library::Delta6::Joined(this, foot, entryIndex, force);
	}
	foot->IsInitiated = FirstUnit == nullptr; // +0x689
	foot->NextTeamMember = FirstUnit;
	FirstUnit = foot;
	foot->Team = this;
	foot->Group = Type->GetGroup(); // +0x214; 0x6F1870
	if (Tag != nullptr) {
		// An OnTransOnly type tags only members that carry passengers.
		if (!Type->OnTransOnly || foot->GetTechnoType()->Passengers > 0) { // slot 33; +0x5E0
			foot->AttachTrigger(Tag); // 0x5F5B50
		}
	}
	++TotalObjects;
	TotalThreatValue += foot->GetThreatValue(); // slot 176
	if (SpawnCell == nullptr) {
		CalcCenter(&SpawnCell, &ClosestMember);
	}
	JustDisappeared = true;
	NeedsToDisappear = true;
	foot->RecruitableB = Type->AreTeamMembersRecruitable; // +0x422, +0xF5
	return true;
}

// gamemd 0x6EA4F0 TeamClass::AddMemberForced(FootClass *) (?)
bool TeamClass::AddMemberForced(FootClass * foot)
{
	return AddMember(foot, true);
}

// gamemd 0x6EA610 TeamClass::CanAddMember(FootClass *, int *, bool) (?)
bool TeamClass::CanAddMember(FootClass * foot, int * entryIndex, bool force)
{
	// The original reads foot->Team before the null check (a null foot
	// faults there); null is no here.
	if (foot == nullptr || foot->Team == this) {
		return false;
	}
	if (!foot->IsAlive || foot->Health == 0) {
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.6): not a crashing or sinking unit.
		if (Library::Delta6::Recruit_Refused(foot)) {
			return false;
		}
	}
	if (Unsorted::ScenarioInit == 0 && foot->InLimbo) {
		return false;
	}
	if (foot->Owner != Owner) {
		return false;
	}
	// A foot in radio contact joins only as an AirportBound aircraft.
	if (foot->HasAnyLink()) { // 0x65AE30
		if (foot->WhatAmI() != AbstractType::Aircraft
			|| !static_cast<AircraftClass *>(foot)->Type->AirportBound) { // +0x6C4, +0xE0D
			return false;
		}
	}
	// The type and its task force are read unchecked.
	TaskForceClass const * const taskForce = Type->TaskForce; // +0xE4
	*entryIndex = 0;
	if (taskForce->CountEntries > 0) {
		do {
			if (taskForce->Entries[*entryIndex].Type == foot->GetType()) { // slot 34
				break;
			}
			++*entryIndex;
		} while (*entryIndex < taskForce->CountEntries);
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 TeamMember.ConsideredAs= (Phobos 0.5): a listed
		// type's entry when its own has no room or it has none.
		*entryIndex = Library::Delta6::Considered_Entry(this, foot, *entryIndex);
	}
	if (*entryIndex == taskForce->CountEntries && !force) {
		return false;
	}
	if (foot->GetCurrentMission() != Mission::None // slot 97
		&& !MissionClass::IsRecruitableMission(foot->GetCurrentMission())) { // 0x5B36E0
		return false;
	}
	if (!foot->RecruitableA && !Type->Autocreate) { // +0x421, +0xA9
		return false;
	}
	bool exempt = false;
	if (CurrentScript != nullptr) {
		ScriptActionNode action;
		CurrentScript->GetCurrentAction(&action);
		if (action.Action == 8) {
			exempt = true;
		}
	}
	if (foot->WhatAmI() == AbstractType::Aircraft) {
		exempt = true;
	}
	if (!foot->RecruitableB && Type->Autocreate && !exempt) { // +0x422
		return false;
	}
	if (foot->sub_4E0080()) {
		return false;
	}
	if (foot->IsDraining()) { // 0x70FEB0
		return false;
	}
	if (foot->BunkerLinkedItem != nullptr) { // +0x2E4
		return false;
	}
	// A member of another team leaves it only for a team of higher
	// Priority.
	if (foot->Team != nullptr && foot->Team->Type->Priority >= Type->Priority) { // +0xB4
		return false;
	}
	if (foot->WhatAmI() == AbstractType::Aircraft) {
		if (foot->GetWeapon(0)->WeaponType != nullptr && foot->Ammo == 0) { // slot 254; +0x2FC
			return false;
		}
	}
	// The original compares the entry's count first and reads one past
	// the six counts (and the entries) when no entry matched; with
	// `force` the answer does not depend on it, so it is tested first.
	if (!force && CountObjects[*entryIndex] >= taskForce->Entries[*entryIndex].Amount) {
		return false;
	}
	if (foot->BunkerLinkedItem != nullptr) {
		return false;
	}
	return foot->LocomotorSource == nullptr; // +0x2B0
}

namespace
{

// The squared distance of `foot` to `center`, 0x3200 more for a foot
// outside `group` (the group test of Recruit is made before).
int Recruit_Distance(FootClass const * foot, CoordStruct const & center, int group)
{
	int distance = foot->DistanceFromSquared(center); // 0x5F6560
	if (foot->Group != group) { // +0x214
		distance += 0x3200;
	}
	return distance;
}

} // namespace

// gamemd 0x6EAA90 TeamClass::Recruit(int) (?)
bool TeamClass::Recruit(int entryIndex)
{
	FootClass * best = nullptr;
	CoordStruct center{0, 0, 0}; // 0xB0E968 without a spawn cell
	if (SpawnCell != nullptr) {
		SpawnCell->GetCoords(&center); // slot 18
	}
	CellStruct waypoint;
	Type->GetWaypoint(&waypoint); // 0x6F18A0
	// The zero cell (0xB0E948) means no waypoint; the type is asked a
	// second time for the cell.
	if (waypoint.X != 0 || waypoint.Y != 0) {
		Type->GetWaypoint(&waypoint);
		center = CoordStruct{waypoint.X * 0x100 + 0x80, waypoint.Y * 0x100 + 0x80, 0};
	}
	bool recruited = false;
	TaskForceClass const * const taskForce = Type->TaskForce;
	if (CountObjects[entryIndex] >= taskForce->Entries[entryIndex].Amount) {
		return false;
	}
	int const group = Type->GetGroup(); // 0x6F1870
	// CanAddMember writes the matching entry into `entryIndex` (quirk
	// kept: the vehicle search compares with the entry it last wrote).
	switch (taskForce->Entries[entryIndex].Type->WhatAmI()) {
	case AbstractType::Unit:
	case AbstractType::UnitType: {
		int bestDistance = -1;
		DynamicVectorClass<UnitClass *> & units = UnitClass::Array; // 0x8B4108
		for (int i = 0; i < units.Count; ++i) {
			UnitClass * const unit = units.Items[i];
			if (group != -2 && unit->Group != group && !Type->Recruiter) { // +0xA8
				continue;
			}
			int const distance = Recruit_Distance(unit, center, group);
			// LIBRARY Delta6 TeamMember.ConsideredAs= (Phobos 0.5): or listed.
			if (unit->Owner == Owner
				&& (unit->Type == taskForce->Entries[entryIndex].Type // +0x6C4
					|| (Library::Points
						&& Library::Delta6::Recruit_Match(this, unit, entryIndex)))
				&& (distance < bestDistance || bestDistance == -1)
				&& CanAddMember(unit, &entryIndex, false)) {
				best = unit;
				bestDistance = distance;
			}
		}
		if (best == nullptr) {
			return false;
		}
		best->SetTarget(nullptr); // slot 242
		AddMember(best, false);
		recruited = true;
		// The passengers join as well: the chain from the first one, as
		// long as it holds feet.
		for (ObjectClass * passenger = best->Passengers.GetFirstPassenger(); passenger != nullptr;) { // 0x473450
			AddMember(static_cast<FootClass *>(passenger), false);
			passenger = passenger->NextObject; // +0x30
			if (passenger == nullptr || (passenger->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
				break;
			}
		}
		return recruited;
	}
	case AbstractType::Aircraft:
	case AbstractType::AircraftType: {
		int bestDistance = -1;
		DynamicVectorClass<AircraftClass *> & aircraft = AircraftClass::Array; // 0xA8E390
		for (int i = 0; i < aircraft.Count; ++i) {
			AircraftClass * const plane = aircraft.Items[i];
			if (group != -2 && plane->Group != group && !Type->Recruiter) {
				continue;
			}
			int const distance = Recruit_Distance(plane, center, group);
			if ((distance < bestDistance || bestDistance == -1) && CanAddMember(plane, &entryIndex, false)) {
				best = plane;
				bestDistance = distance;
			}
		}
		break;
	}
	case AbstractType::Infantry:
	case AbstractType::InfantryType: {
		int bestDistance = -1;
		DynamicVectorClass<InfantryClass *> & infantry = InitialValues::InfantryClass_Array; // 0xA83DE8
		for (int i = 0; i < infantry.Count; ++i) {
			InfantryClass * const soldier = infantry.Items[i];
			if (group != -2 && soldier->Group != group && !Type->Recruiter) {
				continue;
			}
			int const distance = Recruit_Distance(soldier, center, group);
			if ((distance < bestDistance || bestDistance == -1) && CanAddMember(soldier, &entryIndex, false)) {
				best = soldier;
				bestDistance = distance;
			}
		}
		break;
	}
	default:
		return false;
	}
	if (best == nullptr) {
		return false;
	}
	best->SetTarget(nullptr);
	AddMember(best, false);
	return true;
}

// gamemd 0x6EA3E0 TeamClass::Recalculate() (?)
bool TeamClass::Recalculate()
{
	bool const wasUnderStrength = IsUnderStrength;
	int const total = Type->TaskForce->GetTotalAmount(); // 0x6E8160
	if (TotalObjects > 0) {
		IsFullStrength = TotalObjects == total;
		if (IsFullStrength) {
			IsHasBeen = true;
		}
		if (Type->Reinforce) { // +0xAB
			IsUnderStrength = total > 2 ? TotalObjects <= total / 3 : TotalObjects < total;
		} else {
			IsUnderStrength = !IsHasBeen;
		}
		if (Type->GuardSlower) { // +0xA7
			GuardSlowerIsNotUnderStrength = !IsUnderStrength;
		}
		JustDisappeared = false;
		NeedsToDisappear = false;
	} else {
		GuardSlowerIsNotUnderStrength = false;
		IsUnderStrength = true;
		IsFullStrength = false;
		SpawnCell = nullptr;
		if (IsHasBeen) {
			if (IsLeavingMap) {
				DynamicVectorClass<TagClass *> & tags = LogicClass::LogicTags; // 0x8B40C8
				for (int i = tags.Count - 1; i >= 0; --i) {
					// A tag an earlier event removed leaves a stale slot the
					// original still reads; it is skipped here.
					if (i >= tags.Count) {
						continue;
					}
					if (tags.Items[i]->RaiseEvent(0x17, nullptr, CellStruct{0, 0}, false, nullptr) // 0x6E53A0; the zero cell 0xB0E948
						&& tags.Count == 0) {
						break;
					}
				}
			}
			delete this; // slot 8
			return false;
		}
	}
	if (wasUnderStrength != IsUnderStrength) {
		IsReforming = true;
	}
	return true;
}

// gamemd 0x6EA080 TeamClass::BeginMoving() (?)
void TeamClass::BeginMoving()
{
	IsMoving = true;
	IsHasBeen = true;
	IsUnderStrength = false;
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		if (IsReforming || IsForcedActive) {
			member->IsInitiated = true;
		}
	}
	CurrentScript->ClearMission(); // 0x691590; the script is not checked
	StepCompleted = true;
}

// gamemd 0x6EC250 TeamClass::SuspendTeams(int, HouseClass *) (?)
void TeamClass::SuspendTeams(int priority, HouseClass * house)
{
	for (int i = 0; i < Array.Count; ++i) {
		TeamClass * const team = Array.Items[i];
		if (team == nullptr || team->Owner != house || team->Type->Priority >= priority) {
			continue;
		}
		while (team->FirstUnit != nullptr) {
			team->LiberateMember(team->FirstUnit, -1, false);
		}
		team->JustDisappeared = true;
		team->NeedsToDisappear = true;
		// The timer's clock word receives an uninitialized stack word in
		// the original; it carries no data.
		int const frames = FPU::Ftol(RulesClass::Instance->SuspendDelay * 900.0); // +0x14E8 (minutes); 0x7E27F8
		team->IsSuspended = true;
		team->SuspendTimer.StartTime = Unsorted::CurrentFrame; // +0x64
		team->SuspendTimer.TimeLeft = frames;
	}
}

// gamemd 0x6EC450 TeamClass::Load(IStream *)
long OPENYR_SYSTEM_CALL TeamClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructors run in place here (AbstractClass's 0x4101C0
	// and the timer's) and the vtables are stored again: the language's
	// part.
	SuspendTimer.ConstructNoInit(); // 0x426620; +0x64
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110; 0x6CF240
	swizzle.Swizzle(reinterpret_cast<void **>(&Type));          // +0x24
	swizzle.Swizzle(reinterpret_cast<void **>(&CurrentScript)); // +0x28
	swizzle.Swizzle(reinterpret_cast<void **>(&Owner));         // +0x2C
	swizzle.Swizzle(reinterpret_cast<void **>(&Tag));           // +0x70
	swizzle.Swizzle(reinterpret_cast<void **>(&FirstUnit));     // +0x54
	swizzle.Swizzle(reinterpret_cast<void **>(&ClosestMember)); // +0x38
	swizzle.Swizzle(reinterpret_cast<void **>(&Focus));         // +0x40
	swizzle.Swizzle(reinterpret_cast<void **>(&SpawnCell));     // +0x34
	swizzle.Swizzle(reinterpret_cast<void **>(&QueuedFocus));   // +0x3C
	swizzle.Swizzle(reinterpret_cast<void **>(&Target));        // +0x30
	// The word at +0x44 is swizzled last. Every caller of the constructor
	// passes 0 and nothing else writes it, and a saved 0 is nothing to
	// swizzle; an int cannot hold a host pointer (MERGE: its type).
	return 0;
}

void TeamClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	Put32(image, 0x24, IdOf(Type));
	Put32(image, 0x28, IdOf(CurrentScript));
	Put32(image, 0x2C, IdOf(Owner));
	Put32(image, 0x30, IdOf(Target));
	Put32(image, 0x34, IdOf(SpawnCell));
	Put32(image, 0x38, IdOf(ClosestMember));
	Put32(image, 0x3C, IdOf(QueuedFocus));
	Put32(image, 0x40, IdOf(Focus));
	Put32(image, 0x44, static_cast<unsigned>(unknown_44));
	Put32(image, 0x48, static_cast<unsigned>(TotalObjects));
	Put32(image, 0x4C, static_cast<unsigned>(TotalThreatValue));
	Put32(image, 0x50, static_cast<unsigned>(CreationFrame));
	Put32(image, 0x54, IdOf(FirstUnit));
	Put32(image, 0x58, static_cast<unsigned>(GuardAreaTimer.StartTime));
	Put32(image, 0x5C, static_cast<unsigned>(GuardAreaTimer.Clock));
	Put32(image, 0x60, static_cast<unsigned>(GuardAreaTimer.TimeLeft));
	Put32(image, 0x64, static_cast<unsigned>(SuspendTimer.StartTime));
	Put32(image, 0x68, static_cast<unsigned>(SuspendTimer.Clock));
	Put32(image, 0x6C, static_cast<unsigned>(SuspendTimer.TimeLeft));
	Put32(image, 0x70, IdOf(Tag));
	bool const flags[17] = {IsTransient, NeedsReGrouping, GuardSlowerIsNotUnderStrength, IsForcedActive,
		IsHasBeen, IsFullStrength, IsUnderStrength, IsReforming, IsLagging, NeedsToDisappear, JustDisappeared,
		IsMoving, StepCompleted, TargetNotAssigned, IsLeavingMap, IsSuspended, AchievedGreatSuccess};
	for (int i = 0; i < 17; ++i) {
		image[0x74 + i] = flags[i] ? 1 : 0;
	}
	for (int i = 0; i < 6; ++i) {
		Put32(image, 0x88 + i * 4, static_cast<unsigned>(CountObjects[i]));
	}
}

void TeamClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	Type = FromId<TeamTypeClass>(Get32(image, 0x24));
	CurrentScript = FromId<ScriptClass>(Get32(image, 0x28));
	Owner = FromId<HouseClass>(Get32(image, 0x2C));
	Target = FromId<HouseClass>(Get32(image, 0x30));
	SpawnCell = FromId<AbstractClass>(Get32(image, 0x34));
	ClosestMember = FromId<FootClass>(Get32(image, 0x38));
	QueuedFocus = FromId<AbstractClass>(Get32(image, 0x3C));
	Focus = FromId<AbstractClass>(Get32(image, 0x40));
	unknown_44 = static_cast<int>(Get32(image, 0x44));
	TotalObjects = static_cast<int>(Get32(image, 0x48));
	TotalThreatValue = static_cast<int>(Get32(image, 0x4C));
	CreationFrame = static_cast<int>(Get32(image, 0x50));
	FirstUnit = FromId<FootClass>(Get32(image, 0x54));
	GuardAreaTimer.StartTime = static_cast<int>(Get32(image, 0x58));
	GuardAreaTimer.Clock = static_cast<int>(Get32(image, 0x5C));
	GuardAreaTimer.TimeLeft = static_cast<int>(Get32(image, 0x60));
	SuspendTimer.StartTime = static_cast<int>(Get32(image, 0x64));
	SuspendTimer.Clock = static_cast<int>(Get32(image, 0x68));
	SuspendTimer.TimeLeft = static_cast<int>(Get32(image, 0x6C));
	Tag = FromId<TagClass>(Get32(image, 0x70));
	bool * const flags[17] = {&IsTransient, &NeedsReGrouping, &GuardSlowerIsNotUnderStrength, &IsForcedActive,
		&IsHasBeen, &IsFullStrength, &IsUnderStrength, &IsReforming, &IsLagging, &NeedsToDisappear,
		&JustDisappeared, &IsMoving, &StepCompleted, &TargetNotAssigned, &IsLeavingMap, &IsSuspended,
		&AchievedGreatSuccess};
	for (int i = 0; i < 17; ++i) {
		*flags[i] = image[0x74 + i] != 0;
	}
	for (int i = 0; i < 6; ++i) {
		CountObjects[i] = static_cast<int>(Get32(image, 0x88 + i * 4));
	}
}
