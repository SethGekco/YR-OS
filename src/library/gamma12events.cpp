// Library Gamma 12 (Ares 3.0): trigger events 62 to 88 (new/triggerevents)
// and [TechnoType] KeepAlive= (new/keepalive); gamma12.h.

#include "library/gamma12.h"

#include "building/buildingclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "layer/logicclass.h"
#include "library/gamma2.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "trigger/tagclass.h"
#include "trigger/teventclass.h"
#include "types/technotypeclass.h"

#include <cstring>
#include <unordered_map>

namespace Library {
namespace Gamma12 {

namespace {

// What a raise carries beyond TagClass::RaiseEvent's arguments.
HouseClass const * RaisedHouse = nullptr;        // the house of the deed (by-house kinds), or the firer
int RaisedSuper = -1;                            // 75 to 77: the weapon type's index
CellStruct RaisedCell{0, 0};                     // 77: where it was fired
TechnoTypeClass const * RaisedType = nullptr;    // 80: the type reverse engineered

std::unordered_map<TechnoTypeClass const *, bool> KeepAlives; // KeepAlive= given
std::unordered_map<HouseClass const *, TechnoClass const *> Keepers; // a KeepAlive object found

CellStruct const NoCell{0, 0};

TechnoTypeClass * Type_Named(char const * id)
{
	DynamicVectorClass<TechnoTypeClass *> const & types = TechnoTypeClass::Array;
	for (int i = types.Count - 1; i >= 0; --i) {
		if (std::strcmp(types.Items[i]->ID, id) == 0) {
			return types.Items[i];
		}
	}
	return nullptr;
}

// As Tech Type Exists (60) counts: every techno of the array, from the end.
int Count_Of(TechnoTypeClass const * type, HouseClass const * owner)
{
	int found = 0;
	DynamicVectorClass<TechnoClass *> const & technos = TechnoClass::Array;
	for (int i = technos.Count - 1; i >= 0; --i) {
		TechnoClass const * const techno = technos.Items[i];
		if (techno->GetTechnoType() == type && (owner == nullptr || techno->Owner == owner)) {
			++found;
		}
	}
	return found;
}

bool By_House(int value)
{
	HouseClass const * const house = Gamma7::Event_House(value);
	return house != nullptr && house == RaisedHouse;
}

bool Keeps(TechnoClass const * techno, HouseClass const * house, bool buildings)
{
	return techno != nullptr && techno->IsAlive && techno->Owner == house
		&& (!buildings || techno->WhatAmI() == AbstractType::Building) && Keeps_Alive(techno->GetTechnoType());
}

void Raise(ObjectClass * object, int kind, TechnoClass * source, HouseClass const * by)
{
	if (object == nullptr || !object->IsAlive || object->AttachedTag == nullptr) {
		return;
	}
	HouseClass const * const saved = RaisedHouse;
	RaisedHouse = by;
	object->AttachedTag->RaiseEvent(kind, object, NoCell, false, source);
	RaisedHouse = saved;
}

// The house-specific kind first, then the general one.
void Raise_Pair(ObjectClass * object, int specific, int general, TechnoClass * source, HouseClass const * by)
{
	if (!In_Series()) {
		return;
	}
	if (by != nullptr) {
		Raise(object, specific, source, by);
	}
	Raise(object, general, source, by);
}

void Raise_House_Tags(HouseClass * house, int kind)
{
	// The count is read again after every tag, as gamemd's own loops do.
	for (int i = 0; i < house->RelatedTags.Count; ++i) {
		house->RelatedTags.Items[i]->RaiseEvent(kind, nullptr, NoCell, false, nullptr);
	}
}

} // namespace

void Read_Event_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "KeepAlive")) {
		return;
	}
	KeepAlives[type] = ini->ReadBool(type->ID, "KeepAlive", Keeps_Alive(type));
}

bool Keeps_Alive(TechnoTypeClass const * type)
{
	if (type == nullptr) {
		return false;
	}
	if (!KeepAlives.empty()) {
		auto const found = KeepAlives.find(type);
		if (found != KeepAlives.end()) {
			return found->second;
		}
	}
	return type->WhatAmI() == AbstractType::BuildingType && !type->Insignificant && !type->DontScore;
}

