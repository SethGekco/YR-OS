#include "team/teamclass.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "super/lightningstorm.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamhelpers.h"
#include "team/teamtypeclass.h"
#include "text/stricmp.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

using namespace TeamHelpers;

namespace {

// The tail the attack steps share (inlined in each): with a queued focus,
// the first member that needs no ammunition (its type's Ammo below 1) or
// still has some leads the attack; otherwise the target goes and the step
// is done.
void Attack_Or_Finish(TeamClass * team)
{
	if (team->QueuedFocus != nullptr) { // +0x3C
		for (FootClass * member = team->FirstUnit; member != nullptr; member = member->NextTeamMember) {
			if (member->GetTechnoType()->Ammo < 1 || member->Ammo > 0) { // slot 33; +0x684; +0x2FC
				team->CoordinateAttack(); // 0x6EB490
				return;
			}
		}
	}
	team->AssignMissionTarget(nullptr); // 0x6E9050
	team->StepCompleted = true; // +0x80
}

// The cell near `building` that `mover` could stand on (inlined in 0x6EE3F0
// and 0x6EE5C0): NearByLocation from the building's cell for the mover's
// SpeedType and MovementZone, in the zone of the mover's own cell, one cell
// of room, bridges allowed. Null for the zero cell (0xB0E948: none found).
AbstractClass * Cell_Near_Building(BuildingClass * building, FootClass * mover)
{
	int const zoneKind = mover->GetTechnoType()->MovementZone; // +0x5B4
	CellStruct const target = Coord2Cell(building->Location); // +0x9C
	CellStruct const zero{0, 0};
	CoordStruct where;
	mover->GetCoords(&where); // slot 18
	CellStruct const from = Coord2Cell(where);
	MapClass & map = MapClass::Instance; // 0x87F7E8
	int const zone = map.GetMovementZoneType(from, static_cast<MovementZone>(zoneKind), mover->OnBridge); // 0x56D230; +0x8C
	CellStruct result;
	CellStruct const cell = *map.NearByLocation(result, target, mover->GetTechnoType()->SpeedType, zone, // 0x56DC20; +0x67C
		static_cast<MovementZone>(zoneKind), false, 1, 1, false, false, false, true, zero, false, false);
	if (cell.X == 0 && cell.Y == 0) {
		return nullptr;
	}
	return map.GetCellAt(cell); // 0x5657A0
}

// BuildingTypeClass `index` (Argument & 0xFFFF in the structure steps). The
// original reads past the array (0xA83C6C) for one out of range; here that
// is no type, which no building has.
BuildingTypeClass * Building_Type_At(int index)
{
	return index < BuildingTypeClass::ArrayCount ? BuildingTypeClass::ArrayItems[index] : nullptr; // 0xA83C78
}

// The house FindBuilding prefers in the enemy-structure steps: the one
// `foot`'s owner counts as its enemy (EnemyHouseIndex), null for none.
HouseClass * Enemy_Of(FootClass * foot)
{
	int const index = foot->Owner->EnemyHouseIndex; // +0x21C; +0x5600
	return index != -1 ? HouseClass::ArrayItems[index] : nullptr; // 0xA8022C
}

} // namespace

// gamemd 0x6ECF10 TeamClass::Step_Scatter(ScriptActionNode *, bool) (?)
void TeamClass::Step_Scatter(ScriptActionNode * action, bool firstPass)
{
	(void)action;
	(void)firstPass;
	// The coordinates at 0xB0E968 are zero (their initializer 0x6E8A30).
	CoordStruct const none{0, 0, 0};
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) { // +0x54; +0x5D8
		member->Scatter(none, true, false); // slot 93
	}
	StepCompleted = true; // +0x80
}

