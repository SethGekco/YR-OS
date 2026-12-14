// Not game functions: library Gamma 2 (Ares 0.2), the superweapons'
// general keys: SW.Range=, SW.CreateRadarEvent=, SW.AffectsHouse=,
// SW.AffectsTarget=, SW.Deferment=, SW.PostDependent= and the hard-coded
// PreClick=, PostClick=, PreDependent= (docs/LIBRARIES.md, "Gamma 2"; see
// gamma2.h).
#include "library/gamma2.h"

#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/iniclass.h"
#include "library/gamma7.h"
#include "map/mapclass.h"
#include "radar/radarclass.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "text/stricmp.h"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma2 {

namespace {

struct SuperKeys
{
	bool Range = false;         // SW.Range= given
	double Radius = 0.0;        // one value: a radius in cells
	int Width = 0;              // two values: a rectangle (Width > 0)
	int Height = 0;
	bool RadarEvent = false;    // SW.CreateRadarEvent=
	int AffectsHouse = -1;      // SW.AffectsHouse= (a mask; -1: the type's default)
	int AffectsTarget = -1;     // SW.AffectsTarget=
	int Deferment = -1;         // SW.Deferment= (-1: the type's default)
	std::string PostDependent;  // SW.PostDependent= (upper case)
};
std::unordered_map<std::string, SuperKeys> Supers; // by the weapon's ID, upper case

// The chronosphere each house aimed first (its weapon type's index).
std::unordered_map<HouseClass const *, int> Pending;

std::string Upper(char const * text)
{
	std::string upper(text != nullptr ? text : "");
	for (char & c : upper) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return upper;
}

SuperKeys const * Keys_Of(SuperWeaponTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return nullptr;
	}
	auto const found = Supers.find(Upper(type->ID));
	return found != Supers.end() ? &found->second : nullptr;
}

char * Trim(char * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	char * end = text + std::strlen(text);
	while (end > text && (end[-1] == ' ' || end[-1] == '\t')) {
		--end;
	}
	*end = '\0';
	return text;
}

// A comma list of words, each matched case blind against `names` (whose
// bits are `bits`); words not listed are skipped. -1 when no word matched.
int Mask(char * value, char const * const * names, int const * bits, int count)
{
	int mask = -1;
	for (char * piece = std::strtok(value, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
		char const * const word = Trim(piece);
		for (int i = 0; i < count; ++i) {
			if (Game_stricmp(word, names[i]) == 0) {
				mask = (mask == -1 ? 0 : mask) | bits[i];
				break;
			}
		}
	}
	return mask;
}

} // namespace

int Houses_Of(char * value, int fallback)
{
	static char const * const Houses[6] = {"none", "owner", "allies", "team", "enemies", "all"};
	static int const HouseBits[6] = {0, Affects_Owner, Affects_Allies, Affects_Owner | Affects_Allies, Affects_Enemies,
		Affects_Owner | Affects_Allies | Affects_Enemies};
	int const mask = value != nullptr ? Mask(value, Houses, HouseBits, 6) : -1;
	return mask != -1 ? mask : fallback;
}

void Read_Super_Keys(SuperWeaponTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	SuperKeys & keys = Supers[Upper(section)];
	char value[0x100];
	if (ini->ReadString(section, "SW.Range", "", value, sizeof value) > 0) {
		char * const comma = std::strchr(value, ',');
		if (comma != nullptr) {
			*comma = '\0';
			keys.Width = std::atoi(Trim(value));
			keys.Height = std::atoi(Trim(comma + 1));
			keys.Radius = 0.0;
			keys.Range = keys.Width > 0 && keys.Height > 0;
		} else {
			keys.Radius = std::atof(Trim(value));
			keys.Width = 0;
			keys.Height = 0;
			keys.Range = true;
		}
	}
	keys.RadarEvent = ini->ReadBool(section, "SW.CreateRadarEvent", keys.RadarEvent);
	static char const * const Houses[6] = {"none", "owner", "allies", "team", "enemies", "all"};
	static int const HouseBits[6] = {0, Affects_Owner, Affects_Allies, Affects_Owner | Affects_Allies, Affects_Enemies,
		Affects_Owner | Affects_Allies | Affects_Enemies};
	if (ini->ReadString(section, "SW.AffectsHouse", "", value, sizeof value) > 0) {
		int const mask = Mask(value, Houses, HouseBits, 6);
		if (mask != -1) {
			keys.AffectsHouse = mask;
		}
	}
	// Gamma 7 (Ares 0.9): `none`, no restriction, the seventh.
	static char const * const Targets[7] = {"land", "water", "empty", "infantry", "units", "buildings", "none"};
	static int const TargetBits[7] = {Target_Land, Target_Water, Target_Empty, Target_Infantry, Target_Units,
		Target_Buildings, 0};
	if (ini->ReadString(section, "SW.AffectsTarget", "", value, sizeof value) > 0) {
		int const mask = Mask(value, Targets, TargetBits, Gamma7::Targets_Named());
		if (mask != -1) {
			keys.AffectsTarget = mask;
		}
	}
	keys.Deferment = ini->ReadInteger(section, "SW.Deferment", keys.Deferment);
	if (ini->ReadString(section, "SW.PostDependent", "", value, sizeof value) > 0) {
		keys.PostDependent = Upper(Trim(value));
	}
	// PreClick=, PostClick= and PreDependent= no longer read: the
	// chronosphere's first click and its warp's second.
	type->PreClick = type->Type == 3;
	type->PostClick = type->Type == 4;
	type->PreDependent = -1;
}