bool Keep_Alive_Given()
{
	return In_Series() && !KeepAlives.empty();
}

bool Kept_Alive(HouseClass const * house, bool buildings)
{
	if (house == nullptr) {
		return false;
	}
	if (buildings) {
		for (int i = 0; i < house->Buildings.Count; ++i) {
			if (Keeps(house->Buildings.Items[i], house, true)) {
				return true;
			}
		}
		return false;
	}
	auto const found = Keepers.find(house);
	if (found != Keepers.end() && Keeps(found->second, house, false)) {
		return true;
	}
	DynamicVectorClass<TechnoClass *> const & technos = TechnoClass::Array;
	for (int i = 0; i < technos.Count; ++i) {
		if (Keeps(technos.Items[i], house, false)) {
			Keepers[house] = technos.Items[i];
			return true;
		}
	}
	Keepers.erase(house);
	return false;
}

void Forget_Keeper(TechnoClass const * techno)
{
	for (auto it = Keepers.begin(); it != Keepers.end();) {
		it = it->second == techno ? Keepers.erase(it) : std::next(it);
	}
}

unsigned Event_Attach(int kind)
{
	if (!In_Series()) {
		return 0;
	}
	switch (kind) {
	case 75: case 76: case 78: case 81: case 82: case 87: case 88:
		return 8; // the house's
	case 77: case 86:
		return 0x10; // the logic's
	default:
		return kind >= 62 && kind <= 85 ? 2u : 0u; // the object's
	}
}

int Event_Occured(TEventClass * event, int raised, HouseClass * house, bool * persistent)
{
	if (!In_Series() || event == nullptr || event->EventKind < 62 || event->EventKind > 88) {
		return -1;
	}
	int const kind = event->EventKind;
	// The situational kinds.
	switch (kind) {
	case 78: {
		TechnoTypeClass const * const type = Type_Named(event->String);
		return house != nullptr && type != nullptr && Gamma2::Reverse_Engineered(house, type) ? 1 : 0;
	}
	case 81:
	case 82: {
		TechnoTypeClass const * const type = Type_Named(event->String);
		if (house == nullptr || type == nullptr) {
			return 0;
		}
		int const count = Count_Of(type, house);
		return (kind == 81 ? count >= event->Value : count < event->Value) ? 1 : 0;
	}
	case 86: {
		TechnoTypeClass const * const type = Type_Named(event->String);
		return type != nullptr && Count_Of(type, nullptr) <= event->Value ? 1 : 0;
	}
	case 87:
	case 88: {
		HouseClass const * const subject = Gamma7::Event_House(event->Value);
		if (subject == nullptr || Kept_Alive(subject, kind == 88)) {
			return 0;
		}
		*persistent = true;
		return 1;
	}
	default:
		break;
	}
	// The incidental kinds: only their own raise, never in Armageddon.
	if (raised != kind || Unsorted::ArmageddonMode) {
		return 0;
	}
	switch (kind) {
	case 62: case 64: case 66: case 71: case 73: case 83:
		return 1;
	case 67: case 69: case 79:
		*persistent = true;
		return 1;
	case 63: case 65: case 72: case 74: case 84:
		return By_House(event->Value) ? 1 : 0;
	case 68: case 70: case 85:
		if (!By_House(event->Value)) {
			return 0;
		}
		*persistent = true;
		return 1;
	case 75:
	case 76:
		if (house == nullptr || house != RaisedHouse || event->Value != RaisedSuper) {
			return 0;
		}
		*persistent = true;
		return 1;
	case 77: {
		if (RaisedSuper < 0 || RaisedSuper >= SuperWeaponTypeClass::ArrayCount
			|| std::strcmp(SuperWeaponTypeClass::ArrayItems[RaisedSuper]->ID, event->String) != 0) {
			return 0;
		}
		// Near as Comes Near Waypoint (34) has it: within 0x500 leptons
		// (Modelled: from the cell's centre, on the ground plane).
		CoordStruct buffer;
		CoordStruct const waypoint = *ScenarioClass::Instance->GetWaypointCoords3D(&buffer, event->Value);
		double const dx = RaisedCell.X * 256 + 128 - waypoint.X;
		double const dy = RaisedCell.Y * 256 + 128 - waypoint.Y;
		if (dx * dx + dy * dy > 0x500 * 0x500) {
			return 0;
		}
		*persistent = true;
		return 1;
	}
	case 80: {
		TechnoTypeClass const * const type = Type_Named(event->String);
		if (type == nullptr || type != RaisedType) {
			return 0;
		}
		*persistent = true;
		return 1;
	}
	default:
		return 0;
	}
}