// gamemd 0x6ED030 TeamClass::Step_ChangeScript(ScriptActionNode *, bool) (?)
void TeamClass::Step_ChangeScript(ScriptActionNode * action, bool firstPass)
{
	(void)firstPass;
	delete CurrentScript; // +0x28; slot 8
	// The index is not checked: the original reads past ScriptTypeClass's
	// array (0x8B41CC) for one out of range; here that is no type.
	int const index = action->Argument;
	ScriptTypeClass * const type = index >= 0 && index < ScriptTypeClass::Array.Count
		? ScriptTypeClass::Array.Items[index] : nullptr;
	CurrentScript = GameNew<ScriptClass>(type); // 0x30 bytes; 0x6913C0
	// A failed allocation leaves a null script, which the original then
	// clears (writing through null); nothing is cleared here.
	if (CurrentScript != nullptr) {
		CurrentScript->ClearMission(); // 0x691590
	}
}

// gamemd 0x6ED200 TeamClass::Step_LoadOntoTransport(ScriptActionNode *, bool) (?)
void TeamClass::Step_LoadOntoTransport(ScriptActionNode * action, bool firstPass)
{
	(void)action;
	(void)firstPass;
	// HasCarryingAircraftType (0x6EF470), inlined.
	bool const byAir = HasCarryingAircraftType();
	FootClass * transport = nullptr;
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		int const room = member->GetTechnoType()->Passengers; // slot 33; +0x5E0
		if (room <= 0 || member->Passengers.NumPassengers >= member->GetTechnoType()->Passengers) { // +0x114
			continue;
		}
		AbstractType const kind = member->WhatAmI(); // slot 11
		if (byAir ? kind == AbstractType::Aircraft : kind == AbstractType::Unit) {
			transport = member;
			break;
		}
	}
	if (transport == nullptr) {
		StepCompleted = true;
		return;
	}
	if (transport->HasAnyLink()) { // 0x65AE30
		return;
	}
	bool allAboard = true;
	// The members are walked only while the team counts more than one.
	for (FootClass * member = FirstUnit; member != nullptr && TotalObjects > 1; member = member->NextTeamMember) { // +0x48
		if (!member->IsAlive) { // +0x90
			continue;
		}
		if (Is_Straggler(member)) {
			Gather_Straggler(this, member);
		}
		if (Is_Active_Member(member) && member != transport) {
			allAboard = false;
			if (member->GetCurrentMission() != Mission::Enter) { // slot 97
				// One order per pass: the rest wait for the next one.
				member->QueueMission(Mission::Enter, false); // slot 122
				member->SetTarget(nullptr); // slot 242
				member->SetDestination(transport, true); // slot 288
				return;
			}
		}
	}
	if (!allAboard) {
		return;
	}
	if (Type->TransportsReturnOnUnload) { // +0xF4
		CoordStruct const where = transport->Location; // +0x9C
		Point2D const point{where.X, where.Y};
		transport->SetArchiveTarget(MapClass::Instance.GetTargetCell(point)); // 0x565730; 0x70C610
	}
	StepCompleted = true;
}

// gamemd 0x6EDC70 TeamClass::Step_UnPanic(ScriptActionNode *, bool) (?)
void TeamClass::Step_UnPanic(ScriptActionNode * action, bool firstPass)
{
	(void)action;
	(void)firstPass;
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		member->UnPanic(); // slot 327
	}
	StepCompleted = true;
}

// gamemd 0x6EDCA0 TeamClass::Step_ForceFacing(ScriptActionNode *, bool) (?)
void TeamClass::Step_ForceFacing(ScriptActionNode * action, bool firstPass)
{
	(void)firstPass;
	bool allStill = true;
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		// A member without a locomotor raises a COM error (0x7DC720 with
		// E_POINTER) in the original; here it stands still and is not
		// turned.
		if (Locomotor_Is_Moving(member)) { // +0x674; ILocomotion slot 4
			allStill = false;
			continue;
		}
		// The direction in eighths, as the 16-bit word (Argument << 13).
		unsigned short const facing = static_cast<unsigned short>(static_cast<unsigned>(action->Argument) << 13);
		if (member->PrimaryFacing.Current().Raw != facing && member->Locomotor != nullptr) { // +0x388; 0x4C93D0
			// The padding word of the pushed direction is a stale stack
			// word in the original.
			member->Locomotor->Do_Turn(DirStruct{facing, 0}); // ILocomotion slot 19
		}
	}
	if (allStill) {
		StepCompleted = true;
	}
}

