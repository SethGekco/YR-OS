// Library Delta 3 (Phobos 0.3 and 0.3.0.1), batch d-9a: the AI's new
// team script actions: attacks 10000-10017 and moves 10050-10061 on a
// target group or an [AITargetTypes] list, 10102 regroup around the
// leader, the pre-actions 12000-12002 and 14000, the AI trigger weights
// 14001-14003, and the flow actions 16000-16004 ([AIScriptsList]);
// delta3.h. 10100, 10101 and 10103 are Delta 2's (delta2scripts.cpp).
// From Delta 4 (Phobos 0.4), 16005 goes back to the script the latest
// 16004 replaced, on the line after that 16004, and 10104 chronoshifts
// the team near its enemy's base; the attack and move actions no longer
// pick an InvisibleInGame=yes building.

#include "library/delta3.h"
#include "library/delta4.h"
#include "library/library.h"

#include "aircraft/aircraftclass.h"
#include "aitrigger/aitriggertypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "map/mapclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "side/sideclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "techno/technoclass.h"
#include "text/stricmp.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace Library {
namespace Delta3 {

namespace {

// [AITargetTypes] and [AIScriptsList]: lists by their key's number.
std::unordered_map<int, std::vector<std::string>> TargetLists;
std::unordered_map<int, std::vector<std::string>> ScriptLists;

// The Ares keys the target groups ask about (read here, with or without
// Gamma): InhibitorRange= and RadarJamRadius= above 0, SuperWeapons= set.
enum : unsigned { KeyInhibitor = 1, KeyJammer = 2, KeySupers = 4 };
std::unordered_map<TechnoTypeClass const *, unsigned> TypeKeys;

// What a team carries from one script line to the next.
struct TeamState
{
	// Pre-actions, for the next attack or move action.
	int WaitRetries = -1; // 12000: -1 not set, 0 for ever
	int Reward = 0;       // 14000
	int CloseEnough = -1; // 12001 (leptons)
	int EndMode = -1;     // 12002
	// The attack or move action running.
	int Line = -1;
	int RetriesLeft = -1;
	int WaitUntil = 0;
	int ActionReward = 0;
	int ActionClose = -1;
	int ActionEnd = 0;
	bool HadTarget = false;
	bool Killed = false;
	// The timed jumps (16000, 16001).
	int JumpMode = 0; // 1 the same line, 2 the next
	int JumpFrames = 0;
	int JumpStart = 0;
	// Delta 4 (Phobos 0.4): the scripts 16004 replaced, each with its
	// 16004 line, for 16005 to go back to (the latest first).
	std::vector<std::pair<ScriptTypeClass *, int>> Previous;
};

std::unordered_map<TeamClass const *, TeamState> Teams;

int const Second = 15; // frames

std::vector<std::string> Names(char const * value)
{
	std::vector<std::string> names;
	std::string name;
	for (char const * at = value;; ++at) {
		if (*at == ',' || *at == '\0') {
			std::size_t first = name.find_first_not_of(" \t");
			std::size_t last = name.find_last_not_of(" \t");
			if (first != std::string::npos) {
				names.push_back(name.substr(first, last - first + 1));
			}
			name.clear();
			if (*at == '\0') {
				break;
			}
		} else {
			name += *at;
		}
	}
	return names;
}

void Read_Lists(CCINIClass * ini, char const * section, std::unordered_map<int, std::vector<std::string>> & lists)
{
	int const count = ini->GetKeyCount(section);
	for (int index = 0; index < count; ++index) {
		char const * const key = ini->GetKeyName(section, index);
		if (key == nullptr) {
			continue;
		}
		char * end = nullptr;
		long const number = std::strtol(key, &end, 10);
		if (end == key || number < 0) {
			continue;
		}
		char value[0x800];
		ini->ReadString(section, key, "", value, sizeof(value));
		lists[static_cast<int>(number)] = Names(value);
	}
}

bool Alive(TechnoClass const * techno)
{
	return techno != nullptr && techno->IsAlive && techno->IsOnMap && !techno->InLimbo && techno->Health > 0;
}

// The team's leader: the living member of the highest LeadershipRating=,
// the first of them.
FootClass * Leader(TeamClass const * team)
{
	FootClass * best = nullptr;
	int rating = 0;
	for (FootClass * member = team->FirstUnit; member != nullptr; member = member->NextTeamMember) {
		if (!Alive(member)) {
			continue;
		}
		TechnoTypeClass const * const type = member->GetTechnoType();
		int const value = type != nullptr ? type->LeadershipRating : 0;
		if (best == nullptr || value > rating) {
			best = member;
			rating = value;
		}
	}
	return best;
}

long long Distance(ObjectClass const * from, ObjectClass const * to)
{
	CoordStruct a;
	CoordStruct b;
	from->GetCoords(&a);
	to->GetCoords(&b);
	long long const dx = a.X - b.X;
	long long const dy = a.Y - b.Y;
	return dx * dx + dy * dy;
}

bool Civilian(HouseClass const * house, int civilianSide)
{
	return house != nullptr && house->Type != nullptr && house->Type->SideIndex == civilianSide;
}

bool In_Water(TechnoClass const * techno)
{
	CellClass const * const cell = techno->GetCell();
	return cell != nullptr && cell->Tile_Is_Water();
}

bool Mind_Controller(TechnoClass * techno)
{
	for (int index = 0; index < 2; ++index) {
		WeaponStruct const * const weapon = techno->GetWeapon(index);
		if (weapon != nullptr && weapon->WeaponType != nullptr && weapon->WeaponType->Warhead != nullptr
			&& weapon->WeaponType->Warhead->MindControl) {
			return true;
		}
	}
	return false;
}

bool Listed(TypeList<BuildingTypeClass *> const & list, TechnoTypeClass const * type)
{
	for (int index = 0; index < list.Count; ++index) {
		if (list.Items[index] == type) {
			return true;
		}
	}
	return false;
}

unsigned Keys_Of(TechnoTypeClass const * type)
{
	auto const found = TypeKeys.find(type);
	return found != TypeKeys.end() ? found->second : 0u;
}

// The owners an action takes its targets from.
enum Side { Enemies, Friends };

// Whether `target` is one of target group `group` (the docs' Target
// Type# 1 to 36) for `team`, its leader `leader`.
bool In_Group(int group, TechnoClass * target, TeamClass const * team, FootClass const * leader, Side side,
	int civilianSide)
{
	HouseClass const * const owner = target->Owner;
	HouseClass const * const ours = team->Owner;
	if (owner == nullptr || ours == nullptr) {
		return false;
	}
	bool const allied = owner == ours || ours->IsAlliedWith(owner);
	bool const civilian = Civilian(owner, civilianSide);
	// "Enemy": not allied, not a civilian; "any": not allied (the attacks)
	// or allied (the friendly moves).
	bool const enemy = side == Enemies ? !allied && !civilian : allied;
	bool const any = side == Enemies ? !allied : allied;
	AbstractType const kind = target->WhatAmI();
	bool const isBuilding = kind == AbstractType::Building;
	bool const isUnit = kind == AbstractType::Unit;
	bool const isInfantry = kind == AbstractType::Infantry;
	bool const isAircraft = kind == AbstractType::Aircraft;
	TechnoTypeClass const * const type = target->GetTechnoType();
	if (type == nullptr) {
		return false;
	}
	BuildingTypeClass const * const building = isBuilding ? static_cast<BuildingTypeClass const *>(type) : nullptr;
	UnitTypeClass const * const unit = isUnit ? static_cast<UnitTypeClass const *>(type) : nullptr;
	// A building counted with the vehicles: from Delta 4 (Phobos 0.4) one
	// considered a vehicle (BuildingTypeClass::IsVehicle: ConsideredVehicle=,
	// else UndeploysInto= with a 1x1 foundation), no longer by Artillary=,
	// TickTank=, ICBMLauncher= or SensorArray=.
	bool const series4 = Delta_Series() >= 4;
	bool const special = building != nullptr
		&& (series4 ? building->IsVehicle()
				: (building->Artillary || building->TickTank || building->ICBMLauncher || building->SensorArray));
	unsigned const keys = Keys_Of(type);
	switch (group) {
	case 1: // Anything
		return enemy;
	case 2: // Structures
		return enemy && building != nullptr && !special;
	case 3: // Ore Miners
		return enemy
			&& ((unit != nullptr && (unit->Harvester || unit->ResourceGatherer))
				|| (building != nullptr && building->ResourceGatherer));
	case 4: // Infantry
		return enemy && isInfantry;
	case 5: // Vehicles
		return enemy && (isUnit || isAircraft || special);
	case 6: // Factories
		return enemy && building != nullptr && building->Factory != AbstractType::None;
	case 7: // Base Defenses
		return enemy && building != nullptr && building->IsBaseDefense;
	case 8: { // House Threats
		if (!enemy) {
			return false;
		}
		AbstractClass const * const aim = target->Target;
		if (aim != nullptr && (aim->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
			&& static_cast<TechnoClass const *>(aim)->Owner == ours) {
			return true;
		}
		// Modelled: "near" the leader is within its Sight=.
		if (leader != nullptr) {
			TechnoTypeClass const * const leaderType = leader->GetTechnoType();
			long long const range = static_cast<long long>(leaderType != nullptr ? leaderType->Sight : 0) * 256;
			return Distance(leader, target) <= range * range;
		}
		return false;
	}
	case 9: // Power Plants
		return enemy && building != nullptr && building->Power > 0;
	case 10: // Occupied
		return any && building != nullptr && static_cast<BuildingClass const *>(target)->Occupants.Count > 0;
	case 11: // Tech Buildings
		return any && building != nullptr
			&& (building->Unsellable || building->Capturable || building->TechLevel < 0
				|| Listed(RulesClass::Instance->NeutralTechBuildings, building));
	case 12: // Refinery
		return enemy
			&& ((building != nullptr && (building->Refinery || building->ResourceGatherer))
				|| (unit != nullptr && unit->ResourceGatherer && !unit->Harvester));
	case 13: // Mind Controller
		return enemy && Mind_Controller(target);
	case 14: // Air Units
		return enemy && (isAircraft || ((isUnit || isInfantry) && target->IsInAir()));
	case 15: // Naval
		return enemy
			&& (((isBuilding || isUnit) && type->Naval) || ((isUnit || isAircraft || isInfantry) && In_Water(target)));
	case 16: // Disruptors
		return enemy
			&& ((keys & (KeyInhibitor | KeyJammer)) != 0
				|| (building != nullptr && (building->CloakGenerator || building->GapGenerator)));
	case 17: // Ground Vehicles
		return enemy
			&& ((isUnit && !type->Naval) || (isAircraft && !target->IsInAir())
				|| (building != nullptr && (series4 ? special : building->UndeploysInto != nullptr)));
	case 18: // Economy
		return enemy
			&& ((unit != nullptr && (unit->Harvester || unit->ResourceGatherer))
				|| (building != nullptr && (building->Refinery || building->ResourceGatherer || building->OrePurifier)));
	case 19: // Infantry Factory
		return enemy && building != nullptr && building->Factory == AbstractType::InfantryType;
	case 20: // Vehicle Factory
		return enemy && building != nullptr && !building->Naval && building->Factory == AbstractType::UnitType;
	case 21: // Aircraft Factory
		return enemy && building != nullptr && building->Factory == AbstractType::AircraftType;
	case 22: // Radar
		return enemy && building != nullptr && (building->Radar || building->SpySat);
	case 23: // Tech Lab
		return enemy && building != nullptr && Listed(RulesClass::Instance->BuildTech, building);
	case 24: // Naval Factory
		return enemy && building != nullptr && building->Naval && building->Factory == AbstractType::UnitType;
	case 25: // Super Weapon
		return enemy && building != nullptr
			&& (building->SuperWeapon >= 0 || building->SuperWeapon2 >= 0 || (keys & KeySupers) != 0);
	case 26: // Construction Yard
		return enemy && building != nullptr && building->ConstructionYard
			&& building->Factory == AbstractType::BuildingType;
	case 27: // Neutrals
		return side == Enemies ? civilian : allied && civilian;
	case 28: // Generators
		return enemy && building != nullptr && (building->CloakGenerator || building->GapGenerator);
	case 29: // Radar Jammer
		return enemy && (keys & KeyJammer) != 0;
	case 30: // Inhibitors
		return enemy && (keys & KeyInhibitor) != 0;
	case 31: // Naval Units
		return enemy && ((isUnit && type->Naval) || ((isUnit || isAircraft || isInfantry) && In_Water(target)));
	case 32: // Mobile Units
		return enemy && (isUnit || isAircraft || isInfantry);
	case 33: // Capturable
		return any && building != nullptr
			&& (building->Capturable || (building->BridgeRepairHut && building->Repairable));
	case 34: { // Area Threats
		if (!enemy || leader == nullptr) {
			return false;
		}
		// Modelled: the leader's guard area is its GuardRange= (leptons),
		// its Sight= without one.
		TechnoTypeClass const * const leaderType = leader->GetTechnoType();
		long long range = leaderType != nullptr ? leaderType->GuardRange : 0;
		if (range <= 0) {
			range = static_cast<long long>(leaderType != nullptr ? leaderType->Sight : 0) * 256;
		}
		return Distance(leader, target) <= range * range;
	}
	case 35: // Vehicle & Naval Factory
		return enemy && building != nullptr && building->Factory == AbstractType::UnitType;
	case 36: // Non-defensive Structures
		return enemy && building != nullptr && !building->IsBaseDefense;
	default:
		return false;
	}
}

bool Named_In(std::vector<std::string> const & names, char const * id)
{
	for (std::string const & name : names) {
		if (id != nullptr && Game_stricmp(name.c_str(), id) == 0) {
			return true;
		}
	}
	return false;
}

// Whether a weapon of `member` may be fired at `target` (its projectile's
// AA= in the air, AG= on the ground; 0.3.0.1: whatever its damage).
bool Can_Fire_At(TechnoClass * member, TechnoClass const * target)
{
	bool const air = target->IsInAir();
	for (int index = 0; index < 2; ++index) {
		WeaponStruct const * const weapon = member->GetWeapon(index);
		if (weapon == nullptr || weapon->WeaponType == nullptr || weapon->WeaponType->Projectile == nullptr) {
			continue;
		}
		if (air ? weapon->WeaponType->Projectile->AA : weapon->WeaponType->Projectile->AG) {
			return true;
		}
	}
	return false;
}

bool Member_Of(TeamClass const * team, TechnoClass const * techno)
{
	for (FootClass const * member = team->FirstUnit; member != nullptr; member = member->NextTeamMember) {
		if (member == techno) {
			return true;
		}
	}
	return false;
}

bool Team_Can_Fire_At(TeamClass const * team, TechnoClass const * target)
{
	for (FootClass * member = team->FirstUnit; member != nullptr; member = member->NextTeamMember) {
		if (Alive(member) && Can_Fire_At(member, target)) {
			return true;
		}
	}
	return false;
}

// How an attack or move action picks.
struct Pick
{
	bool List;      // an [AITargetTypes] index, not a Target Type#
	bool Repeats;   // an attack that goes on after its target dies
	bool Farther;
	bool Threat;
	bool Random;    // one random type of the list
	bool Move;
	Side Owners;
};

bool Decode(int action, Pick * pick)
{
	*pick = Pick{false, true, false, false, false, false, Enemies};
	if (action >= 10000 && action <= 10017) {
		static struct {
			bool List, Repeats, Farther, Threat, Random;
		} const attacks[18] = {
			{false, true, false, false, false}, {false, false, false, false, false}, // 10000, 10001
			{true, true, false, false, false},  {true, false, false, false, false},  // 10002, 10003
			{true, true, false, false, true},                                       // 10004
			{false, true, true, false, false},  {false, false, true, false, false},  // 10005, 10006
			{true, true, true, false, false},   {true, false, true, false, false},   // 10007, 10008
			{true, true, true, false, true},                                        // 10009
			{false, true, false, true, false},  {false, false, false, true, false},  // 10010, 10011
			{true, true, false, true, false},   {true, false, false, true, false},   // 10012, 10013
			{false, true, true, true, false},   {false, false, true, true, false},   // 10014, 10015
			{true, true, true, true, false},    {true, false, true, true, false},    // 10016, 10017
		};
		auto const & row = attacks[action - 10000];
		*pick = Pick{row.List, row.Repeats, row.Farther, row.Threat, row.Random, false, Enemies};
		return true;
	}
	if (action >= 10050 && action <= 10061) {
		int const step = action - 10050;
		int const kind = step % 3;    // Target Type#, list, a random type of the list
		int const half = step / 3;    // enemy closer, friendly closer, enemy farther, friendly farther
		bool const friendly = half == 1 || half == 3;
		bool const farther = half >= 2;
		// The enemy's whole groups and lists go by threat; a random type
		// and the friendly ones by distance alone.
		bool const threat = !friendly && kind != 2;
		*pick = Pick{kind != 0, true, farther, threat, kind == 2, true, friendly ? Friends : Enemies};
		return true;
	}
	return false;
}

double Threat_Of(TechnoClass const * target, TeamClass const * team)
{
	TechnoTypeClass const * const type = target->GetTechnoType();
	double threat = type != nullptr ? type->ThreatPosed + type->SpecialThreatValue
		* RulesClass::Instance->TargetSpecialThreatCoefficientDefault : 0.0;
	if (team->Owner != nullptr && target->Owner != nullptr && team->Owner->EnemyHouseIndex >= 0
		&& target->Owner->ArrayIndex == team->Owner->EnemyHouseIndex) {
		threat += RulesClass::Instance->EnemyHouseThreatBonus;
	}
	return threat;
}

TechnoClass * Find_Target(TeamClass const * team, Pick const & pick, int argument)
{
	FootClass const * const leader = Leader(team);
	if (leader == nullptr || team->Owner == nullptr) {
		return nullptr;
	}
	std::vector<std::string> const * list = nullptr;
	std::vector<std::string> one;
	if (pick.List) {
		auto const found = TargetLists.find(argument);
		if (found == TargetLists.end() || found->second.empty()) {
			return nullptr;
		}
		list = &found->second;
		if (pick.Random) {
			int const size = static_cast<int>(list->size());
			one.push_back((*list)[ScenarioClass::Instance->Random.RandomRanged(0, size - 1)]);
			list = &one;
		}
	}
	int const civilianSide = SideClass::FindIndex("Civilian");
	TechnoClass * best = nullptr;
	double bestThreat = 0.0;
	long long bestDistance = 0;
	for (int index = 0; index < TechnoClass::Array.Count; ++index) {
		TechnoClass * const target = TechnoClass::Array.Items[index];
		if (!Alive(target) || target->CloakState == 2) {
			continue;
		}
		// From Delta 4 (Phobos 0.4's fix) no InvisibleInGame=yes building.
		if (Delta_Series() >= 4 && target->WhatAmI() == AbstractType::Building
			&& static_cast<BuildingClass const *>(target)->Type->InvisibleInGame) {
			continue;
		}
		if (Member_Of(team, target)) {
			continue;
		}
		if (list != nullptr) {
			TechnoTypeClass const * const type = target->GetTechnoType();
			HouseClass const * const owner = target->Owner;
			bool const allied = owner != nullptr && (owner == team->Owner || team->Owner->IsAlliedWith(owner));
			if (type == nullptr || owner == nullptr || !Named_In(*list, type->ID)
				|| (pick.Owners == Enemies ? allied : !allied)) {
				continue;
			}
		} else if (!In_Group(argument, target, team, leader, pick.Owners, civilianSide)) {
			continue;
		}
		if (!pick.Move && !Team_Can_Fire_At(team, target)) {
			continue;
		}
		// From Delta 4 (Phobos 0.4) an attack asks the target's map zone
		// (TargetZoneScanType=).
		if (!pick.Move && Delta_Series() >= 4 && !Delta4::Script_Zone_Allows(const_cast<FootClass *>(leader), target)) {
			continue;
		}
		// Modelled: the higher threat first (the threat actions), then the
		// nearer (farther) to the leader; the first of equals.
		double const threat = pick.Threat ? Threat_Of(target, team) : 0.0;
		long long const distance = Distance(leader, target);
		bool better = best == nullptr;
		if (!better && threat != bestThreat) {
			better = threat > bestThreat;
		} else if (!better) {
			better = pick.Farther ? distance > bestDistance : distance < bestDistance;
		}
		if (better) {
			best = target;
			bestThreat = threat;
			bestDistance = distance;
		}
	}
	return best;
}

void Order(TeamClass * team, TechnoClass * target, bool move)
{
	for (FootClass * member = team->FirstUnit; member != nullptr; member = member->NextTeamMember) {
		if (!Alive(member)) {
			continue;
		}
		if (!move && Can_Fire_At(member, target)) {
			if (member->Target != target) {
				member->SetTarget(target);
				member->QueueMission(Mission::Attack, false);
			}
		} else if (member->Destination != target) {
			member->SetDestination(target, true);
			member->QueueMission(Mission::Move, false);
		}
	}
}

void Weigh(TeamClass const * team, double delta)
{
	if (team->Type == nullptr || delta == 0.0) {
		return;
	}
	for (int index = 0; index < AITriggerTypeClass::Array.Count; ++index) {
		AITriggerTypeClass * const trigger = AITriggerTypeClass::Array.Items[index];
		if (trigger == nullptr || (trigger->Team1 != team->Type && trigger->Team2 != team->Type)) {
			continue;
		}
		double weight = trigger->Weight_Current + delta;
		if (weight > trigger->Weight_Maximum) {
			weight = trigger->Weight_Maximum;
		}
		if (weight < trigger->Weight_Minimum) {
			weight = trigger->Weight_Minimum;
		}
		trigger->Weight_Current = weight;
	}
}

void End_Script(TeamClass * team)
{
	// The script is over: the team is done at its next step.
	if (team->CurrentScript != nullptr && team->CurrentScript->Type != nullptr) {
		team->CurrentScript->CurrentMission = team->CurrentScript->Type->ActionsCount - 1;
	}
	team->StepCompleted = true;
}

// Whether the move is over: the leader (12002 mode 0), one member (1) or
// all of them (2) within the distance of `target`.
bool Arrived(TeamClass const * team, TechnoClass const * target, int distance, int mode)
{
	long long const limit = static_cast<long long>(distance) * distance;
	if (mode == 0) {
		FootClass const * const leader = Leader(team);
		return leader != nullptr && Distance(leader, target) <= limit;
	}
	bool any = false;
	bool all = true;
	for (FootClass * member = team->FirstUnit; member != nullptr; member = member->NextTeamMember) {
		if (!Alive(member)) {
			continue;
		}
		bool const near = Distance(member, target) <= limit;
		any = any || near;
		all = all && near;
	}
	return mode == 1 ? any : any && all;
}

void Target_Action(TeamClass * team, ScriptActionNode const & node, bool firstPass, Pick const & pick)
{
	TeamState & state = Teams[team];
	int const line = team->CurrentScript != nullptr ? team->CurrentScript->CurrentMission : -1;
	if (firstPass || state.Line != line) {
		state.Line = line;
		state.HadTarget = false;
		state.Killed = false;
		state.WaitUntil = 0;
		// The pre-actions go with this action: 12000 and 14000 with an
		// attack, 12001 and 12002 with a move.
		if (pick.Move) {
			state.RetriesLeft = -1;
			state.ActionReward = 0;
			state.ActionClose = state.CloseEnough;
			state.ActionEnd = state.EndMode < 0 ? 0 : state.EndMode;
			state.CloseEnough = -1;
			state.EndMode = -1;
		} else {
			state.RetriesLeft = state.WaitRetries;
			state.ActionReward = state.Reward;
			state.ActionClose = -1;
			state.ActionEnd = 0;
			state.WaitRetries = -1;
			state.Reward = 0;
		}
	}
	TechnoClass * target = nullptr;
	AbstractClass * const focus = team->QueuedFocus;
	if (focus != nullptr && (focus->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		&& Alive(static_cast<TechnoClass *>(focus))) {
		target = static_cast<TechnoClass *>(focus);
	}
	if (target != nullptr) {
		if (pick.Move) {
			int const distance = state.ActionClose >= 0 ? state.ActionClose : RulesClass::Instance->CloseEnough;
			if (Arrived(team, target, distance, state.ActionEnd)) {
				team->StepCompleted = true;
				return;
			}
		}
		Order(team, target, pick.Move);
		return;
	}
	// No target (any more).
	if (state.HadTarget) {
		state.HadTarget = false;
		if (state.Killed) {
			state.Killed = false;
			Weigh(team, state.ActionReward);
			if (!pick.Repeats) {
				team->StepCompleted = true;
				return;
			}
		}
		team->AssignMissionTarget(nullptr);
	}
	if (Unsorted::CurrentFrame < state.WaitUntil) {
		return;
	}
	target = Find_Target(team, pick, node.Argument);
	if (target == nullptr) {
		// 12000: wait a second and look again, so many times (0: for ever).
		if (state.RetriesLeft == 0 || state.RetriesLeft > 1) {
			if (state.RetriesLeft > 1) {
				--state.RetriesLeft;
			}
			state.WaitUntil = Unsorted::CurrentFrame + Second;
			return;
		}
		team->StepCompleted = true;
		return;
	}
	team->AssignMissionTarget(target);
	state.HadTarget = true;
	Order(team, target, pick.Move);
	if (!pick.Move && target->IsInAir()) {
		// Aircraft that attack air units end the script (as the docs say).
		for (FootClass * member = team->FirstUnit; member != nullptr; member = member->NextTeamMember) {
			if (Alive(member) && member->WhatAmI() == AbstractType::Aircraft) {
				End_Script(team);
				return;
			}
		}
	}
}

// 10102,n: n seconds of area guard around the leader, within CloseEnough
// of it; the leader stays.
void Regroup(TeamClass * team, ScriptActionNode const & node, bool firstPass)
{
	FootClass * const leader = Leader(team);
	if (firstPass) {
		team->GuardAreaTimer.Start(node.Argument * Second);
		if (leader != nullptr) {
			leader->SetDestination(nullptr, true);
			leader->QueueMission(Mission::Guard, false);
		}
	}
	if (team->GuardAreaTimer.GetTimeLeft() == 0 || leader == nullptr) {
		team->StepCompleted = true;
		return;
	}
	long long const radius = RulesClass::Instance->CloseEnough;
	CellClass * const cell = leader->GetCell();
	for (FootClass * member = team->FirstUnit; member != nullptr; member = member->NextTeamMember) {
		if (!Alive(member) || member == leader) {
			continue;
		}
		if (Distance(member, leader) > radius * radius) {
			if (member->Destination != cell) {
				member->SetTarget(nullptr);
				member->SetDestination(cell, true);
				member->QueueMission(Mission::Move, false);
			}
		} else if (member->CurrentMission != Mission::Area_Guard) {
			member->SetArchiveTarget(cell);
			member->QueueMission(Mission::Area_Guard, false);
		}
	}
}

ScriptTypeClass * Script_Named(std::string const & name)
{
	for (int index = 0; index < ScriptTypeClass::Array.Count; ++index) {
		ScriptTypeClass * const type = ScriptTypeClass::Array.Items[index];
		if (type != nullptr && Game_stricmp(type->ID, name.c_str()) == 0) {
			return type;
		}
	}
	return nullptr;
}

// 16004,n: a random script of [AIScriptsList] n takes the team's over.
void Random_Script(TeamClass * team, int argument)
{
	team->StepCompleted = true;
	auto const found = ScriptLists.find(argument);
	if (found == ScriptLists.end() || found->second.empty()) {
		return;
	}
	int const size = static_cast<int>(found->second.size());
	ScriptTypeClass * const type = Script_Named(found->second[ScenarioClass::Instance->Random.RandomRanged(0, size - 1)]);
	if (type == nullptr) {
		return;
	}
	ScriptClass * const old = team->CurrentScript;
	if (Delta_Series() >= 4 && old != nullptr && old->Type != nullptr) {
		Teams[team].Previous.emplace_back(old->Type, old->CurrentMission);
	}
	team->CurrentScript = new ScriptClass(type); // on no line: the next step is its first
	delete old;
}

// Whether the AI's sphere will not do for a while (as gamemd's
// chronoshift steps ask): not present, or more of its recharge left than
// 1 - AIMinorSuperReadyPercent=.
bool Sphere_Will_Not_Do(SuperClass * super)
{
	if (!super->IsPresent) {
		return true;
	}
	int left = super->RechargeTimer.TimeLeft;
	if (super->RechargeTimer.StartTime != -1) {
		int const elapsed = Unsorted::CurrentFrame - super->RechargeTimer.StartTime;
		left = elapsed < left ? left - elapsed : 0;
	}
	int const recharge = super->GetRechargeTime();
	double const share = recharge != 0 ? static_cast<double>(left) / static_cast<double>(recharge) : 0.0;
	return !(share <= 1.0 - static_cast<double>(RulesClass::Instance->AIMinorSuperReadyPercent));
}

// 10104,n (Delta 4, Phobos 0.4): the team chronoshifted to
// AISafeDistance= plus n cells (at least 0) from its house's enemy's base
// centre, on the side toward the leader: the AI's chronosphere (Delta 4's
// AI_Chrono_Super) at the leader's cell, its warp at that cell, each by
// its own index; the cell becomes the team's target. While the sphere is
// not ready (or the power not full) the step waits, unless the sphere will
// not do (as 56 and 57). No enemy, sphere or warp: the step is done.
void Chronoshift_To_Base(TeamClass * team, int argument)
{
	FootClass * const leader = Leader(team);
	HouseClass * const house = leader != nullptr ? leader->Owner : nullptr;
	SuperClass * const sphere = Delta4::AI_Chrono_Super(house, 3);
	SuperClass * const warp = Delta4::AI_Chrono_Super(house, 4);
	if (house == nullptr || sphere == nullptr || warp == nullptr || house->EnemyHouseIndex < 0
		|| house->EnemyHouseIndex >= HouseClass::Array.Count) {
		team->StepCompleted = true;
		return;
	}
	if (!sphere->IsReady || house->GetPowerPercentage() < 1.0) {
		if (Sphere_Will_Not_Do(sphere)) {
			team->StepCompleted = true;
		}
		return;
	}
	HouseClass const * const enemy = HouseClass::Array.Items[house->EnemyHouseIndex];
	CellStruct base{0, 0};
	enemy->GetBaseCenter(&base);
	CellStruct const from{static_cast<short>(leader->Location.X / 256), static_cast<short>(leader->Location.Y / 256)};
	int const distance = std::max(0, RulesClass::Instance->AISafeDistance + argument);
	double const dx = static_cast<double>(from.X - base.X);
	double const dy = static_cast<double>(from.Y - base.Y);
	double const length = std::sqrt(dx * dx + dy * dy);
	CellStruct target = base;
	if (length > 0.0) {
		target.X = static_cast<short>(base.X + static_cast<int>(std::lround(dx * distance / length)));
		target.Y = static_cast<short>(base.Y + static_cast<int>(std::lround(dy * distance / length)));
	}
	house->Fire_SW(sphere->Type->ArrayIndex, from);
	house->Fire_SW(warp->Type->ArrayIndex, target);
	team->AssignMissionTarget(MapClass::Instance.GetCellAt(target));
	team->StepCompleted = true;
}

// 16005 (Delta 4, Phobos 0.4): back to the script the latest 16004
// replaced, on the line after that 16004.
void Previous_Script(TeamClass * team)
{
	team->StepCompleted = true;
	auto const found = Teams.find(team);
	if (found == Teams.end() || found->second.Previous.empty()) {
		return;
	}
	std::pair<ScriptTypeClass *, int> const back = found->second.Previous.back();
	found->second.Previous.pop_back();
	ScriptClass * const old = team->CurrentScript;
	team->CurrentScript = new ScriptClass(back.first);
	team->CurrentScript->CurrentMission = back.second; // the next step is the line after
	delete old;
}

} // namespace

bool In_Target_List(int index, char const * id)
{
	if (id == nullptr) {
		return false;
	}
	auto const found = TargetLists.find(index);
	if (found == TargetLists.end()) {
		return false;
	}
	for (std::string const & name : found->second) {
		if (Game_stricmp(name.c_str(), id) == 0) {
			return true;
		}
	}
	return false;
}

void Read_Script_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr || ini != CCINIClass::INI_Rules) {
		return;
	}
	Read_Lists(ini, "AITargetTypes", TargetLists);
	Read_Lists(ini, "AIScriptsList", ScriptLists);
}

void Read_Target_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	unsigned keys = Keys_Of(type);
	if (ini->Exists(type->ID, "InhibitorRange")) {
		keys = ini->ReadInteger(type->ID, "InhibitorRange", 0) > 0 ? keys | KeyInhibitor : keys & ~KeyInhibitor;
	}
	if (ini->Exists(type->ID, "RadarJamRadius")) {
		keys = ini->ReadInteger(type->ID, "RadarJamRadius", 0) > 0 ? keys | KeyJammer : keys & ~KeyJammer;
	}
	if (ini->Exists(type->ID, "SuperWeapons")) {
		char value[0x400];
		ini->ReadString(type->ID, "SuperWeapons", "", value, sizeof(value));
		keys = !Names(value).empty() ? keys | KeySupers : keys & ~KeySupers;
	}
	if (keys != 0) {
		TypeKeys[type] = keys;
	} else {
		TypeKeys.erase(type);
	}
}

