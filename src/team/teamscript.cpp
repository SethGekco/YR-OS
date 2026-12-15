#include "team/teamclass.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma11.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "pending/seams_upper.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "super/lightningstorm.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "team/quarry.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamhelpers.h"
#include "team/teamtypeclass.h"
#include "text/stricmp.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <climits>
#include <vector>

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

// BuildingTypeClass `index` (Argument & 0xFFFF in the structure steps),
// read past the array (0xA83C6C) for one out of range, as in the original.
BuildingTypeClass * Building_Type_At(int index)
{
	if constexpr (Fixes::Enabled) {
		// FIX ScriptBuildingTypeBound: the executable reads a script
		// argument's building type past the array (a stale word) for an
		// index out of range; this answers no type, which no building has.
		if (index >= BuildingTypeClass::ArrayCount) {
			return nullptr;
		}
	}
	return BuildingTypeClass::ArrayItems[index]; // 0xA83C78, unchecked
}

// The house FindBuilding prefers in the enemy-structure steps: the one
// `foot`'s owner counts as its enemy (EnemyHouseIndex), null for none.
HouseClass * Enemy_Of(FootClass * foot)
{
	int const index = foot->Owner->EnemyHouseIndex; // +0x21C; +0x5600
	return index != -1 ? HouseClass::ArrayItems[index] : nullptr; // 0xA8022C
}

// The cell `object` stands in (slot 18 and the coordinates' cell, each
// divided by 256 toward zero), as the superweapon steps hand it to
// Fire_SW.
CellStruct Cell_Of(AbstractClass const * object)
{
	CoordStruct where;
	return Coord2Cell(*object->GetCoords(&where)); // slot 18
}

// The superweapon of kind `kind` (its type's Type, +0xB4) among `house`'s
// (+0x258, +0x264): the first one, or with `last` the last one.
SuperClass * Super_Of_Kind(HouseClass * house, int kind, bool last)
{
	SuperClass * found = nullptr;
	for (int i = 0; i < house->Supers.Count; ++i) {
		SuperClass * const super = house->Supers.Items[i];
		if (super->Type->Type == kind) { // +0x28; +0xB4
			found = super;
			if (!last) {
				break;
			}
		}
	}
	return found;
}

// Whether a superweapon a step waits for will not do (inlined in the
// iron curtain and chronoshift steps): not present (+0x6D), or more of
// its recharge left (what the timer has left, 0 once used up, over
// GetRechargeTime, as the x87 divides them) than 1 - [AI]
// AIMinorSuperReadyPercent (1.0f at 0x7E2AC8; a NaN share too). The
// recharge time is asked first.
bool Super_Will_Not_Do(SuperClass * super)
{
	int left = super->RechargeTimer.TimeLeft; // +0x38
	if (super->RechargeTimer.StartTime != -1) { // +0x30
		int const elapsed = Unsorted::CurrentFrame - super->RechargeTimer.StartTime; // 0xA8ED84
		left = elapsed < left ? left - elapsed : 0;
	}
	int const recharge = super->GetRechargeTime(); // 0x6CC260
	if (!super->IsPresent) { // +0x6D
		return true;
	}
	double const share = FPU::Chop_Divide(static_cast<double>(left), static_cast<double>(recharge));
	double const ready = FPU::Chop_Subtract(1.0, static_cast<double>(RulesClass::Instance->AIMinorSuperReadyPercent)); // +0xD70
	return !(share <= ready);
}

// Whether the house's power is full: GetPowerPercentage at 1.0 or more (a
// NaN is not).
bool Power_Is_Full(HouseClass const * house)
{
	return house->GetPowerPercentage() >= 1.0; // 0x4FCE30; 0x7E1718
}

// Whether some member needs no ammunition (its type's Ammo below 1) or
// still has some.
bool Any_Member_Can_Shoot(TeamClass const * team)
{
	for (FootClass * member = team->FirstUnit; member != nullptr; member = member->NextTeamMember) {
		if (member->GetTechnoType()->Ammo < 1 || member->Ammo > 0) { // slot 33; +0x684; +0x2FC
			return true;
		}
	}
	return false;
}