// gamemd 0x6EDD60 TeamClass::Step_Panic(ScriptActionNode *, bool) (?)
void TeamClass::Step_Panic(ScriptActionNode * action, bool firstPass)
{
	(void)action;
	(void)firstPass;
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		member->Panic(); // slot 326
	}
	StepCompleted = true;
}

// gamemd 0x6EDD90 TeamClass::Step_GoBerzerk(ScriptActionNode *, bool) (?)
void TeamClass::Step_GoBerzerk(ScriptActionNode * action, bool firstPass)
{
	(void)action;
	(void)firstPass;
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		member->GoBerzerk(); // slot 325
	}
	StepCompleted = true;
}

// gamemd 0x6EDE40 TeamClass::Step_PlayerWins(ScriptActionNode *, bool) (?)
void TeamClass::Step_PlayerWins(ScriptActionNode * action, bool firstPass)
{
	(void)action;
	(void)firstPass;
	// The original calls through a null current player; nothing here.
	if (HouseClass::CurrentPlayer != nullptr) { // 0xA83D4C
		HouseClass::CurrentPlayer->Win(false); // 0x4FC9E0
	}
	StepCompleted = true;
}

// gamemd 0x6EDE60 TeamClass::Step_PlayerLoses(ScriptActionNode *, bool) (?)
void TeamClass::Step_PlayerLoses(ScriptActionNode * action, bool firstPass)
{
	(void)action;
	(void)firstPass;
	if (HouseClass::CurrentPlayer != nullptr) {
		HouseClass::CurrentPlayer->Lose(false); // 0x4FCBD0
	}
	StepCompleted = true;
}

// gamemd 0x6EDF10 TeamClass::Step_ReduceTiberium(ScriptActionNode *, bool) (?)
void TeamClass::Step_ReduceTiberium(ScriptActionNode * action, bool firstPass)
{
	(void)action;
	(void)firstPass;
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		CoordStruct where;
		member->GetCoords(&where); // slot 18
		CellStruct const cell = Coord2Cell(where);
		MapClass::Instance.ReduceTiberiumAround(&cell); // 0x57B790 on 0x87F7E8
	}
	StepCompleted = true;
}

// gamemd 0x6EE0A0 TeamClass::Step_StartLightningStorm(ScriptActionNode *, bool) (?)
void TeamClass::Step_StartLightningStorm(ScriptActionNode * action, bool firstPass)
{
	(void)firstPass;
	if (!LightningStorm::IsActive()) { // 0x53A100
		// The cell is the zero cell at 0xB0E948 (the storm then strikes
		// anywhere); no house owns it.
		LightningStorm::Start(action->Argument, RulesClass::Instance->LightningDeferment, CellStruct{0, 0}, // 0x539EB0; +0x1794
			nullptr);
	}
	StepCompleted = true;
}

// gamemd 0x6EE0E0 TeamClass::Step_StopLightningStorm(ScriptActionNode *, bool) (?)
void TeamClass::Step_StopLightningStorm(ScriptActionNode * action, bool firstPass)
{
	(void)action;
	(void)firstPass;
	if (LightningStorm::IsActive()) {
		LightningStorm::RequestStop(); // 0x53A090
	}
	StepCompleted = true;
}

// gamemd 0x6EE1F0 TeamClass::Step_WaitTillFullyLoaded(ScriptActionNode *, bool) (?)
void TeamClass::Step_WaitTillFullyLoaded(ScriptActionNode * action, bool firstPass)
{
	(void)action;
	(void)firstPass;
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		if (member->GetTechnoType()->Passengers > member->Passengers.NumPassengers) { // +0x5E0; +0x114
			return;
		}
	}
	StepCompleted = true;
}