bool Script_Step(TeamClass * team, ScriptActionNode const & node, bool firstPass)
{
	if (!In_Series() || team == nullptr) {
		return false;
	}
	if (node.Action >= 18000 && node.Action <= 18071) {
		return Variable_Script(team, node);
	}
	Pick pick;
	if (Decode(node.Action, &pick)) {
		Target_Action(team, node, firstPass, pick);
		return true;
	}
	switch (node.Action) {
	case 10102:
		Regroup(team, node, firstPass);
		return true;
	case 12000:
		Teams[team].WaitRetries = node.Argument < 0 ? 0 : node.Argument;
		team->StepCompleted = true;
		return true;
	case 12001:
		Teams[team].CloseEnough = node.Argument < 0 ? -1 : node.Argument * 256; // cells
		team->StepCompleted = true;
		return true;
	case 12002:
		Teams[team].EndMode = node.Argument >= 0 && node.Argument <= 2 ? node.Argument : 0;
		team->StepCompleted = true;
		return true;
	case 14000:
		Teams[team].Reward = node.Argument > 0 ? node.Argument : 0;
		team->StepCompleted = true;
		return true;
	case 14001:
	case 14002:
		if (firstPass && node.Argument > 0) {
			Weigh(team, node.Action == 14001 ? node.Argument : -node.Argument);
		}
		team->StepCompleted = true;
		return true;
	case 14003:
		team->AchievedGreatSuccess = false;
		team->StepCompleted = true;
		return true;
	case 16000:
	case 16001: {
		TeamState & state = Teams[team];
		state.JumpMode = node.Action == 16000 ? 1 : 2;
		state.JumpFrames = (node.Argument > 0 ? node.Argument : 0) * Second;
		state.JumpStart = Unsorted::CurrentFrame;
		team->StepCompleted = true;
		return true;
	}
	case 16002:
		if (Teams.count(team) != 0) {
			Teams[team].JumpMode = 0;
		}
		team->StepCompleted = true;
		return true;
	case 16003:
		if (node.Argument > 0 && ScenarioClass::Instance->Random.RandomRanged(1, 100) <= node.Argument
			&& team->CurrentScript != nullptr) {
			++team->CurrentScript->CurrentMission; // the next line is passed over
		}
		team->StepCompleted = true;
		return true;
	case 16004:
		Random_Script(team, node.Argument);
		return true;
	case 16005:
		if (Delta_Series() < 4) {
			return false;
		}
		Previous_Script(team);
		return true;
	case 10104:
		if (Delta_Series() < 4) {
			return false;
		}
		Chronoshift_To_Base(team, node.Argument);
		return true;
	default:
		return false;
	}
}

