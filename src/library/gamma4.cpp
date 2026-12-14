#include "library/gamma4.h"

#include "building/buildingclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "runtime/debuglog.h"
#include "techno/technoclass.h"

#include <cstdlib>
#include <vector>

// Not game functions: library Gamma 4, Ares 0.4; gamma4.h.

namespace Library {
namespace Gamma4 {

namespace {

// The chronospheres whose first click the player made, not yet ready again.
std::vector<SuperClass const *> Aimed;

struct PipName
{
	char const * Name;
	int Value;
};

// gamemd's pip names (the table at 0x81B958).
PipName const Pips[] = {
	{"green", 1}, {"yellow", 2}, {"white", 3}, {"red", 4}, {"blue", 5}, {"persongreen", 7},
	{"personyellow", 8}, {"personwhite", 9}, {"personred", 10}, {"personblue", 11}, {"personpurple", 12},
};

} // namespace

bool In_Series()
{
	return Gamma_Series() >= 4;
}

bool Stop_Refused(TechnoClass const * techno)
{
	return In_Series() && techno != nullptr && techno->Berzerk;
}

void Note_Chrono_Aimed(SuperClass const * super)
{
	if (!In_Series() || super == nullptr) {
		return;
	}
	for (SuperClass const * at : Aimed) {
		if (at == super) {
			return;
		}
	}
	Aimed.push_back(super);
}

bool Chrono_Ready_Quiet(SuperClass const * super)
{
	for (std::size_t i = 0; i < Aimed.size(); ++i) {
		if (Aimed[i] == super) {
			Aimed.erase(Aimed.begin() + static_cast<std::ptrdiff_t>(i));
			return In_Series();
		}
	}
	return false;
}

bool Read_Pip(CCINIClass * ini, char const * section, char const * key, int defaultValue, int & pip)
{
	if (!In_Series() || ini == nullptr) {
		return false;
	}
	pip = defaultValue;
	char value[0x20];
	if (ini->ReadString(section, key, "", value, sizeof(value)) < 1) {
		return true;
	}
	for (PipName const & name : Pips) {
		if (Platform_Stricmp(value, name.Name) == 0) {
			pip = name.Value;
			return true;
		}
	}
	char * end = nullptr;
	long const number = std::strtol(value, &end, 10);
	while (end != nullptr && (*end == ' ' || *end == '\t')) {
		++end;
	}
	if (end != value && end != nullptr && *end == '\0') {
		pip = static_cast<int>(number);
		return true;
	}
	Debug::Log("[%s]%s=%s: not a pip name or a number, the default kept\n",
		section != nullptr ? section : "", key != nullptr ? key : "", value);
	return true;
}

bool Deactivate_Quiet()
{
	return In_Series() && Unsorted::ScenarioInit != 0;
}

bool Spy_Refused(InfantryClass const * spy, ObjectClass const * object)
{
	return In_Series() && spy != nullptr && spy->Type != nullptr && spy->Type->Agent && spy->Owner != nullptr
		&& object != nullptr && object->WhatAmI() == AbstractType::Building && spy->Owner->IsAlliedWith(object);
}

bool Infiltration_Refused(BuildingClass const * building, HouseClass const * spyHouse)
{
	return In_Series() && building != nullptr && building->Owner != nullptr && spyHouse != nullptr
		&& building->Owner->IsAlliedWith(spyHouse);
}

void Reset()
{
	Aimed.clear();
	Reset_Keys();
	Reset_Sides();
	Reset_Effects();
}

} // namespace Gamma4
} // namespace Library