// gamemd 0x6EF110 TeamClass::Step_Unload(ScriptActionNode *, bool) (?)
void TeamClass::Step_Unload(ScriptActionNode * action, bool firstPass)
{
	(void)firstPass;
	bool unloaded = true;
	for (FootClass * member = FirstUnit; member != nullptr;) {
		FootClass * const next = member->NextTeamMember; // read first
		if (member->IsAlive) { // +0x90
			if (Is_Straggler(member)) {
				Gather_Straggler(this, member);
			}
			if (Is_Active_Member(member) && member->Passengers.FirstPassenger != nullptr) { // +0x118
				unloaded = false;
				CoordStruct where;
				member->GetCoords(&where);
				CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y}); // 0x565730
				if (cell->GetBuilding() == nullptr && member->GetCurrentMission() != Mission::Unload) { // 0x47C520
					member->SetDestination(nullptr, true); // slot 288
					member->SetTarget(nullptr); // slot 242
					member->QueueMission(Mission::Unload, false); // slot 122
				}
			}
		}
		member = next;
	}
	if (!unloaded) {
		return;
	}
	int const release = action->Argument;
	// HasCarryingAircraftType (0x6EF470), inlined; the flag takes the
	// place of the firstPass argument.
	bool const byAir = HasCarryingAircraftType();
	for (FootClass * member = FirstUnit; member != nullptr;) {
		FootClass * const next = member->NextTeamMember;
		int const room = member->GetTechnoType()->Passengers;
		if (room == 0 || (byAir && member->WhatAmI() != AbstractType::Aircraft)) {
			// Not a transport: let go by 1 and 3.
			if (release == 1 || release == 3) {
				LiberateMember(member, -1, false); // 0x6EA870
				member->SetTarget(nullptr);
				member->SetDestination(nullptr, true);
			}
		} else if (member->GetTechnoType()->Passengers > 0) {
			if (Type->TransportsReturnOnUnload) { // +0xF4
				LiberateMember(member, -1, false);
				member->SetTarget(nullptr);
				member->SetDestination(member->ArchiveTarget, true); // +0x218
				member->QueueMission(Mission::Move, false);
				if (member->ReadyToNextMission()) { // slot 128
					member->NextMission(); // slot 123
				}
				member->SetArchiveTarget(nullptr); // 0x70C610
			} else if (release == 3 || release == 2) {
				LiberateMember(member, -1, false);
				member->SetTarget(nullptr);
				member->SetDestination(nullptr, true);
			}
		}
		member = next;
	}
	StepCompleted = true;
}

// gamemd 0x6EF470 TeamClass::HasCarryingAircraftType() const (?)
bool TeamClass::HasCarryingAircraftType() const
{
	// The task force is read again for every entry.
	for (int i = 0; i < Type->TaskForce->CountEntries; ++i) { // +0xE4; +0x9C
		TechnoTypeClass * const type = Type->TaskForce->Entries[i].Type; // +0xA8 + 8 i
		// An entry without a type (an unknown ID) is asked its kind through
		// null in the original; here it is no aircraft type.
		if (type != nullptr && type->WhatAmI() == AbstractType::AircraftType && type->Passengers > 0) {
			return true;
		}
	}
	return false;
}

// gamemd 0x6EF610 TeamClass::Step_PlayAnim(ScriptActionNode *, bool) (?)
void TeamClass::Step_PlayAnim(ScriptActionNode * action, bool firstPass)
{
	unsigned const argument = static_cast<unsigned>(action->Argument);
	int const index = static_cast<int>(argument & 0xFFFF);
	if (firstPass && index < AnimTypeClass::ArrayCount) { // 0x8B4160
		int const loops = static_cast<int>((argument >> 16) & 0xFFFF);
		AnimTypeClass * const type = AnimTypeClass::ArrayItems[index]; // 0x8B4154
		for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
			CoordStruct where;
			member->GetCoords(&where);
			AnimClass * const anim = GameNew<AnimClass>(type, where, 0, loops, 0x600u, 0, false); // 0x1C8 bytes; 0x421EA0
			if (anim != nullptr) {
				anim->SetOwnerObject(member); // 0x424B50
			}
		}
	}
	StepCompleted = true;
}