bool In_Range(SuperWeaponTypeClass const * type, CellStruct const & centre, CellStruct const & cell, double fallback)
{
	SuperKeys const * const keys = Keys_Of(type);
	int const dx = cell.X - centre.X;
	int const dy = cell.Y - centre.Y;
	if (keys != nullptr && keys->Range && keys->Width > 0) {
		int const left = -(keys->Width / 2);
		int const top = -(keys->Height / 2);
		return dx >= left && dx < left + keys->Width && dy >= top && dy < top + keys->Height;
	}
	double const radius = keys != nullptr && keys->Range ? keys->Radius : fallback;
	if (radius < 0.0) {
		return true; // the whole map
	}
	return static_cast<double>(dx * dx + dy * dy) <= radius * radius;
}

double Range_Radius(SuperWeaponTypeClass const * type, double fallback)
{
	SuperKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->Range && keys->Width == 0 ? keys->Radius : fallback;
}

int Deferment(SuperWeaponTypeClass const * type, int fallback)
{
	SuperKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->Deferment >= 0 ? keys->Deferment : fallback;
}

int House_Mask(SuperWeaponTypeClass const * type, int fallback)
{
	SuperKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->AffectsHouse != -1 ? keys->AffectsHouse : fallback;
}

int Target_Mask(SuperWeaponTypeClass const * type, int fallback)
{
	SuperKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->AffectsTarget != -1 ? keys->AffectsTarget : fallback;
}

bool House_Allowed(int mask, HouseClass const * firer, HouseClass const * house)
{
	if (firer == nullptr || house == nullptr) {
		return (mask & Affects_Enemies) != 0;
	}
	if (house == firer) {
		return (mask & Affects_Owner) != 0;
	}
	return (mask & (firer->IsAlliedWith(house) ? Affects_Allies : Affects_Enemies)) != 0;
}

bool Target_Allowed(int mask, bool water, AbstractType kind)
{
	int const ground = mask & (Target_Land | Target_Water);
	if (ground != 0 && (ground & (water ? Target_Water : Target_Land)) == 0) {
		return false;
	}
	int const things = mask & (Target_Empty | Target_Infantry | Target_Units | Target_Buildings);
	if (things == 0) {
		return true;
	}
	switch (kind) {
	case AbstractType::None:
		return (things & Target_Empty) != 0;
	case AbstractType::Infantry:
		return (things & Target_Infantry) != 0;
	case AbstractType::Building:
		return (things & Target_Buildings) != 0;
	default:
		return (things & Target_Units) != 0;
	}
}

bool Affects(SuperWeaponTypeClass const * type, HouseClass const * firer, TechnoClass const * techno, bool water,
	int houses, int targets)
{
	if (techno == nullptr) {
		return Target_Allowed(Target_Mask(type, targets), water, AbstractType::None);
	}
	return House_Allowed(House_Mask(type, houses), firer, techno->Owner)
		&& Target_Allowed(Target_Mask(type, targets), water, techno->WhatAmI());
}

void Fired(SuperClass const * super, CellStruct const & cell)
{
	SuperKeys const * const keys = super != nullptr ? Keys_Of(super->Type) : nullptr;
	if (keys != nullptr && keys->RadarEvent) {
		RadarEventClass::Create(13, cell); // SuperweaponActivated, seen by every player
	}
}

int Range_Reach(SuperWeaponTypeClass const * type)
{
	SuperKeys const * const keys = Keys_Of(type);
	if (keys == nullptr || !keys->Range) {
		return -1;
	}
	if (keys->Width > 0) {
		return keys->Width > keys->Height ? keys->Width : keys->Height;
	}
	if (keys->Radius < 0.0) {
		return 511;
	}
	return static_cast<int>(std::ceil(keys->Radius));
}

