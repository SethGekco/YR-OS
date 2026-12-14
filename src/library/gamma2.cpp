#include "library/gamma2.h"

#include "aircraft/aircraftclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/gamma2campaign.h"
#include "library/gamma2cursor.h"
#include "library/gamma2dropdown.h"
#include "library/gamma2menu.h"
#include "library/gamma2uicolors.h"
#include "library/gamma6cursor.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "saveload/classids.h"
#include "scenario/scenarioclass.h"
#include "spawn/slavemanagerclass.h"
#include "team/teamtypeclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

// Not game functions: library Gamma 2, Ares 0.2 to 0.2p2; gamma2.h.

namespace Library {
namespace Gamma2 {

namespace {

// The interval of gamemd's own animated superweapon cursors (the nuke's,
// 53, and the lightning storm's, 50).
int const CursorInterval = 4;

DisplayClass::MouseCursor Animated[5];
bool AnimatedMade = false;

} // namespace

bool In_Series()
{
	return Gamma_Series() >= 2;
}

DisplayClass::MouseCursor const * Cursor_Data(int cursor)
{
	if (!In_Series()) {
		return nullptr;
	}
	if (DisplayClass::MouseCursor const * const engineer = Engineer_Cursor_Data(cursor)) {
		return engineer;
	}
	// Gamma 6 (0.8): Toggle Power's cursors.
	if (DisplayClass::MouseCursor const * const toggle = Gamma6::Toggle_Cursor_Data(cursor)) {
		return toggle;
	}
	// Gamma 12 (Ares 3.0, "Animated Cursors"): Detonate and IvanBomb too.
	int const cursors[5] = {47, 57, 58, 51, 38}; // paradrop, Iron Curtain, Chronosphere, Detonate, IvanBomb
	int const animated = Gamma_Series() >= 12 ? 5 : 3;
	if (!AnimatedMade) {
		for (int i = 0; i < 5; ++i) {
			Animated[i] = DisplayClass::Cursors[cursors[i]];
			Animated[i].Interval = CursorInterval;
		}
		AnimatedMade = true;
	}
	for (int i = 0; i < animated; ++i) {
		if (cursor == cursors[i]) {
			return &Animated[i];
		}
	}
	return nullptr;
}

bool Jumpjet_Sinks(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr || type->SpeedType != 3) {
		return false;
	}
	return type->JumpJet || Platform_SameId(type->Locomotor, ClassIds::JumpjetLocomotion);
}

int Elite_Attack_Voice(int elite, int rookie)
{
	return In_Series() && elite == -1 ? rookie : elite;
}

void Free_Building(TechnoClass * unit)
{
	if (In_Series() && unit != nullptr && unit->WhatAmI() == AbstractType::Building) {
		unit->QueueMission(Mission::Guard, false);
	}
}

int Hijacker_Refund(TechnoClass const * unit)
{
	if (!In_Series() || unit == nullptr) {
		return 0;
	}
	int const index = unit->HijackerInfantryType;
	if (index < 0 || index >= InfantryTypeClass::Array.Count || InfantryTypeClass::Array.Items[index] == nullptr) {
		return 0;
	}
	return InfantryTypeClass::Array.Items[index]->GetRefund(unit->Owner, false);
}

void Drop_Off_Bridge(ObjectClass * object)
{
	if (In_Series() && object != nullptr && object->WhatAmI() == AbstractType::Unit) {
		object->OnBridge = false;
	}
}

void Slaves_Follow(TechnoClass * master, HouseClass * house)
{
	if (!In_Series() || master == nullptr || house == nullptr || master->SlaveManager == nullptr) {
		return;
	}
	DynamicVectorClass<SlaveControl *> & nodes = master->SlaveManager->SlaveNodes;
	for (int i = 0; i < nodes.Count; ++i) {
		InfantryClass * const slave = nodes.Items[i] != nullptr ? nodes.Items[i]->Slave : nullptr;
		if (slave != nullptr && slave->Owner != house) {
			slave->SetOwningHouse(house, true);
		}
	}
}

int Anim_List_Index(int index)
{
	return In_Series() && index < 0 ? 0 : index;
}

bool No_Team_House(TeamTypeClass const * type)
{
	return In_Series() && type != nullptr && type->GetHouse() == nullptr;
}

bool Target_Gone(AircraftClass const * aircraft)
{
	return In_Series() && aircraft != nullptr && aircraft->Target == nullptr;
}

int Wall_Scheme(int owner, int current)
{
	if (!In_Series() || owner < 0 || owner >= HouseClass::ArrayCount || HouseClass::ArrayItems[owner] == nullptr) {
		return current;
	}
	return HouseClass::ArrayItems[owner]->ColorSchemeIndex;
}

bool Airstrike_Without_Paradrop(int count)
{
	return In_Series() && count <= 0;
}

void Collapse_Cliff(CellClass * cell, int damage)
{
	if (!In_Series() || cell == nullptr || damage <= 0 || !cell->Tile_Is_DestroyableCliff()) {
		return;
	}
	if (ScenarioClass::Instance->Random.RandomRanged(0, 99) < RulesClass::Instance->CollapseChance) {
		MapClass::Instance.DestroyCliff(cell);
	}
}

bool Turret_Disguised(UnitClass const * unit)
{
	if (!In_Series() || unit == nullptr || unit->IsClearlyVisibleTo(HouseClass::CurrentPlayer)) {
		return false;
	}
	ObjectTypeClass const * const disguise = unit->GetDisguise(true);
	return disguise != nullptr && disguise != unit->Type;
}

bool Cloakable_Any()
{
	return In_Series();
}

char Theater_First_Letter(char first)
{
	return In_Series() && first >= 'a' && first <= 'z' ? 'g' : first;
}

void Reset()
{
	Reset_Warheads();
	Reset_Types();
	Reset_Build_Limits();
	Reset_Debug_Keys();
	Reset_Art();
	Reset_Buildings();
	Reset_Engineer();
	Reset_Thieves();
	Reset_Prisms();
	Reset_Experience();
	Reset_List_Index();
	Reset_Factories();
	Reset_Carryalls();
	Reset_Abductors();
	Reset_Reverse();
	Reset_Cameos();
	Reset_Super_Keys();
	Reset_Super_AI();
	Reset_Super_Cost();
	Reset_Super_Light();
	Reset_Super_Kinds();
	Reset_Menu();
	Reset_Ui_Colors();
	Reset_Drop_Down();
	Reset_Campaign_Buttons();
}

} // namespace Gamma2
} // namespace Library