// gamemd 0x6EEBD0 TeamClass::FindBuilding(BuildingTypeClass *, HouseClass *, TechnoClass *, int, bool) (?)
BuildingClass * TeamClass::FindBuilding(BuildingTypeClass * type, HouseClass * house, TechnoClass * from, int mode,
	bool houseOnly)
{
	int bestOfHouse = -1;
	int bestOfAll = -1;
	BuildingClass * ofHouse = nullptr;
	BuildingClass * ofAll = nullptr;
	DynamicVectorClass<BuildingClass *> & buildings = BuildingClass::Array; // 0xA8EB40
	for (int i = 0; i < buildings.Count; ++i) {
		BuildingClass * const building = buildings.Items[i];
		bool const ownedByHouse = building->Owner == house; // +0x21C
		if (building->Type != type) { // +0x520
			continue;
		}
		if (!ownedByHouse && from->Owner->IsAlliedWith(building->Owner) // 0x4F9A50
			&& !building->Owner->Type->MultiplayPassive) { // +0x34; +0x1A6
			continue;
		}
		int value = -1; // a mode above 3
		switch (mode) {
		case 0:
		case 1: {
			CoordStruct where;
			building->GetCoords(&where); // slot 18
			CellStruct const cell = Coord2Cell(where);
			unsigned const threat = MapClass::Instance.GetThreatPosed(cell, from->Owner); // 0x56BCD0
			value = mode == 0 ? static_cast<int>(0x7FFFFFFFu - threat) : static_cast<int>(threat);
			break;
		}
		case 2:
		case 3: {
			// The distance from Location to Location, inlined.
			int const distance = Inline_Distance(from->Location, building->Location); // +0x9C
			value = mode == 2 ? 0x7FFFFFFF - distance : distance;
			break;
		}
		default:
			break;
		}
		if (value > bestOfHouse && ownedByHouse) {
			bestOfHouse = value;
			ofHouse = building;
		}
		if (value > bestOfAll) {
			bestOfAll = value;
			ofAll = building;
		}
	}
	// Quirk kept: the best of the house is never strictly better than the
	// best of all (it is among them), so this never answers.
	if (ofHouse != nullptr && bestOfHouse > bestOfAll) {
		return ofHouse;
	}
	return houseOnly ? ofHouse : ofAll;
}

// gamemd 0x6EC7D0 TeamClass::Step_MoveToWaypoint(ScriptActionNode *, bool) (?)
void TeamClass::Step_MoveToWaypoint(ScriptActionNode * action, bool firstPass)
{
	if (firstPass) {
		FootClass * const leader = FetchLeader(); // 0x6EC3D0, inlined
		MapClass & map = MapClass::Instance;
		CellStruct cell;
		ScenarioClass::Instance->GetWaypointCoords(&cell, action->Argument); // 0xA8B230; 0x68BCC0
		AssignMissionTarget(map.GetCellAt(cell)); // 0x5657A0; 0x6E9050
		// The cell the leader is asked about: the waypoint's, or, while the
		// team is under way on a move-to-waypoint step (action 3), that
		// step's waypoint; such a waypoint outside the usable area skips the
		// question (the original reuses one stack cell for both).
		CellStruct asked = cell;
		bool ask = true;
		if (IsMoving && CurrentScript->IsOnAction()) { // +0x7F; +0x28; 0x6915D0
			ScriptActionNode current;
			CurrentScript->GetCurrentAction(&current); // 0x691500
			if (current.Action == 3) {
				ScenarioClass::Instance->GetWaypointCoords(&asked, current.Argument);
				ask = map.IsWithinUsableArea(asked, true); // 0x578460
			}
		}
		// Without members the original asks through a null leader; here the
		// waypoint's cell stays.
		if (ask && leader != nullptr
			&& leader->IsCellOccupied(map.GetCellAt(asked), static_cast<FacingType>(-1), -1, nullptr, false) != 0) { // slot 107
			// Taken: the nearest free cell for the leader's SpeedType, any
			// zone and MovementZone 0, bridges allowed.
			CellStruct const zero{0, 0};
			CellStruct result;
			cell = *map.NearByLocation(result, cell, leader->GetTechnoType()->SpeedType, -1, static_cast<MovementZone>(0), // 0x56DC20; +0x67C
				false, 1, 1, false, false, false, true, zero, false, false);
		}
		// The zero cell (0xB0E948) is none.
		AssignMissionTarget(cell.X == 0 && cell.Y == 0 ? nullptr : map.GetCellAt(cell));
	}
	CoordinateMove(); // 0x6EBAD0
}

