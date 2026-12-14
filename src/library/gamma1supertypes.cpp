#include "library/gamma1.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/delta2.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma3.h"
#include "library/gamma4.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "map/cellspread.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "text/stricmp.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 1's "Type=SpyPlane" keys
// (SpyPlane.Type=, SpyPlane.Mission=) and its new superweapon types
// "Type=SonarPulse" (SonarPulse.Range=, SonarPulse.Delay=),
// "Type=GenericWarhead" (GenericWarhead.Warhead=, GenericWarhead.Damage=)
// and "Type=UnitDelivery" (SW.Deliver=, SW.DeliverBuildups=); gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

// Gamma 6 (0.7): DropPod (gamma6droppod.cpp), HunterSeeker
// (gamma6hunter.cpp); (0.8) EMPulse (gamma6empulse.cpp).
enum class NewKind { None, SonarPulse, GenericWarhead, UnitDelivery, DropPod, HunterSeeker, EMPulse };

struct TypeKeys
{
	NewKind Kind = NewKind::None;
	std::string SpyType = "SPYP";                  // SpyPlane.Type=
	Mission SpyMission = Mission::SpyplaneApproach; // SpyPlane.Mission=
	int SonarRange = 0;                            // SonarPulse.Range= (cells)
	int SonarDelay = -1;                           // SonarPulse.Delay= (frames; -1: none given)
	WarheadTypeClass * Warhead = nullptr;          // GenericWarhead.Warhead=
	int Damage = 0;                                // GenericWarhead.Damage=
	std::vector<TechnoTypeClass *> Deliver;        // SW.Deliver=
	bool DeliverBuildups = false;                  // SW.DeliverBuildups=
	int DeliverOwner = 0;                          // Gamma 6 (0.8) Deliver.Owner=: Delivery_Owner's kind
};
std::unordered_map<std::string, TypeKeys> Types; // by the weapon's ID, upper case

// A delivery waiting for its frame.
struct Delivery
{
	HouseClass * House;
	std::string Weapon; // its ID, upper case
	CellStruct Cell;
	int Frame;
};
std::vector<Delivery> Deliveries;

// The technos a sonar pulse holds uncloaked (by UniqueID, which no other
// object of the scenario has), until the frame.
std::unordered_map<int, int> Held;

// "The actual delivery of the units happens all at once, on the 20th frame
// after firing the super weapon."
int const Delivery_Delay = 20;
// "The search will skip an item if it has not been placed after testing
// 100 cells."
int const Delivery_Cells = 100;

std::string Upper(char const * text)
{
	std::string out = text != nullptr ? text : "";
	for (char & c : out) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return out;
}

TypeKeys const * Keys_Of(SuperWeaponTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return nullptr;
	}
	auto const found = Types.find(Upper(type->ID));
	return found != Types.end() ? &found->second : nullptr;
}

char * Trim(char * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	char * end = text + std::strlen(text);
	while (end > text && (end[-1] == ' ' || end[-1] == '\t')) {
		*--end = '\0';
	}
	return text;
}

bool Is_Techno_Type(ObjectTypeClass const * type)
{
	if (type == nullptr) {
		return false;
	}
	AbstractType const kind = type->WhatAmI();
	return kind == AbstractType::InfantryType || kind == AbstractType::UnitType || kind == AbstractType::AircraftType
		|| kind == AbstractType::BuildingType;
}

CellStruct Cell_Of(TechnoClass * techno)
{
	CellStruct buffer;
	return *techno->GetMapCoords(&buffer);
}

