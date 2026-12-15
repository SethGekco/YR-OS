// Delta 3 (Phobos 0.3): fixes for the AI, the map and the interface.
// [General] EWGates=/NSGates= gates link walls as the four stock gates do;
// AITriggerTypes count building upgrades; [AudioVisual]
// RadialIndicatorVisibility= shows a building's radial indicator to
// observers and to the houses it lists; IronCurtain.KeptOnDeploy= keeps the
// Iron Curtain through DeploysInto/UndeploysInto; the script action Deploy
// finds room for a DeploysInto vehicle. Clean room: modelled on
// the 0.3 documentation and release notes only.
#include "library/delta3.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta4.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cctype>
#include <cstring>
#include <unordered_map>

namespace Library {
namespace Delta3 {

namespace {

enum { SeesOwner = 1, SeesAllies = 2, SeesEnemies = 4 };

// [AudioVisual] RadialIndicatorVisibility=: the houses besides the owner
// (and an observer) that see a building's radial indicator.
int radialHouses = SeesOwner | SeesAllies;
// [CombatDamage] IronCurtain.KeptOnDeploy= and the types' own.
bool curtainKept = true;
std::unordered_map<TechnoTypeClass const *, bool> curtainKeptTypes;

bool Same(char const * a, char const * b)
{
	for (; *a != '\0' && *b != '\0'; ++a, ++b) {
		if (std::tolower(static_cast<unsigned char>(*a)) != std::tolower(static_cast<unsigned char>(*b))) {
			return false;
		}
	}
	return *a == *b;
}

// An Affected House list (none, owner/self, allies/ally, team,
// enemies/enemy, all); -1 when a word is none of these.
int House_List(char * value)
{
	int mask = 0;
	for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
		while (*word == ' ' || *word == '\t') {
			++word;
		}
		char * end = word + std::strlen(word);
		while (end > word && (end[-1] == ' ' || end[-1] == '\t')) {
			*--end = '\0';
		}
		if (Same(word, "none")) {
		} else if (Same(word, "owner") || Same(word, "self")) {
			mask |= SeesOwner;
		} else if (Same(word, "allies") || Same(word, "ally")) {
			mask |= SeesAllies;
		} else if (Same(word, "team")) {
			mask |= SeesOwner | SeesAllies;
		} else if (Same(word, "enemies") || Same(word, "enemy")) {
			mask |= SeesEnemies;
		} else if (Same(word, "all")) {
			mask |= SeesOwner | SeesAllies | SeesEnemies;
		} else {
			return -1;
		}
	}
	return mask;
}

bool Listed(TypeList<BuildingTypeClass *> const & list, BuildingTypeClass const * type)
{
	for (int i = 0; i < list.Count; ++i) {
		if (list.Items[i] == type) {
			return true;
		}
	}
	return false;
}

void Update_Walls_At(CellStruct const & cell)
{
	CellClass * const there = MapClass::Instance.GetCellAt(cell);
	if (there != nullptr) {
		there->UpdateWallConnections(false);
	}
}

} // namespace

void Read_AI_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	char value[0x100];
	if (ini->ReadString("AudioVisual", "RadialIndicatorVisibility", "", value, sizeof value) > 0) {
		int const mask = House_List(value);
		if (mask != -1) {
			radialHouses = mask;
		}
	}
	curtainKept = ini->ReadBool("CombatDamage", "IronCurtain.KeptOnDeploy", curtainKept);
}

void Read_Curtain_Type(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "IronCurtain.KeptOnDeploy")) {
		return;
	}
	auto const found = curtainKeptTypes.find(type);
	bool const before = found != curtainKeptTypes.end() ? found->second : curtainKept;
	curtainKeptTypes[type] = ini->ReadBool(type->ID, "IronCurtain.KeptOnDeploy", before);
}

// Which way an EWGates= (1, joining walls east and west, as the first
// stock gates) or NSGates= (2, north and south, as the second) gate runs;
// 0 for any other building and for the four stock gates, which keep their
// own walls.
int Gate_Axis(BuildingTypeClass const * type)
{
	RulesClass const * const rules = RulesClass::Instance;
	if (!In_Series() || type == nullptr || rules == nullptr || type == rules->GDIGateOne || type == rules->GDIGateTwo
		|| type == rules->NodGateOne || type == rules->NodGateTwo) {
		return 0;
	}
	if (Listed(rules->EWGates, type)) {
		return 1;
	}
	if (Listed(rules->NSGates, type)) {
		return 2;
	}
	return 0;
}

// A living EWGates=/NSGates= gate in the cell joins any wall overlay coming
// from across it (`facing` 2 or 6 for the first kind, 0 or 4 for the
// second).
bool Gate_Links_Wall(CellClass const * cell, int overlay, int facing)
{
	if (!In_Series() || cell == nullptr || overlay < 0 || overlay >= OverlayTypeClass::Array.Count
		|| OverlayTypeClass::Array.Items[overlay] == nullptr || !OverlayTypeClass::Array.Items[overlay]->Wall) {
		return false;
	}
	for (ObjectClass * object = cell->FirstObject; object != nullptr; object = object->NextObject) {
		if (object->WhatAmI() != AbstractType::Building || object->Health <= 0) {
			continue;
		}
		int const axis = Gate_Axis(static_cast<BuildingTypeClass const *>(object->GetType()));
		if ((axis == 1 && (facing == 2 || facing == 6)) || (axis == 2 && (facing == 0 || facing == 4))) {
			return true;
		}
	}
	return false;
}