// gamemd 0x6EC9A0 TeamClass::Step_AttackWaypoint(ScriptActionNode *, bool) (?)
void TeamClass::Step_AttackWaypoint(ScriptActionNode * action, bool firstPass)
{
	if (firstPass) {
		AbstractClass * target = ScenarioClass::Instance->GetWaypointCell(action->Argument); // 0x68BCE0
		if (target != nullptr && target->WhatAmI() == AbstractType::Cell) { // slot 11
			CellClass * const cell = static_cast<CellClass *>(target);
			// The coordinates' Z is a stale stack word in the original; only
			// X and Y (zero) are read.
			CoordStruct const origin{0, 0, 0};
			bool const alt = (static_cast<unsigned>(cell->Flags) >> 8 & 1) != 0; // +0x140, the BridgeHead bit
			ObjectClass * const object = cell->GetSomeObject(origin, alt); // 0x47C5A0
			if (object != nullptr) {
				target = object;
			}
		}
		AssignMissionTarget(target);
	}
	Attack_Or_Finish(this);
}

// gamemd 0x6ECA70 TeamClass::Step_AttackWaypointBuilding(ScriptActionNode *, bool) (?)
void TeamClass::Step_AttackWaypointBuilding(ScriptActionNode * action, bool firstPass)
{
	if (firstPass) {
		AbstractClass * target = nullptr;
		CellClass * const cell = ScenarioClass::Instance->GetWaypointCell(action->Argument);
		if (cell != nullptr && cell->WhatAmI() == AbstractType::Cell) {
			CoordStruct const origin{0, 0, 0}; // Z stale in the original, unread
			bool const alt = (static_cast<unsigned>(cell->Flags) >> 8 & 1) != 0;
			ObjectClass * const object = cell->GetSomeObject(origin, alt);
			if (object != nullptr && object->WhatAmI() == AbstractType::Building) {
				target = object;
			}
		}
		AssignMissionTarget(target);
	}
	Attack_Or_Finish(this);
}

// gamemd 0x6ECE60 TeamClass::Step_AttackWaypointObject(ScriptActionNode *, bool) (?)
void TeamClass::Step_AttackWaypointObject(ScriptActionNode * action, bool firstPass)
{
	if (firstPass) {
		AssignMissionTarget(ScenarioClass::Instance->GetWaypointCell(action->Argument));
	}
	if (QueuedFocus != nullptr && QueuedFocus->WhatAmI() == AbstractType::Cell) { // +0x3C
		// The original asks the kind once more and drops the answer.
		ObjectClass * const object = static_cast<CellClass *>(QueuedFocus)->GetSomeObject(CoordStruct{0, 0, 0}, false);
		if (object == nullptr) {
			return;
		}
		AssignMissionTarget(object);
	} else if (QueuedFocus == nullptr) {
		AssignMissionTarget(nullptr);
		StepCompleted = true;
		return;
	}
	CoordinateAttack(); // 0x6EB490
}

// gamemd 0x6ECFB0 TeamClass::Step_ChangeTeam(ScriptActionNode *, bool) (?)
void TeamClass::Step_ChangeTeam(ScriptActionNode * action, bool firstPass)
{
	(void)firstPass;
	// The index is not checked: the original reads past TeamTypeClass's
	// array (0xA8ECA4) for one out of range and builds a team of whatever
	// lies there; here no team is built and the members are only let go.
	int const index = action->Argument;
	TeamTypeClass * const type = index >= 0 && index < TeamTypeClass::Array.Count ? TeamTypeClass::Array.Items[index] : nullptr;
	TeamClass * const team = type != nullptr ? GameNew<TeamClass>(type, Owner, 0) : nullptr; // 0xA0 bytes; 0x6E8A90; +0x2C
	while (FirstUnit != nullptr) { // +0x54
		FootClass * const member = FirstUnit;
		LiberateMember(member, -1, false); // 0x6EA870
		// A failed allocation adds to a null team in the original; here the
		// member is only let go.
		if (team != nullptr) {
			team->AddMember(member, false); // 0x6EA500
		}
	}
	// The team deletes itself (slot 8 with 1); nothing may touch it after.
	delete this;
}