void Sonar_Pulse(SuperClass const * super, TypeKeys const & keys, CellStruct const & centre)
{
	int const square = keys.SonarRange * keys.SonarRange;
	// Gamma 2 (0.2): SW.Range= (10 cells; negative: the whole map),
	// SW.AffectsHouse= (enemies), SW.AffectsTarget= (water) and a delay
	// of 60 frames when none is given.
	bool const series2 = Gamma_Series() >= 2;
	int const delay = series2 && keys.SonarDelay < 0 ? 60 : keys.SonarDelay;
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		if (techno == nullptr || !techno->IsAlive || techno->InLimbo) {
			continue;
		}
		CellStruct const at = Cell_Of(techno);
		bool const water = MapClass::Instance.GetCellAt(at)->Land == LandType::Water;
		if (series2) {
			if (!Gamma2::In_Range(super->Type, centre, at, 10.0)
				|| !Gamma2::Affects(super->Type, super->Owner, techno, water, Gamma2::Affects_Enemies, Gamma2::Target_Water)) {
				continue;
			}
		} else {
			int const dx = at.X - centre.X;
			int const dy = at.Y - centre.Y;
			if (dx * dx + dy * dy > square || !water) {
				continue;
			}
		}
		if (techno->CloakState == 1 || techno->CloakState == 2) { // cloaking, cloaked
			techno->Uncloak(false);
		}
		if (delay > 0) {
			Held[techno->UniqueID] = Unsorted::CurrentFrame + delay;
		}
	}
}

void Generic_Warhead(SuperClass * super, TypeKeys const & keys, CellStruct const & cell)
{
	if (keys.Warhead == nullptr) {
		return;
	}
	CoordStruct where{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
	where.Z = MapClass::Instance.GetZPos(where);
	// The firing building is the source ("DamageSelf=yes ... if you want
	// the warhead to be capable of damaging the firing building").
	BuildingClass * source = nullptr;
	int const index = super->Type->ArrayIndex;
	for (int i = 0; i < super->Owner->Buildings.Count && source == nullptr; ++i) {
		BuildingClass * const building = super->Owner->Buildings.Items[i];
		if (building != nullptr && (building->Type->SuperWeapon == index || building->Type->SuperWeapon2 == index)) {
			source = building;
		}
	}
	MapClass::DamageArea(where, keys.Damage, source, keys.Warhead, true, super->Owner);
	// Delta 2 (Phobos 0.2): the new warhead keys go off too.
	Delta2::Generic_Warhead_Detonated(keys.Warhead, where, source, cell);
	LandType const land = MapClass::Instance.GetCellAt(cell)->Land;
	if (AnimTypeClass * const anim = MapClass::SelectDamageAnimation(keys.Damage, keys.Warhead, land, where)) {
		new AnimClass(anim, where, 0, 1, 0x600, 0, false);
	}
}

// One type placed on the first cell around `target` it may stand on.
void Deliver_One(HouseClass * house, TechnoTypeClass * type, CellStruct const & target, bool buildup)
{
	bool const building = type->WhatAmI() == AbstractType::BuildingType;
	bool const infantry = type->WhatAmI() == AbstractType::InfantryType;
	ObjectClass * made = nullptr;
	// Gamma 6 (0.8): "placed more random": each ring's cells in an order
	// the scenario's generator draws.
	int order[Delivery_Cells];
	for (int i = 0; i < Delivery_Cells; ++i) {
		order[i] = i;
	}
	if (Gamma_Series() >= 6 && ScenarioClass::Instance != nullptr) {
		Delivery_Order(order, Delivery_Cells, ScenarioClass::Instance->Random);
	}
	for (int n = 0; n < Delivery_Cells; ++n) {
		int const i = order[n];
		CellStruct at{static_cast<short>(target.X + Unsorted::CellSpreadTable[i].X),
			static_cast<short>(target.Y + Unsorted::CellSpreadTable[i].Y)};
		CellClass * const cell = MapClass::Instance.GetCellAt(at);
		if (cell == nullptr || cell == &MapClass::InvalidCell) {
			continue;
		}
		if (building) {
			if (!static_cast<BuildingTypeClass *>(type)->CanPlaceHere(&at, house)) {
				continue;
			}
		} else if (!cell->IsClearToMove(type->SpeedType, infantry, false, -1,
					   static_cast<MovementZone>(type->MovementZone), -1, false)) {
			continue;
		}
		// Gamma 9 (0.D): "units may be placed on ore"; before it, not.
		if (!building && !Gamma9::In_Series() && cell->GetContainedTiberiumIndex() != -1) {
			continue;
		}
		if (made == nullptr) {
			made = type->CreateObject(house);
			if (made == nullptr) {
				return;
			}
		}
		CoordStruct where{at.X * 256 + 128, at.Y * 256 + 128, 0};
		if (!building) {
			where.Z = MapClass::Instance.GetZPos(where);
		}
		if (made->Unlimbo(where, DirType::North)) {
			// A building placed in a running game builds up (EnterIdleMode
			// with `initial`); without SW.DeliverBuildups it goes straight
			// to its idle state and guards.
			if (building && !buildup) {
				static_cast<TechnoClass *>(made)->EnterIdleMode(false, false);
			}
			if (building) {
				Gamma12::Delivered(made);
			}
			if (!building && Gamma_Series() >= 6) {
				// Gamma 6 (0.8): a computer's units hunt, a human's guard.
				TechnoClass * const techno = static_cast<TechnoClass *>(made);
				// Gamma 9 (0.D): a human's area-guard.
				Mission const guard = Gamma9::In_Series() ? Mission::Area_Guard : Mission::Guard;
				techno->QueueMission(house->IsControlledByHuman() ? guard : Mission::Hunt, false);
				techno->NextMission();
			}
			return;
		}
	}
	delete made; // never placed: still in limbo
}

} // namespace