bool Psychic_Reveal(SuperClass const * super, CoordStruct const & coords)
{
	int const reach = super != nullptr ? Range_Reach(super->Type) : -1;
	if (reach < 0) {
		return false;
	}
	MapClass & map = MapClass::Instance;
	// RevealArea2's centre: the cell drawn at the point.
	int const x = coords.X + (TacticalClass::AdjustForZ(coords.Z) / -30) * 256;
	int const y = coords.Y + (TacticalClass::AdjustForZ(coords.Z) / -30) * 256;
	CellStruct const centre{static_cast<short>(x / 256), static_cast<short>(y / 256)};
	// Gamma 7 (Ares 0.9): the whole map from the cameo's cell (0, 0).
	if (!map.CoordinatesLegal(centre) && !Gamma7::Whole_Map_Reveal(super->Type)) {
		return true;
	}
	// RevealArea2's house: the player at this computer, or one revealing
	// for it.
	HouseClass * house = super->Owner;
	HouseClass * const player = HouseClass::CurrentPlayer;
	if (house != nullptr && player != nullptr && house != player) {
		if ((house->RadarVisibleTo & (1u << (player->Type->ArrayIndex & 0x1F))) != 0) {
			house = player;
		}
		if (house != player && house->IsAlliedWith(player) && RulesClass::Instance->AllyReveal) {
			house = player;
		}
	}
	if (house != player) {
		return true;
	}
	int const left = centre.X - reach > 0 ? centre.X - reach : 0;
	int const top = centre.Y - reach > 0 ? centre.Y - reach : 0;
	int const right = centre.X + reach < 511 ? centre.X + reach : 511;
	int const bottom = centre.Y + reach < 511 ? centre.Y + reach : 511;
	for (int pass = 0; pass < 2; ++pass) {
		for (int cy = top; cy <= bottom; ++cy) {
			for (int cx = left; cx <= right; ++cx) {
				CellStruct cell{static_cast<short>(cx), static_cast<short>(cy)};
				if (!map.CoordinatesLegal(cell) || !In_Range(super->Type, centre, cell, 0.0)) {
					continue;
				}
				RadarClass::Instance.RevealFogShroud(&cell, house, pass != 0);
			}
		}
	}
	return true;
}

bool Find_Dependent(HouseClass const * house, SuperClass * & dependent);

int Post_Dependent(SuperClass const * super, int fallback)
{
	if (!In_Series() || super == nullptr || super->Type == nullptr) {
		return fallback;
	}
	Pending[super->Owner] = super->Type->ArrayIndex;
	SuperKeys const * const keys = Keys_Of(super->Type);
	if (keys != nullptr && !keys->PostDependent.empty()) {
		int const named = SuperWeaponTypeClass::FindIndex(keys->PostDependent.c_str());
		if (named != -1) {
			return named;
		}
	}
	// The first ChronoWarp.
	for (int i = 0; i < SuperWeaponTypeClass::Array.Count; ++i) {
		SuperWeaponTypeClass const * const type = SuperWeaponTypeClass::Array.Items[i];
		if (type != nullptr && type->Type == 4) {
			return i;
		}
	}
	return fallback;
}

// The chronosphere Pre_Dependent gave the warp fired last, by its house.
static HouseClass const * SphereOwner = nullptr;
static SuperWeaponTypeClass const * SphereType = nullptr;

bool Pre_Dependent(HouseClass const * house, SuperClass * & dependent)
{
	if (!In_Series() || house == nullptr) {
		return false;
	}
	bool const found = Find_Dependent(house, dependent);
	SphereOwner = house;
	SphereType = dependent != nullptr ? dependent->Type : nullptr;
	return found;
}

SuperWeaponTypeClass const * Warp_Sphere(SuperClass const * warp)
{
	if (!In_Series() || warp == nullptr || warp->Owner == nullptr) {
		return nullptr;
	}
	if (SphereOwner == warp->Owner && SphereType != nullptr) {
		return SphereType;
	}
	DynamicVectorClass<SuperClass *> const & supers = warp->Owner->Supers;
	for (int i = 0; i < supers.Count; ++i) {
		SuperClass const * const super = supers.Items[i];
		if (super != nullptr && super->Type != nullptr && super->Type->Type == 3) {
			return super->Type;
		}
	}
	return nullptr;
}

bool Find_Dependent(HouseClass const * house, SuperClass * & dependent)
{
	dependent = nullptr;
	DynamicVectorClass<SuperClass *> const & supers = house->Supers;
	auto const found = Pending.find(house);
	if (found != Pending.end()) {
		int const index = found->second;
		Pending.erase(found);
		if (index >= 0 && index < supers.Count) {
			dependent = supers.Items[index];
			return true;
		}
	}
	// None aimed: the house's first chronosphere.
	for (int i = 0; i < supers.Count; ++i) {
		SuperClass * const super = supers.Items[i];
		if (super != nullptr && super->Type != nullptr && super->Type->Type == 3) {
			dependent = super;
			break;
		}
	}
	return true;
}

void Reset_Super_Keys()
{
	SphereOwner = nullptr;
	SphereType = nullptr;
	Supers.clear();
	Pending.clear();
}

} // namespace Gamma2
} // namespace Library