// The two chronoshift steps once the target is found (null: nothing but
// the step done): the sphere is fired at the spawn cell, the warp at the
// target, both by their kinds as the index (see Step_IronCurtainMe), and
// the target becomes the team's.
void Chronoshift_To(TeamClass * team, HouseClass * house, SuperClass * sphere, SuperClass * warp, AbstractClass * target)
{
	if (target != nullptr) {
		// LIBRARY Delta4 (Phobos 0.4): the weapons chosen fire by their
		// own index, here and below.
		house->Fire_SW(Library::Points ? Library::Delta4::AI_Fire_Index(sphere) : sphere->Type->Type,
			Cell_Of(team->SpawnCell)); // 0x4FAE50; +0x34
		house->Fire_SW(Library::Points ? Library::Delta4::AI_Fire_Index(warp) : warp->Type->Type, Cell_Of(target));
		team->AssignMissionTarget(target); // 0x6E9050
	}
	team->StepCompleted = true; // +0x80
}

// The facing of the vector (dx, dy) as the gather and regroup steps work it
// out (inlined): the x87 atan2 of (-dy, dx) less pi / 2 (0x7E2820), times
// -65536 / (2 pi) (0x7E2818), chopped to an int of which the low word is
// kept as a signed short. The differences wrap as the original's.
short Facing_Of(int dx, int dy)
{
	int const up = static_cast<int>(0u - static_cast<unsigned>(dy));
	double const angle = Math::atan2(static_cast<double>(up), static_cast<double>(dx)); // 0x4CAE30
	double const quarterTurn = 0x1.921fb54442d18p+0;
	double const unitsPerRadian = -0x1.45f07af68ecefp+13;
	return static_cast<short>(FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian)));
}

// The cell AISafeDistance cells (+0xD74, times 256) from `from` toward
// `facing` (inlined in the gather and regroup steps): the facing less
// 0x3FFF times -pi / 32768 (0x7E2810) is the angle; Y less its sine times
// the distance and X plus its cosine times it, each chopped to an int.
CellStruct Safe_Distance_Cell(CoordStruct const & from, short facing)
{
	double const radiansPerUnit = -0x1.9222d989f5e57p-14;
	double const angle = FPU::Chop_Multiply(static_cast<double>(facing - 0x3FFF), radiansPerUnit);
	// LIBRARY Gamma11 scripts 53 and 54's argument, AIFriendlyDistance=
	// (Ares 2.0).
	double const distance = static_cast<double>(static_cast<int>(static_cast<unsigned>(Library::Points
		? Library::Gamma11::Gather_Cells(RulesClass::Instance->AISafeDistance) : RulesClass::Instance->AISafeDistance) << 8));
	int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(from.Y), FPU::Chop_Multiply(Math::sin(angle), distance))); // 0x4CACB0
	int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), distance), static_cast<double>(from.X))); // 0x4CAD00
	return Coord2Cell(CoordStruct{x, y, from.Z}); // 0x41C230
}