// gamemd 0x6EDB50 TeamClass::Step_FollowFriendlies(ScriptActionNode *, bool) (?)
void TeamClass::Step_FollowFriendlies(ScriptActionNode * action, bool firstPass)
{
	(void)action;
	(void)firstPass;
	CalcCenter(&SpawnCell, &ClosestMember); // 0x6EAEE0; +0x34, +0x38
	Focus = SpawnCell; // +0x40
	CoordinateMove(); // 0x6EBAD0
	TechnoClass * const friendly = AbstractClass::AsTechno(SpawnCell); // 0x40DD70
	if (friendly == nullptr) {
		return;
	}
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		if (!Is_Active_Member(member)) {
			continue;
		}
		if (member->Target != nullptr && member->Target != friendly->Target) { // +0x2B4
			member->SetTarget(nullptr); // slot 242
		}
		if (friendly->Target == nullptr) {
			continue;
		}
		// A member without a locomotor raises a COM error (0x7DC720) in the
		// original; here it is not moving.
		if (!Locomotor_Is_Moving(member) && member->IsArmed() // slot 171
			&& member->GetCurrentMission() == Mission::Guard) { // slot 97
			member->QueueMission(Mission::Attack, false); // slot 122
			member->SetTarget(friendly->Target);
		}
	}
	// The step is never marked done.
}

// gamemd 0x6EE230 TeamClass::Step_TruckUnload(ScriptActionNode *, bool) (?)
void TeamClass::Step_TruckUnload(ScriptActionNode * action, bool firstPass)
{
	(void)action;
	(void)firstPass;
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		if (member->WhatAmI() == AbstractType::Unit && Game_stricmp(member->GetTechnoType()->ID, "TRUCKB") == 0) { // +0x24; 0x842DD4
			// An unknown TRUCKA (-1) reads before UnitTypeClass's array in the
			// original; here the type stays.
			int const index = UnitTypeClass::FindIndex("TRUCKA"); // 0x747370; 0x842DCC
			if (index >= 0 && index < UnitTypeClass::Array.Count) {
				static_cast<UnitClass *>(member)->Type = UnitTypeClass::Array.Items[index]; // +0x6C4; 0xA83CE4
			}
		}
	}
	StepCompleted = true;
}

// gamemd 0x6EE2A0 TeamClass::Step_TruckLoad(ScriptActionNode *, bool) (?)
void TeamClass::Step_TruckLoad(ScriptActionNode * action, bool firstPass)
{
	(void)action;
	(void)firstPass;
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		if (member->WhatAmI() == AbstractType::Unit && Game_stricmp(member->GetTechnoType()->ID, "TRUCKA") == 0) {
			int const index = UnitTypeClass::FindIndex("TRUCKB");
			if (index >= 0 && index < UnitTypeClass::Array.Count) {
				static_cast<UnitClass *>(member)->Type = UnitTypeClass::Array.Items[index];
			}
		}
	}
	StepCompleted = true;
}

// gamemd 0x6EE310 TeamClass::Step_AttackEnemyStructure(ScriptActionNode *, bool) (?)
void TeamClass::Step_AttackEnemyStructure(ScriptActionNode * action, bool firstPass)
{
	if (firstPass && QueuedFocus == nullptr && FirstUnit != nullptr) {
		unsigned const argument = static_cast<unsigned>(action->Argument);
		BuildingTypeClass * const type = Building_Type_At(static_cast<int>(argument & 0xFFFF));
		int const mode = static_cast<int>(argument >> 16 & 0xFFFF);
		BuildingClass * const building = FindBuilding(type, Enemy_Of(FirstUnit), FirstUnit, mode, // 0x6EEBD0
			Type->OnlyTargetHouseEnemy); // +0xF7
		if (building != nullptr) {
			AssignMissionTarget(building);
		}
	}
	Attack_Or_Finish(this);
}