void Read_Super_Weapon_Kinds(SuperWeaponTypeClass * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	TypeKeys & keys = Types[Upper(section)];
	char value[0x200];
	if (ini->ReadString(section, "Type", "", value, sizeof value) != 0) {
		keys.Kind = Game_stricmp(value, "SonarPulse") == 0 ? NewKind::SonarPulse
			: Game_stricmp(value, "GenericWarhead") == 0 ? NewKind::GenericWarhead
			: Game_stricmp(value, "UnitDelivery") == 0 ? NewKind::UnitDelivery
			: Gamma_Series() >= 6 && Game_stricmp(value, "DropPod") == 0 ? NewKind::DropPod
			: Gamma_Series() >= 6 && Game_stricmp(value, "HunterSeeker") == 0 ? NewKind::HunterSeeker
			: Gamma_Series() >= 6 && Game_stricmp(value, "EMPulse") == 0 ? NewKind::EMPulse
			: NewKind::None;
	}
	if (keys.Kind != NewKind::None) {
		type->Type = -1; // no kind of gamemd's
	}
	if (ini->ReadString(section, "SpyPlane.Type", "", value, sizeof value) != 0) {
		keys.SpyType = Trim(value);
	}
	if (ini->ReadString(section, "SpyPlane.Mission", "", value, sizeof value) != 0) {
		char * const name = Trim(value);
		int mission = MissionControlClass::FindIndex(name);
		if (mission == -1) {
			// SpyPlane_Approach for gamemd's "Spyplane Approach".
			for (char * c = name; *c != '\0'; ++c) {
				if (*c == '_') {
					*c = ' ';
				}
			}
			mission = MissionControlClass::FindIndex(name);
		}
		if (mission != -1) {
			keys.SpyMission = static_cast<Mission>(mission);
		}
	}
	if (Gamma_Series() < 2) { // Gamma 2 (0.2): SW.Range= (gamma2supers.cpp)
		keys.SonarRange = ini->ReadInteger(section, "SonarPulse.Range", keys.SonarRange);
	}
	keys.SonarDelay = ini->ReadInteger(section, "SonarPulse.Delay", keys.SonarDelay);
	// Gamma 2 (0.2): named SW.Warhead, SW.Damage, Deliver.Types and
	// Deliver.Buildups.
	bool const renamed = Gamma_Series() >= 2;
	if (ini->ReadString(section, renamed ? "SW.Warhead" : "GenericWarhead.Warhead", "", value, sizeof value) != 0) {
		keys.Warhead = WarheadTypeClass::FindOrAllocate(Trim(value));
	}
	keys.Damage = ini->ReadInteger(section, renamed ? "SW.Damage" : "GenericWarhead.Damage", keys.Damage);
	if (ini->ReadString(section, renamed ? "Deliver.Types" : "SW.Deliver", "", value, sizeof value) != 0) {
		keys.Deliver.clear();
		for (char * piece = std::strtok(value, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
			ObjectTypeClass * const found = ObjectTypeClass::Find(Trim(piece));
			if (Is_Techno_Type(found)) {
				keys.Deliver.push_back(static_cast<TechnoTypeClass *>(found));
			}
		}
	}
	keys.DeliverBuildups = ini->ReadBool(section, renamed ? "Deliver.Buildups" : "SW.DeliverBuildups", keys.DeliverBuildups);
	// Gamma 6 (0.8): Deliver.Owner= (invoker, neutral, special, civilian).
	if (Gamma_Series() >= 6 && ini->ReadString(section, "Deliver.Owner", "", value, sizeof value) != 0) {
		char const * const owner = Trim(value);
		keys.DeliverOwner = Game_stricmp(owner, "neutral") == 0 ? 1
			: Game_stricmp(owner, "special") == 0 ? 2
			: Game_stricmp(owner, "civilian") == 0 ? 3
			: 0;
	}
}

int Deliver_Owner_Kind(SuperWeaponTypeClass const * type)
{
	TypeKeys const * const keys = Keys_Of(type);
	return keys != nullptr && Gamma_Series() >= 6 ? keys->DeliverOwner : 0;
}

void Delivery_Order(int * order, int count, Randomizer & random)
{
	for (int i = 0; i < count; ++i) {
		order[i] = i;
	}
	// Ring by ring (the spread table's), each ring's cells drawn in turn.
	int start = 0;
	for (int ring = 0; ring < 12 && start < count; ++ring) {
		int end = CellSpread::NumCells[ring];
		if (end > count) {
			end = count;
		}
		for (int i = start; i < end - 1; ++i) {
			int const pick = random.RandomRanged(i, end - 1);
			int const kept = order[i];
			order[i] = order[pick];
			order[pick] = kept;
		}
		start = end;
	}
}

int Spy_Plane_Type(SuperWeaponTypeClass const * type)
{
	TypeKeys const * const keys = Keys_Of(type);
	return AircraftTypeClass::FindIndex(keys != nullptr ? keys->SpyType.c_str() : "SPYP");
}

Mission Spy_Plane_Mission(SuperWeaponTypeClass const * type)
{
	TypeKeys const * const keys = Keys_Of(type);
	return keys != nullptr ? keys->SpyMission : Mission::SpyplaneApproach;
}

bool Is_New_Type(SuperWeaponTypeClass const * type)
{
	TypeKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->Kind != NewKind::None;
}

bool Whole_Map_Sonar(SuperWeaponTypeClass const * type)
{
	TypeKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->Kind == NewKind::SonarPulse && Gamma_Series() >= 2
		&& Gamma2::Range_Radius(type, 10.0) < 0.0;
}

int New_Kind(SuperWeaponTypeClass const * type)
{
	TypeKeys const * const keys = Keys_Of(type);
	return keys != nullptr ? static_cast<int>(keys->Kind) : 0;
}

void Sonar_Action(SuperWeaponTypeClass * type)
{
	if (Whole_Map_Sonar(type)) {
		type->Action = 0; // fired from the cameo
	}
}

bool Cannot_Aim(SuperWeaponTypeClass const * type, CellStruct const & cell)
{
	if (Whole_Map_Sonar(type)) {
		return false;
	}
	TypeKeys const * const keys = Keys_Of(type);
	// "it can only be fired into water cells"; Gamma 7 (Ares 0.9): the
	// default of SW.RequiresTarget=.
	return keys != nullptr && keys->Kind == NewKind::SonarPulse && Gamma7::Sonar_Water_Only(type)
		&& MapClass::Instance.GetCellAt(cell)->Land != LandType::Water;
}

void Launch_New_Type(SuperClass * super, CellStruct const & cell)
{
	TypeKeys const * const keys = super != nullptr ? Keys_Of(super->Type) : nullptr;
	if (keys == nullptr) {
		return;
	}
	switch (keys->Kind) {
	case NewKind::SonarPulse:
		if (!Cannot_Aim(super->Type, cell)) {
			Sonar_Pulse(super, *keys, cell);
		}
		break;
	case NewKind::GenericWarhead:
		Generic_Warhead(super, *keys, cell);
		break;
	case NewKind::UnitDelivery:
		// Gamma 3 (0.3): SW.Deferment= frames, 20 when not given.
		Deliveries.push_back(Delivery{super->Owner, Upper(super->Type->ID), cell,
			Unsorted::CurrentFrame + Gamma3::Delivery_Frames(super->Type, Delivery_Delay)});
		break;
	case NewKind::DropPod:
		Gamma6::Launch_Drop_Pod(super, cell);
		break;
	case NewKind::HunterSeeker:
		Gamma6::Launch_Hunter_Seeker(super, cell);
		break;
	case NewKind::EMPulse:
		Gamma6::Launch_Pulse(super, cell);
		break;
	case NewKind::None:
		break;
	}
}

void Super_Types_Update(HouseClass * house)
{
	if (!Held.empty()) {
		for (auto it = Held.begin(); it != Held.end();) {
			it = Unsorted::CurrentFrame >= it->second ? Held.erase(it) : std::next(it);
		}
	}
	for (std::size_t i = 0; i < Deliveries.size();) {
		Delivery const due = Deliveries[i];
		if (due.House != house || Unsorted::CurrentFrame < due.Frame) {
			++i;
			continue;
		}
		Deliveries.erase(Deliveries.begin() + static_cast<std::ptrdiff_t>(i));
		auto const found = Types.find(due.Weapon);
		if (found == Types.end() || !In_Series()) {
			continue;
		}
		// Gamma 6 (0.8): Deliver.Owner=.
		HouseClass * const owner = Delivery_Owner(found->second.DeliverOwner, house);
		// Gamma 12 (Ares 3.0): Deliver.BaseNormal=.
		Gamma12::Delivery_Begins(due.Weapon.c_str());
		for (TechnoTypeClass * type : found->second.Deliver) {
			// Gamma 9 (0.D): buildups always.
			Deliver_One(owner, type, due.Cell, found->second.DeliverBuildups || Gamma9::In_Series());
		}
		Gamma12::Delivery_Ends();
		// Gamma 4 (0.4): SW.ActivationSound= as the units are placed.
		Gamma4::Delivered(due.Weapon.c_str(), due.Cell);
	}
}

bool Sonar_Holds(TechnoClass const * techno)
{
	if (Held.empty() || techno == nullptr) {
		return false;
	}
	auto const found = Held.find(techno->UniqueID);
	if (found == Held.end() || Unsorted::CurrentFrame >= found->second) {
		return false;
	}
	// "If the affected unit gained its cloaking ability via
	// VeteranAbilities or EliteAbilities then it will only decloak for a
	// moment": held only when it cloaks by its type (or its own flag).
	// Gamma 5 (0.5): held whatever cloaks it ("even if it is under a
	// Cloak Generator or not"; the note gone).
	if (Gamma_Series() >= 5) {
		return true;
	}
	return techno->IsCloakable() || techno->Cloakable;
}

void Reset_Super_Types()
{
	Types.clear();
	Deliveries.clear();
	Held.clear();
}

} // namespace Gamma1
} // namespace Library