// The walls at both ends of such a gate redraw their joins (the gate placed
// or gone): one cell before it and one past its foundation.
void Gate_Walls(BuildingTypeClass const * type, CellStruct const & here)
{
	int const axis = Gate_Axis(type);
	if (axis == 1) {
		Update_Walls_At(CellStruct{static_cast<short>(here.X - 1), here.Y});
		Update_Walls_At(CellStruct{static_cast<short>(here.X + type->GetFoundationWidth()), here.Y});
	} else if (axis == 2) {
		Update_Walls_At(CellStruct{here.X, static_cast<short>(here.Y - 1)});
		Update_Walls_At(CellStruct{here.X, static_cast<short>(here.Y + type->GetFoundationHeight(false))});
	}
}

// An AITriggerType condition on a building upgrade (PowersUpBuilding=)
// counts the upgrades on the house's living buildings too (`stock`, the
// house's own count, never has them: an upgrade leaves the map once it
// joins its building).
int Building_Count(HouseClass const * house, TechnoTypeClass const * object, int stock)
{
	if (!In_Series() || house == nullptr || object == nullptr || object->WhatAmI() != AbstractType::BuildingType) {
		return stock;
	}
	BuildingTypeClass const * const type = static_cast<BuildingTypeClass const *>(object);
	if (type->PowersUpBuilding[0] == '\0') {
		return stock;
	}
	int count = stock;
	for (int i = 0; i < house->Buildings.Count; ++i) {
		BuildingClass const * const building = house->Buildings.Items[i];
		if (building == nullptr || !building->IsAlive) {
			continue;
		}
		for (BuildingTypeClass const * const upgrade : building->Upgrades) {
			if (upgrade == type) {
				++count;
			}
		}
	}
	return count;
}

// Who sees a building's radial indicator: its owner's player as in the
// executable; with Delta 3 also an observer and the houses
// RadialIndicatorVisibility= lists (allies by default).
bool Radial_Visible(BuildingClass const * building)
{
	if (building == nullptr || building->Owner == nullptr) {
		return false;
	}
	HouseClass const * const owner = building->Owner;
	if (owner->IsControlledByCurrentPlayer()) {
		return true;
	}
	HouseClass const * const player = HouseClass::CurrentPlayer;
	if (!In_Series() || player == nullptr) {
		return false;
	}
	if (player == HouseClass::Observer) {
		return true;
	}
	bool const allied = owner->IsAlliedWith(player);
	return ((radialHouses & SeesAllies) != 0 && allied) || ((radialHouses & SeesEnemies) != 0 && !allied);
}

// The Iron Curtain (or force shield) goes over to what the techno deploys
// or undeploys into, unless IronCurtain.KeptOnDeploy= says no; with Ares'
// IronCurtain.Modifier= (Gamma 2) the time left is scaled by the new type's
// over the old one's.
void Keep_Iron_Curtain(TechnoClass const * from, TechnoClass * to)
{
	if (!In_Series() || from == nullptr || to == nullptr || !from->IsIronCurtained()) {
		return;
	}
	TechnoTypeClass const * const type = from->GetTechnoType();
	auto const found = curtainKeptTypes.find(type);
	bool kept = found != curtainKeptTypes.end() ? found->second : curtainKept;
	// Delta 4 (Phobos 0.4): a force shield by ForceShield.KeptOnDeploy=.
	if (from->ForceShielded != 0 && Delta4::In_Series()) {
		kept = Delta4::Force_Shield_Kept(type);
	}
	if (!kept) {
		return;
	}
	int left = from->IronCurtainTimer.GetTimeLeft();
	double const before = Gamma2::Curtain_Modifier(type);
	double const after = Gamma2::Curtain_Modifier(to->GetTechnoType());
	if (before != after && before > 0.0) {
		left = FPU::Ftol(FPU::Chop_Divide(FPU::Chop_Multiply(static_cast<double>(left), after), before));
	}
	if (left <= 0) {
		return;
	}
	to->IronCurtainTimer.StartTime = Unsorted::CurrentFrame;
	to->IronCurtainTimer.TimeLeft = left;
	to->IronTintStage = from->IronTintStage;
	to->ForceShielded = from->ForceShielded;
}

// The AI script action Deploy with a DeploysInto vehicle that has no room
// where it stands looks for some nearby (0.3), as a deploy order does
// (UnitClass::GotoClearSpot): room with the building centred on it, it
// unpacks; else it heads for the spot found. One on its way is left be.
void Deploy_Elsewhere(UnitClass * unit)
{
	if (!In_Series() || unit == nullptr || unit->Type == nullptr || unit->Type->DeploysInto == nullptr) {
		return;
	}
	if (unit->Destination != nullptr && unit->GetCurrentMission() == Mission::Move) {
		return;
	}
	if (unit->GotoClearSpot()) {
		unit->SetDestination(nullptr, true);
		unit->SetTarget(nullptr);
		unit->QueueMission(Mission::Unload, false);
	} else if (unit->Destination != nullptr) {
		unit->QueueMission(Mission::Move, false);
	}
}

void Reset_AI()
{
	radialHouses = SeesOwner | SeesAllies;
	curtainKept = true;
	curtainKeptTypes.clear();
}

} // namespace Delta3
} // namespace Library