// gamemd 0x6EE3F0 TeamClass::Step_MoveToEnemyStructure(ScriptActionNode *, bool) (?)
void TeamClass::Step_MoveToEnemyStructure(ScriptActionNode * action, bool firstPass)
{
	// The building is looked for on every pass until there is a focus.
	(void)firstPass;
	if (QueuedFocus == nullptr && FirstUnit != nullptr) {
		unsigned const argument = static_cast<unsigned>(action->Argument);
		BuildingTypeClass * const type = Building_Type_At(static_cast<int>(argument & 0xFFFF));
		int const mode = static_cast<int>(argument >> 16 & 0xFFFF);
		FootClass * const mover = FirstUnit;
		BuildingClass * const building = FindBuilding(type, Enemy_Of(mover), mover, mode, Type->OnlyTargetHouseEnemy);
		if (building != nullptr) {
			AssignMissionTarget(Cell_Near_Building(building, mover));
		}
		if (QueuedFocus == nullptr) {
			StepCompleted = true;
		}
	}
	CoordinateMove(); // 0x6EBAD0
}

// gamemd 0x6EE5C0 TeamClass::Step_MoveToOwnBuilding(ScriptActionNode *, bool) (?)
void TeamClass::Step_MoveToOwnBuilding(ScriptActionNode * action, bool firstPass)
{
	if (firstPass) {
		if (QueuedFocus != nullptr) {
			CoordinateMove();
			return;
		}
		if (FirstUnit != nullptr) {
			unsigned const argument = static_cast<unsigned>(action->Argument);
			BuildingTypeClass * const type = Building_Type_At(static_cast<int>(argument & 0xFFFF));
			FootClass * const leader = FetchLeader(); // 0x6EC3D0, inlined
			BuildingClass * const building = FindOwnBuilding(type, nullptr, leader, static_cast<int>(argument >> 16 & 0xFFFF), // 0x6EEEA0
				false);
			if (building != nullptr) {
				AssignMissionTarget(Cell_Near_Building(building, leader));
			}
		}
	}
	if (QueuedFocus == nullptr) {
		StepCompleted = true;
		return;
	}
	CoordinateMove();
}

// gamemd 0x6EEEA0 TeamClass::FindOwnBuilding(BuildingTypeClass *, HouseClass *, TechnoClass *, int, bool) (?)
BuildingClass * TeamClass::FindOwnBuilding(BuildingTypeClass * type, HouseClass * house, TechnoClass * from, int mode,
	bool unused)
{
	// The house in EDX and the last argument are not read.
	(void)house;
	(void)unused;
	int best = -1;
	BuildingClass * found = nullptr;
	DynamicVectorClass<BuildingClass *> & buildings = from->Owner->Buildings; // +0x21C; +0x68
	for (int i = 0; i < buildings.Count; ++i) {
		BuildingClass * const building = buildings.Items[i];
		if (building->Type != type) { // +0x520
			continue;
		}
		int value = -1; // a mode above 3
		switch (mode) {
		case 0:
		case 1: {
			CoordStruct where;
			building->GetCoords(&where); // slot 18
			CellStruct const cell = Coord2Cell(where);
			unsigned const threat = MapClass::Instance.GetThreatPosed(cell, from->Owner); // 0x56BCD0
			value = mode == 0 ? static_cast<int>(0x7FFFFFFFu - threat) : static_cast<int>(threat);
			break;
		}
		case 2:
		case 3: {
			int const distance = Inline_Distance(from->Location, building->Location); // +0x9C
			value = mode == 2 ? 0x7FFFFFFF - distance : distance;
			break;
		}
		default:
			break;
		}
		if (value > best) {
			best = value;
			found = building;
		}
	}
	return found;
}