void Raise_Emp(TechnoClass * techno, bool on, HouseClass const * by)
{
	Raise_Pair(techno, on ? 63 : 65, on ? 62 : 64, nullptr, by);
}

void Raise_Spotlight(BuildingClass * building)
{
	if (In_Series()) {
		Raise(building, 66, nullptr, nullptr);
	}
}

void Raise_Driver_Killed(TechnoClass * vehicle, HouseClass const * by)
{
	Raise_Pair(vehicle, 68, 67, nullptr, by);
}

void Raise_Vehicle_Taken(TechnoClass * vehicle, HouseClass const * by)
{
	Raise_Pair(vehicle, 70, 69, nullptr, by);
}

void Raise_Abduction(TechnoClass * abductor, TechnoClass * victim, HouseClass const * victimHouse)
{
	if (!In_Series() || abductor == nullptr || victim == nullptr) {
		return;
	}
	Raise_Pair(victim, 72, 71, abductor, abductor->Owner);
	Raise_Pair(abductor, 74, 73, nullptr, victimHouse);
}

void Raise_Reversed(BuildingClass * building, TechnoTypeClass const * type)
{
	if (!In_Series() || building == nullptr) {
		return;
	}
	TechnoTypeClass const * const saved = RaisedType;
	RaisedType = type;
	Raise(building, 80, nullptr, building->Owner);
	RaisedType = saved;
	Raise(building, 79, nullptr, building->Owner);
}

void Raise_Attacked(ObjectClass * object, TechnoClass * attacker, HouseClass const * by)
{
	if (!In_Series() || object == nullptr) {
		return;
	}
	HouseClass const * const house = attacker != nullptr ? attacker->Owner : by;
	Raise_Pair(object, 84, 83, attacker, house);
}

void Raise_Death(TechnoClass * techno, TechnoClass * destroyer, HouseClass const * by)
{
	if (!In_Series() || techno == nullptr) {
		return;
	}
	HouseClass const * const house = destroyer != nullptr ? destroyer->Owner : by;
	Raise_Pair(techno, 84, 83, destroyer, house);
	if (house != nullptr) {
		Raise(techno, 85, destroyer, house);
	}
}

void Super_Launched(SuperClass const * super, CellStruct const & cell)
{
	if (!In_Series() || super == nullptr || super->Owner == nullptr || super->Type == nullptr) {
		return;
	}
	HouseClass const * const savedHouse = RaisedHouse;
	int const savedSuper = RaisedSuper;
	CellStruct const savedCell = RaisedCell;
	RaisedHouse = super->Owner;
	RaisedSuper = super->Type->ArrayIndex;
	RaisedCell = cell;
	Raise_House_Tags(super->Owner, 75);
	for (int i = 0; i < LogicClass::LogicTags.Count; ++i) {
		LogicClass::LogicTags.Items[i]->RaiseEvent(77, nullptr, NoCell, false, nullptr);
	}
	RaisedHouse = savedHouse;
	RaisedSuper = savedSuper;
	RaisedCell = savedCell;
}

void Super_Deactivated(SuperClass const * super)
{
	if (!In_Series() || super == nullptr || super->Owner == nullptr || super->Type == nullptr) {
		return;
	}
	HouseClass const * const savedHouse = RaisedHouse;
	int const savedSuper = RaisedSuper;
	RaisedHouse = super->Owner;
	RaisedSuper = super->Type->ArrayIndex;
	Raise_House_Tags(super->Owner, 76);
	RaisedHouse = savedHouse;
	RaisedSuper = savedSuper;
}

void Reset_Events()
{
	RaisedHouse = nullptr;
	RaisedSuper = -1;
	RaisedCell = CellStruct{0, 0};
	RaisedType = nullptr;
	KeepAlives.clear();
	Keepers.clear();
}

} // namespace Gamma12
} // namespace Library