// The gather and regroup steps' move (inlined): a free 3 x 3 place near
// `cell` for the leader's SpeedType (NearByLocation: any zone, movement
// zone 0, bridges allowed, no cell preferred) becomes the team's target,
// whatever cell it is (the zero cell when none was found).
void Target_Place_Near(TeamClass * team, FootClass * leader, CellStruct cell)
{
	CellStruct const zero{0, 0};
	CellStruct result;
	MapClass & map = MapClass::Instance; // 0x87F7E8
	CellStruct const place = *map.NearByLocation(result, cell, leader->GetTechnoType()->SpeedType, -1, // 0x56DC20; slot 33; +0x67C
		static_cast<MovementZone>(0), false, 3, 3, false, false, false, true, zero, false, false);
	team->AssignMissionTarget(map.GetCellAt(place)); // 0x5657A0; 0x6E9050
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
	// The index is not checked: one out of range reads past
	// ScriptTypeClass's array (0x8B41CC).
	int const index = action->Argument;
	ScriptTypeClass * type = nullptr;
	if constexpr (Fixes::Enabled) {
		// FIX TeamChangeScriptGuards: the executable reads the type of an
		// index out of range past the array, and clears the mission of a
		// script operator new could not make (through null: a fault);
		// this makes such an index no type and clears nothing then.
		type = index >= 0 && index < ScriptTypeClass::Array.Count ? ScriptTypeClass::Array.Items[index] : nullptr;
	} else {
		type = ScriptTypeClass::Array.Items[index];
	}
	CurrentScript = GameNew<ScriptClass>(type); // 0x30 bytes; 0x6913C0
	if constexpr (Fixes::Enabled) {
		if (CurrentScript == nullptr) { // FIX TeamChangeScriptGuards
			return;
		}
	}
	CurrentScript->ClearMission(); // 0x691590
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
		// null, as in the original.
		if constexpr (Fixes::Enabled) {
			// FIX TeamCarrierNoType: the executable asks a task force
			// entry without a type (an unknown ID) its kind through null (a
			// fault); this counts it as no aircraft type.
			if (type == nullptr) {
				continue;
			}
		}
		if (type->WhatAmI() == AbstractType::AircraftType && type->Passengers > 0) { // slot 11, unchecked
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
		// Without members the null leader is asked, as in the original.
		if constexpr (Fixes::Enabled) {
			// FIX MoveToWaypointNoLeader: the executable asks a null leader
			// (a team without members) whether the cell is taken (a call
			// through null, a fault); this leaves the waypoint's cell.
			if (leader == nullptr) {
				ask = false;
			}
		}
		if (ask && leader->IsCellOccupied(map.GetCellAt(asked), static_cast<FacingType>(-1), -1, nullptr, false) != 0) { // slot 107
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
	// The index is not checked: one out of range reads past
	// TeamTypeClass's array (0xA8ECA4) and builds a team of whatever lies
	// there.
	int const index = action->Argument;
	TeamClass * team = nullptr;
	if constexpr (Fixes::Enabled) {
		// FIX TeamChangeTeamGuards: the executable builds a team of the
		// type an index out of range reads past the array, and adds the
		// members to a team operator new could not make (through null: a
		// fault); this builds no team for such an index and only lets
		// the members go then.
		TeamTypeClass * const type = index >= 0 && index < TeamTypeClass::Array.Count ? TeamTypeClass::Array.Items[index] : nullptr;
		team = type != nullptr ? GameNew<TeamClass>(type, Owner, 0) : nullptr;
	} else {
		team = GameNew<TeamClass>(TeamTypeClass::Array.Items[index], Owner, 0); // 0xA0 bytes; 0x6E8A90; +0x2C
	}
	while (FirstUnit != nullptr) { // +0x54
		FootClass * const member = FirstUnit;
		LiberateMember(member, -1, false); // 0x6EA870
		if constexpr (Fixes::Enabled) {
			if (team == nullptr) { // FIX TeamChangeTeamGuards
				continue;
			}
		}
		team->AddMember(member, false); // 0x6EA500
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

// gamemd 0x6ED090 TeamClass::Step_AttackQuarry(ScriptActionNode *, bool) (?)
void TeamClass::Step_AttackQuarry(ScriptActionNode * action, bool firstPass)
{
	(void)firstPass;
	if (QueuedFocus == nullptr && FirstUnit != nullptr) { // +0x3C; +0x54
		FootClass * const leader = FetchLeader(); // 0x6EC3D0, inlined
		unsigned const threat = QuarryToThreat(action->Argument); // 0x645BB0
		CoordStruct around = leader->Location; // +0x9C
		AssignMissionTarget(leader->GreatestThreat(threat, &around, Type->OnlyTargetHouseEnemy)); // slot 241; +0xF7
		if (QueuedFocus == nullptr || !Any_Member_Can_Shoot(this)) {
			StepCompleted = true; // +0x80
		}
	}
	// Asked again (the original's second loop).
	if (QueuedFocus == nullptr || !Any_Member_Can_Shoot(this)) {
		StepCompleted = true;
	}
	CoordinateAttack(); // 0x6EB490
}

// gamemd 0x6ECCE0 TeamClass::Step_PatrolToWaypoint(ScriptActionNode *, bool) (?)
void TeamClass::Step_PatrolToWaypoint(ScriptActionNode * action, bool firstPass)
{
	CellClass * const waypoint = ScenarioClass::Instance->GetWaypointCell(action->Argument); // 0xA8B230; 0x68BCE0
	if (firstPass) {
		AssignMissionTarget(waypoint);
	}
	if (Focus == nullptr) { // +0x40
		// The step the script is on; its argument compared unsigned with
		// the 702 waypoints.
		ScriptActionNode current;
		CurrentScript->GetCurrentAction(&current); // +0x28; 0x691500
		if (static_cast<unsigned>(current.Argument) < 0x2BE) {
			AssignMissionTarget(waypoint);
		}
	}
	// [AI] PatrolScan minutes (0x7E27F8: 900 frames each); a period of 0
	// divides by zero in the original.
	int const period = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->PatrolScan, 900.0)); // +0x1150
	if (period != 0 && Unsorted::CurrentFrame % period == 0) {
		FootClass * const leader = FetchLeader(); // inlined
		if (leader != nullptr) {
			CoordStruct around = leader->Location; // +0x9C
			AbstractClass * const threat = leader->GreatestThreat(1, &around, false); // slot 241
			if (threat != nullptr) {
				AssignMissionTarget(threat);
			} else if (Focus != waypoint) {
				AssignMissionTarget(nullptr);
			}
		}
	}
	if (Focus != nullptr && (Focus->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0) { // +0x14 bit 2
		CoordinateAttack(); // 0x6EB490
		return;
	}
	CoordinateMove(); // 0x6EBAD0
}

// gamemd 0x6ED7E0 TeamClass::Step_DoMission(ScriptActionNode *, bool) (?)
void TeamClass::Step_DoMission(ScriptActionNode * action, bool firstPass)
{
	(void)firstPass;
	Mission const mission = static_cast<Mission>(action->Argument); // +0x04
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) {
		if (Is_Straggler(member)) {
			Gather_Straggler(this, member);
		}
		if (!Is_Active_Member(member) || member->Target != nullptr) { // +0x2B4
			continue;
		}
		if (member->Destination == nullptr // +0x5A4
			&& member->DistanceFrom3D(SpawnCell) > GetStrayDistance() * 2 && mission != Mission::Area_Guard) { // 0x5F6360
			// Back to the spawn cell, then to the cell sub_4DA020 gives
			// for it.
			member->QueueMission(Mission::Move, false); // slot 122
			member->SetDestination(SpawnCell, true); // slot 288
			member->QueueMission(Mission::Move, false);
			CellStruct const spawn = Cell_Of(SpawnCell);
			CellStruct cell;
			member->sub_4DA020(&cell, &spawn); // 0x4DA020
			member->SetDestination(MapClass::Instance.GetCellAt(cell), true); // 0x5657A0
			continue;
		}
		if (member->Target != nullptr || member->Destination != nullptr) {
			continue;
		}
		if (member->GetCurrentMission() == mission) { // slot 97
			continue;
		}
		if (mission == Mission::Guard && member->GetCurrentMission() == Mission::Unload) {
			continue;
		}
		member->SetArchiveTarget(nullptr); // 0x70C610
		member->QueueMission(mission, false);
		member->SetTarget(nullptr); // slot 242
		member->SetDestination(nullptr, true);
	}
}

// gamemd 0x6EFC70 TeamClass::Step_IronCurtainMe(ScriptActionNode *, bool) (?)
void TeamClass::Step_IronCurtainMe(ScriptActionNode * action, bool firstPass)
{
	(void)action;
	(void)firstPass;
	FootClass * const leader = FetchLeader(); // 0x6EC3D0, inlined
	if (leader == nullptr) {
		StepCompleted = true; // +0x80
		return;
	}
	HouseClass * const house = leader->Owner; // +0x21C
	if constexpr (Library::Points) {
		// LIBRARY Gamma11 script 55, SW.Group=, SW.AITargeting=IronCurtain
		// (Ares 2.0): any weapon of the mode and the argument's group.
		if (Library::Gamma11::In_Series()) {
			SuperClass * pick = nullptr;
			int const state = Library::Gamma11::Curtain_Pick(house, action->Argument, &pick);
			if (state == Library::Gamma11::Curtain_Fire) {
				house->Fire_SW(house->Supers.FindItemIndex(pick), Cell_Of(SpawnCell));
			}
			if (state != Library::Gamma11::Curtain_Waits) {
				StepCompleted = true;
			}
			return;
		}
	}
	SuperClass * const curtain = Super_Of_Kind(house, 1, false);
	if (curtain == nullptr) {
		StepCompleted = true;
		return;
	}
	if (curtain->IsReady && Power_Is_Full(house)) { // +0x6F
		// Quirk kept: the weapon's kind (1) is handed to Fire_SW as the
		// index into the house's superweapons.
		house->Fire_SW(curtain->Type->Type, Cell_Of(SpawnCell)); // 0x4FAE50
		StepCompleted = true;
		return;
	}
	if (Super_Will_Not_Do(curtain)) {
		StepCompleted = true;
	}
}

// gamemd 0x6EFE60 TeamClass::Step_ChronoshiftToBuilding(ScriptActionNode *, bool) (?)
void TeamClass::Step_ChronoshiftToBuilding(ScriptActionNode * action, bool firstPass)
{
	(void)firstPass;
	FootClass * const leader = FetchLeader(); // inlined
	if (leader == nullptr) {
		StepCompleted = true;
		return;
	}
	HouseClass * const house = leader->Owner;
	// LIBRARY Delta4 [General] AIChronoSphereSW=, AIChronoWarpSW= (Phobos
	// 0.4).
	SuperClass * const sphere = Library::Points ? Library::Delta4::AI_Chrono_Super(house, 3) : Super_Of_Kind(house, 3, true);
	SuperClass * const warp = Library::Points ? Library::Delta4::AI_Chrono_Super(house, 4) : Super_Of_Kind(house, 4, true);
	if (sphere == nullptr || warp == nullptr) {
		StepCompleted = true;
		return;
	}
	if (sphere->IsReady && Power_Is_Full(house)) {
		unsigned const argument = static_cast<unsigned>(action->Argument);
		// The type is read without a range check in the original.
		BuildingTypeClass * const type = Building_Type_At(static_cast<int>(argument & 0xFFFF)); // 0xA83C6C
		BuildingClass * const building = FindBuilding(type, Enemy_Of(leader), leader, static_cast<int>(argument >> 16 & 0xFFFF), // 0x6EEBD0
			Type->OnlyTargetHouseEnemy); // +0xF7
		Chronoshift_To(this, house, sphere, warp, building);
		return;
	}
	if (Super_Will_Not_Do(sphere)) {
		StepCompleted = true;
	}
}

// gamemd 0x6F0130 TeamClass::Step_ChronoshiftToTarget(ScriptActionNode *, bool) (?)
void TeamClass::Step_ChronoshiftToTarget(ScriptActionNode * action, bool firstPass)
{
	(void)firstPass;
	FootClass * const leader = FetchLeader(); // inlined
	if (leader == nullptr) {
		StepCompleted = true;
		return;
	}
	HouseClass * const house = leader->Owner;
	// LIBRARY Delta4 [General] AIChronoSphereSW=, AIChronoWarpSW= (Phobos
	// 0.4).
	SuperClass * const sphere = Library::Points ? Library::Delta4::AI_Chrono_Super(house, 3) : Super_Of_Kind(house, 3, true);
	SuperClass * const warp = Library::Points ? Library::Delta4::AI_Chrono_Super(house, 4) : Super_Of_Kind(house, 4, true);
	if (sphere == nullptr || warp == nullptr) {
		StepCompleted = true;
		return;
	}
	if (sphere->IsReady && Power_Is_Full(house)) {
		unsigned const threat = QuarryToThreat(action->Argument); // 0x645BB0
		CoordStruct around = leader->Location; // +0x9C
		AbstractClass * const target = leader->GreatestThreat(threat, &around, Type->OnlyTargetHouseEnemy); // slot 241
		Chronoshift_To(this, house, sphere, warp, target);
		return;
	}
	if (Super_Will_Not_Do(sphere)) {
		StepCompleted = true;
	}
}

// gamemd 0x6EE800 TeamClass::Step_Scout(ScriptActionNode *, bool) (?)
void TeamClass::Step_Scout(ScriptActionNode * action, bool firstPass)
{
	(void)action;
	(void)firstPass;
	bool picked = true;
	if (Target == nullptr) { // +0x30
		DynamicVectorClass<ScoutStruct> const & nodes = Owner->ScoutNodes; // +0x2C; +0x561C
		int open = 0;
		for (int i = 0; i < nodes.Count; ++i) {
			if (!nodes.Items[i].IsPreferred) { // +0x04
				++open;
			}
		}
		if (open < 1) {
			picked = false;
		} else {
			int skip = ScenarioClass::Instance->Random.RandomRanged(0, open - 1); // 0xA8B230 +0x218; 0x65C7E0
			for (int i = 0; i < nodes.Count; ++i) {
				if (nodes.Items[i].IsPreferred) {
					continue;
				}
				if (skip == 0) {
					Target = nodes.Items[i].House;
					break;
				}
				--skip;
			}
			// Its buildings, in the order of BuildingClass::Array (0xA8EB40;
			// a DynamicVectorClass grown by 10, 0x510550, in the original).
			std::vector<BuildingClass *> theirs;
			for (int i = 0; i < BuildingClass::Array.Count; ++i) {
				BuildingClass * const building = BuildingClass::Array.Items[i];
				if (building->Owner == Target) { // +0x21C
					theirs.push_back(building);
				}
			}
			if (theirs.empty()) {
				Owner->PreferScout(Target); // 0x504860
				Target = nullptr;
			} else {
				BuildingClass * const building = theirs[ScenarioClass::Instance->Random.RandomRanged(0,
					static_cast<int>(theirs.size()) - 1)];
				FootClass * const leader = FetchLeader(); // 0x6EC3D0, inlined
				// The original asks a null leader (a team without members)
				// for its type; nothing is assigned here.
				if (leader != nullptr) {
					CellStruct const zero{0, 0};
					CellStruct result;
					MapClass & map = MapClass::Instance; // 0x87F7E8
					CellStruct const place = *map.NearByLocation(result, Coord2Cell(building->Location), // +0x9C; 0x56DC20
						leader->GetTechnoType()->SpeedType, -1, static_cast<MovementZone>(0), false, 1, 1, false, false, // slot 33; +0x67C
						false, true, zero, false, false);
					// None found (the zero cell, 0xB0E948): no target.
					AssignMissionTarget(place.X == 0 && place.Y == 0 ? nullptr : map.GetCellAt(place)); // 0x5657A0; 0x6E9050
				}
			}
		}
	} else {
		FootClass * const leader = FetchLeader(); // inlined
		if (leader != nullptr && leader->CurrentMission != Mission::Move && leader->QueuedMission != Mission::Move) { // +0xAC; +0xB4
			Owner->PreferScout(Target);
			Target = nullptr;
		}
	}
	CoordinateMove(); // 0x6EBAD0
	StepCompleted = !picked; // +0x80
}

// gamemd 0x6EF700 TeamClass::Step_GatherAtEnemyBase(ScriptActionNode *, bool) (?)
void TeamClass::Step_GatherAtEnemyBase(ScriptActionNode * action, bool firstPass)
{
	(void)action;
	if (firstPass) {
		// FetchLeader, inlined (through IsUsable, 0x6EF9E0).
		FootClass * const leader = FetchLeader();
		if (leader == nullptr) {
			StepCompleted = true; // +0x80
			return;
		}
		HouseClass * const enemy = Enemy_Of(leader); // +0x21C; +0x5600; 0xA8022C
		if (enemy == nullptr) {
			StepCompleted = true;
			return;
		}
		CoordStruct buffer;
		CoordStruct const theirs = *enemy->GetBaseCenterCoords(&buffer); // 0x50DF30
		if (theirs.X == 0 && theirs.Y == 0 && theirs.Z == 0) { // 0xB0E968
			StepCompleted = true;
			return;
		}
		CoordStruct ours = *leader->Owner->GetBaseCenterCoords(&buffer);
		if (ours.X == 0 && ours.Y == 0 && ours.Z == 0) {
			ours = *leader->GetCoords(&buffer); // slot 18
		}
		short const facing = Facing_Of(static_cast<int>(static_cast<unsigned>(ours.X) - static_cast<unsigned>(theirs.X)),
			static_cast<int>(static_cast<unsigned>(ours.Y) - static_cast<unsigned>(theirs.Y)));
		if constexpr (Library::Points) {
			// LIBRARY Gamma11 script 53's argument (Ares 2.0).
			Library::Gamma11::Gather_For(false, action->Argument);
		}
		Target_Place_Near(this, leader, Safe_Distance_Cell(theirs, facing));
		// (The compiled-out debug print 0x4068E0 of the team type's name and
		// the cell is dropped.)
	}
	CoordinateMove(); // 0x6EBAD0
}

// gamemd 0x6EFA10 TeamClass::Step_RegroupAtBase(ScriptActionNode *, bool) (?)
void TeamClass::Step_RegroupAtBase(ScriptActionNode * action, bool firstPass)
{
	(void)action;
	if (firstPass) {
		FootClass * const leader = FetchLeader(); // inlined
		// The original reads the owner of a null leader (a team without
		// members); nothing is assigned here.
		if (leader != nullptr) {
			HouseClass * const enemy = Enemy_Of(leader);
			CoordStruct buffer;
			CoordStruct const ours = *leader->Owner->GetBaseCenterCoords(&buffer); // 0x50DF30
			short facing;
			if (enemy == nullptr) {
				// A random byte as the high byte of the facing.
				int const random = ScenarioClass::Instance->Random.RandomRanged(0, 255); // 0x65C7E0
				facing = static_cast<short>(static_cast<unsigned short>((random & 0xFF) << 8));
			} else {
				CoordStruct const theirs = *enemy->GetBaseCenterCoords(&buffer);
				facing = Facing_Of(static_cast<int>(static_cast<unsigned>(theirs.X) - static_cast<unsigned>(ours.X)),
					static_cast<int>(static_cast<unsigned>(theirs.Y) - static_cast<unsigned>(ours.Y)));
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma11 script 54's argument, AIFriendlyDistance=
				// (Ares 2.0).
				Library::Gamma11::Gather_For(true, action->Argument);
			}
			Target_Place_Near(this, leader, Safe_Distance_Cell(ours, facing));
		}
	}
	CoordinateMove(); // 0x6EBAD0
}

// gamemd 0x6EE1B0 TeamClass::Step_Reshroud(ScriptActionNode *, bool) (?)
void TeamClass::Step_Reshroud(ScriptActionNode * action, bool firstPass)
{
	(void)action;
	(void)firstPass;
	MapClass::Instance.ResetShroud(nullptr); // 0x87F7E8; 0x577BB0
	StepCompleted = true; // +0x80
}

// gamemd 0x6EE1D0 TeamClass::Step_RevealMap(ScriptActionNode *, bool) (?)
void TeamClass::Step_RevealMap(ScriptActionNode * action, bool firstPass)
{
	(void)action;
	(void)firstPass;
	MapClass::Instance.ClearShroud(nullptr); // 0x577F30
	StepCompleted = true;
}

// gamemd 0x6ED4D0 TeamClass::Step_Deploy(ScriptActionNode *, bool) (?)
void TeamClass::Step_Deploy(ScriptActionNode * action, bool firstPass)
{
	(void)action;
	(void)firstPass;
	bool done = true;
	for (FootClass * member = FirstUnit; member != nullptr; member = member->NextTeamMember) { // +0x54; +0x5D8
		if (!member->IsAlive) { // +0x90
			continue;
		}
		if (Is_Straggler(member)) {
			Gather_Straggler(this, member);
		}
		if (!Is_Active_Member(member)) {
			continue;
		}
		// What kind of deployer it is (the kind asked each time).
		BuildingTypeClass * into = nullptr;
		bool const unpacks = member->WhatAmI() == AbstractType::Unit // slot 11
			&& (into = static_cast<UnitClass *>(member)->Type->DeploysInto) != nullptr; // +0x6C4; +0x404
		bool const simple = member->WhatAmI() == AbstractType::Unit
			&& static_cast<UnitClass *>(member)->Type->IsSimpleDeployer; // +0xE13
		bool const infantry = member->WhatAmI() == AbstractType::Infantry
			&& static_cast<InfantryClass *>(member)->IsDeployer(); // 0x5224E0
		if (unpacks) {
			done = false;
			if (member->GetCurrentMission() == Mission::Unload) { // slot 97
				continue;
			}
			member->Mark(MarkType::Up); // slot 73
			CellStruct cell;
			if (into->CanPlaceHere(member->GetMapCoords(&cell), nullptr)) { // slot 110; slot 42
				member->Mark(MarkType::Down);
				member->SetDestination(nullptr, true); // slot 288
				member->SetTarget(nullptr); // slot 242
				member->QueueMission(Mission::Unload, false); // slot 122
			} else {
				into->FlushForPlacement(member->GetMapCoords(&cell), member->Owner); // 0x45EE70; +0x21C
				member->Mark(MarkType::Down);
				if constexpr (Library::Points) {
					// LIBRARY Delta3 (Phobos 0.3): it looks for room nearby.
					Library::Delta3::Deploy_Elsewhere(static_cast<UnitClass *>(member));
				}
			}
		} else if ((simple || infantry) && member->GetCurrentMission() != Mission::Unload) {
			member->QueueMission(Mission::Unload, false);
		}
	}
	if (done) {
		StepCompleted = true; // +0x80
	}
}

// gamemd 0x6EA0D0 TeamClass::RegroupNearBase() (?)
void TeamClass::RegroupNearBase()
{
	IsMoving = false; // +0x7F
	CurrentScript->ClearMission(); // +0x28; 0x691590
	if (TotalObjects < 1) { // +0x48
		SpawnCell = nullptr; // +0x34
		return;
	}
	CalcCenter(&SpawnCell, &ClosestMember); // 0x6EAEE0; +0x38
	if (SpawnCell == nullptr) {
		if (ClosestMember == nullptr) {
			return;
		}
		SpawnCell = ClosestMember;
	}
	CellStruct where = Cell_Of(SpawnCell); // slot 18
	int best = INT_MAX;
	// The count is read once, the items each time.
	int const count = Owner->Buildings.Count; // +0x2C; +0x78
	for (int i = 0; i < count; ++i) {
		BuildingClass * const building = Owner->Buildings.Items[i]; // +0x6C
		if (building == nullptr || building->InLimbo || building->GetWeapon(0)->WeaponType != nullptr) { // +0x81; slot 254
			continue;
		}
		CellStruct const cell = Cell_Of(building);
		CoordStruct from;
		CoordStruct to;
		SpawnCell->GetCoords(&from);
		building->GetCoords(&to);
		int const distance = Inline_Distance(from, to); // 0x4CAC40
		unsigned const threat = MapClass::Instance.GetThreatPosed(cell, Owner); // 0x56BCD0
		int value = static_cast<int>((threat + 1u) * static_cast<unsigned>(distance));
		if (building->Type->UnitRepair) { // +0x520; +0x16A9
			value /= 2;
		}
		if (value >= best) {
			continue;
		}
		CellStruct const center = Cell_Of(SpawnCell);
		FootClass * const leader = FetchLeader(); // 0x6EC3D0, inlined
		CellStruct result;
		CellStruct const found = *leader->FindCellPast(&result, &center, &cell, 2, 4); // 0x4CBC40
		if (found.X != 0 || found.Y != 0) { // 0xB0E948
			best = value;
			where = found;
		}
	}
	Focus = MapClass::Instance.GetCellAt(where); // 0x5657A0; +0x40
	CoordinateMove(); // 0x6EBAD0
}