void Team_Jumps(TeamClass * team)
{
	if (Teams.empty() || team == nullptr || team->StepCompleted) {
		return;
	}
	auto const found = Teams.find(team);
	if (found == Teams.end() || found->second.JumpMode == 0) {
		return;
	}
	TeamState & state = found->second;
	if (Unsorted::CurrentFrame - state.JumpStart < state.JumpFrames) {
		return;
	}
	state.JumpStart = Unsorted::CurrentFrame; // again and again, until 16002
	if (state.JumpMode == 1 && team->CurrentScript != nullptr) {
		--team->CurrentScript->CurrentMission; // the same line once more
	}
	state.Line = -1; // an attack or move starts over
	team->StepCompleted = true;
}

void Note_Kill(ObjectClass const * victim, ObjectClass const * attacker)
{
	if (Teams.empty() || attacker == nullptr
		|| (attacker->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
		return;
	}
	TeamClass const * const team = static_cast<FootClass const *>(attacker)->Team;
	if (team == nullptr || team->QueuedFocus != victim) {
		return;
	}
	auto const found = Teams.find(team);
	if (found != Teams.end()) {
		found->second.Killed = true;
	}
}

void Team_Gone(TeamClass const * team)
{
	if (!Teams.empty()) {
		Teams.erase(team);
	}
}

int Team_States()
{
	return static_cast<int>(Teams.size());
}

void Reset_Scripts()
{
	TargetLists.clear();
	ScriptLists.clear();
	TypeKeys.clear();
	Teams.clear();
}

} // namespace Delta3
} // namespace Library
