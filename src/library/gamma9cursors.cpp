// Library Gamma 9 (Ares 0.D): named mouse cursors (new/mousecursors:
// [MouseCursors], gamemd's cursors by name and Ares' own), the cursors of
// units and structures (new/cursors: Cursor.Move= ... Cursor.Spy=),
// weapons' Cursor.Attack= and Cursor.AttackOutOfRange=, and the super
// weapons' Cursor= and NoCursor= names; gamma9.h, gamma9cursor.h.

#include "library/gamma12.h"
#include "library/gamma9.h"
#include "library/gamma9cursor.h"

#include "library/gamma1.h"
#include "library/gamma1cursor.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/gamma7.h"

#include "abstract/abstractclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "object/objectclass.h"
#include "runtime/vectorclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Gamma9 {

namespace {

int const Hot = 0x3039; // the centre or middle

// gamemd's 86 cursors by Ares' names (MouseCursors.txt), none for those it
// leaves unnamed; Disallowed (60) is named by the documentation.
char const * const Gamemd_Names[86] = {
	"Default", "MoveN", "MoveNE", "MoveE", "MoveSE", "MoveS", "MoveSW", "MoveW", "MoveNW",
	"NoMoveN", "NoMoveNE", "NoMoveE", "NoMoveSE", "NoMoveS", "NoMoveSW", "NoMoveW", "NoMoveNW",
	"Select", "Move", "NoMove", "Attack", "AttackOutOfRange", nullptr, "DesolatorDeploy", nullptr,
	"Enter", "NoEnter", "Deploy", "NoDeploy", nullptr, "Sell", "SellUnit", "NoSell", "Repair",
	"EngineerRepair", "NoRepair", nullptr, "Disguise", "IvanBomb", "MindControl", "RemoveSquid",
	"Crush", "SpyTech", "SpyPower", nullptr, "GIDeploy", nullptr, "Paradrop", nullptr, nullptr,
	"LightningStorm", "Detonate", "Demolish", "Nuke", nullptr, "TogglePower", nullptr, "IronCurtain",
	"Chronosphere", "Disarm", "Disallowed", "Scroll", "ScrollESW", "ScrollSW", "ScrollNSW", "ScrollNW",
	"ScrollNEW", "ScrollNE", "ScrollNES", "ScrollES", nullptr, "AttackMove", nullptr, "InfantryAbsorb",
	"NoMindControl", nullptr, nullptr, nullptr, "Beacon", "ForceShield", "NoForceShield",
	"GeneticMutator", "AirStrike", "PsychicDominator", "PsychicReveal", "SpyPlane"};

// Ares' own, with their documented defaults.
struct Own
{
	char const * Name;
	DisplayClass::MouseCursor Data;
};
Own const Owns[7] = {
	{"Tote", {329, 10, 4, -1, -1, Hot, Hot}},           // the blue move cursor
	{"EngineerDamage", {299, 10, 4, -1, -1, Hot, Hot}}, // Detonate
	{"NoTogglePower", {384, 1, 0, -1, -1, Hot, Hot}},   // Disallowed
	{"InfantryHeal", {355, 1, 0, -1, -1, Hot, Hot}},
	{"UnitRepair", {150, 20, 4, -1, -1, Hot, Hot}},     // Repair
	{"TakeVehicle", {89, 10, 4, 100, 10, Hot, Hot}},    // Enter
	{"Sabotage", {89, 10, 4, 100, 10, Hot, Hot}},       // Enter
};

std::unordered_map<std::string, int> Ids;                       // by upper-case name
std::unordered_map<int, DisplayClass::MouseCursor> Overrides;   // gamemd's, redefined
std::vector<DisplayClass::MouseCursor> Extra;                   // FirstNamedCursor on
bool Built = false;

// The keys by owner: units and structures (Move, NoMove, Deploy,
// NoDeploy, Enter, NoEnter, Spy), weapons (Attack, AttackOutOfRange),
// super weapons (Cursor, NoCursor); empty: not given.
enum Slot { Move, NoMove, Deploy, NoDeploy, Enter, NoEnter, Spy, TypeSlots };
char const * const Type_Keys[TypeSlots] = {"Cursor.Move", "Cursor.NoMove", "Cursor.Deploy", "Cursor.NoDeploy",
	"Cursor.Enter", "Cursor.NoEnter", "Cursor.Spy"};
struct Names
{
	std::string Of[TypeSlots];
};
std::unordered_map<void const *, Names> Owners;

std::string Upper(char const * text)
{
	std::string upper = text != nullptr ? text : "";
	for (char & c : upper) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return upper;
}

std::string Trimmed(char const * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	std::string value = text;
	while (!value.empty() && (value.back() == ' ' || value.back() == '\t')) {
		value.pop_back();
	}
	return value;
}

void Build()
{
	if (Built) {
		return;
	}
	Built = true;
	for (int i = 0; i < 86; ++i) {
		if (Gamemd_Names[i] != nullptr) {
			Ids[Upper(Gamemd_Names[i])] = i;
		}
	}
	for (Own const & own : Owns) {
		Ids[Upper(own.Name)] = FirstNamedCursor + static_cast<int>(Extra.size());
		Extra.push_back(own.Data);
	}
	// Gamma 12 (Ares 3.0): RepairTrench, Repair's frames.
	if (Gamma12::In_Series()) {
		Ids[Upper("RepairTrench")] = FirstNamedCursor + static_cast<int>(Extra.size());
		Extra.push_back(DisplayClass::MouseCursor{150, 20, 4, -1, -1, Hot, Hot});
	}
}

DisplayClass::MouseCursor const * Data_Of(int id)
{
	if (id >= 0 && id < 86) {
		auto const found = Overrides.find(id);
		return found != Overrides.end() ? &found->second : &DisplayClass::Cursors[id];
	}
	int const index = id - FirstNamedCursor;
	return index >= 0 && index < static_cast<int>(Extra.size()) ? &Extra[static_cast<std::size_t>(index)] : nullptr;
}

void Read_Names(void const * owner, INIClass * ini, char const * section, char const * const * keys, int count)
{
	char value[0x40];
	for (int i = 0; i < count; ++i) {
		if (ini->ReadString(section, keys[i], "", value, sizeof(value)) != 0) {
			Owners[owner].Of[i] = Trimmed(value);
		}
	}
}

std::string const * Name_Of(void const * owner, int slot)
{
	auto const found = Owners.find(owner);
	if (found == Owners.end() || found->second.Of[slot].empty()) {
		return nullptr;
	}
	return &found->second.Of[slot];
}

int Named(void const * owner, int slot)
{
	std::string const * const name = Name_Of(owner, slot);
	return name != nullptr ? Cursor_Of(name->c_str()) : -1;
}

TechnoClass * First_Selected()
{
	for (int i = 0; i < ObjectClass::CurrentObjects.Count; ++i) {
		ObjectClass * const object = ObjectClass::CurrentObjects.Items[i];
		if (object != nullptr && (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
			return static_cast<TechnoClass *>(object);
		}
	}
	return nullptr;
}

int Weapon_Cursor(int action, AbstractClass * under)
{
	TechnoClass * const selected = First_Selected();
	if (selected == nullptr || under == nullptr) {
		return -1;
	}
	WeaponStruct * const weapon = selected->GetWeapon(selected->SelectWeapon(under));
	if (weapon == nullptr || weapon->WeaponType == nullptr) {
		return -1;
	}
	// gamemd's own rule: in range with the one selected object close
	// enough.
	bool const inRange = action == 5 && ObjectClass::CurrentObjects.Count == 1 && selected->IsCloseEnoughToAttack(under);
	return Named(weapon->WeaponType, inRange ? 0 : 1);
}

} // namespace

int Cursor_Of(char const * name)
{
	if (!In_Series() || name == nullptr) {
		return -1;
	}
	Build();
	auto const found = Ids.find(Upper(name));
	return found != Ids.end() ? found->second : -1;
}

void Read_Mouse_Cursors(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr || ini->GetSection("MouseCursors") == nullptr) {
		return;
	}
	Build();
	int const count = ini->GetKeyCount("MouseCursors");
	for (int i = 0; i < count; ++i) {
		char const * const key = ini->GetKeyName("MouseCursors", i);
		if (key == nullptr) {
			continue;
		}
		std::string name = Upper(key);
		if (name.size() > 31) {
			name.resize(31);
		}
		char line[0x80];
		if (ini->ReadString("MouseCursors", key, "", line, sizeof(line)) <= 0 || name == "DEFAULT") {
			continue; // changing Default is not supported
		}
		DisplayClass::MouseCursor data{0, 1, 0, -1, -1, 0, 0};
		Gamma1::Cursor_Line(line, data);
		auto const found = Ids.find(name);
		if (found == Ids.end()) {
			Ids[name] = FirstNamedCursor + static_cast<int>(Extra.size());
			Extra.push_back(data);
		} else if (found->second < 86) {
			Overrides[found->second] = data;
		} else {
			Extra[static_cast<std::size_t>(found->second - FirstNamedCursor)] = data;
		}
	}
}

void Read_Type_Cursors(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	int const count = type->WhatAmI() == AbstractType::BuildingType ? TypeSlots : Spy;
	Read_Names(type, ini, type->ID, Type_Keys, count);
}

void Read_Weapon_Cursors(WeaponTypeClass const * weapon, INIClass * ini)
{
	static char const * const Keys[2] = {"Cursor.Attack", "Cursor.AttackOutOfRange"};
	if (In_Series() && weapon != nullptr && ini != nullptr) {
		Read_Names(weapon, ini, weapon->ID, Keys, 2);
	}
}

void Read_Super_Cursors(SuperWeaponTypeClass const * type, INIClass * ini)
{
	static char const * const Keys[2] = {"Cursor", "NoCursor"};
	if (In_Series() && type != nullptr && ini != nullptr) {
		Read_Names(type, ini, type->ID, Keys, 2);
	}
}

int Action_Cursor(int action, ObjectClass * object, AbstractClass * under, bool shrouded)
{
	if (!In_Series() || shrouded) {
		return -1;
	}
	TechnoClass * const selected = First_Selected();
	TechnoClass * const target = object != nullptr
		&& (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		? static_cast<TechnoClass *>(object)
		: nullptr;
	TechnoTypeClass const * const mine = selected != nullptr ? selected->GetTechnoType() : nullptr;
	TechnoTypeClass const * const theirs = target != nullptr ? target->GetTechnoType() : nullptr;
	switch (action) {
	case 1:
		return Named(mine, Move);
	case 2:
	case 0x36:
		return Named(mine, NoMove);
	case 4:
	case 0x34:
		return Named(mine, Deploy);
	case 0x1E:
		return Named(mine, NoDeploy);
	case 3:
		return Named(theirs, Enter);
	case 0x1F:
		return Named(theirs, NoEnter);
	case 5:
	case 6:
		return Weapon_Cursor(action, under);
	case 9: {
		if (selected == nullptr || selected->WhatAmI() != AbstractType::Infantry || target == nullptr) {
			return -1;
		}
		InfantryClass const * const soldier = static_cast<InfantryClass const *>(selected);
		if (target->WhatAmI() == AbstractType::Building) {
			BuildingClass const * const building = static_cast<BuildingClass const *>(target);
			if (soldier->Type->Agent) {
				return Named(theirs, Spy);
			}
			if (Gamma7::May_Sabotage(soldier, building)) {
				return Cursor_Of("Sabotage");
			}
			return -1;
		}
		if (target->WhatAmI() == AbstractType::Unit && Gamma2::Steals(soldier)) {
			return Cursor_Of("TakeVehicle");
		}
		return -1;
	}
	case 27:
		return Cursor_Of("InfantryHeal");
	case 0x1D:
		if (target != nullptr && (target->WhatAmI() == AbstractType::Unit || target->WhatAmI() == AbstractType::Aircraft)) {
			return Cursor_Of("UnitRepair");
		}
		// Gamma 12 (Ares 3.0): a soldier rebuilding rubble.
		if (Gamma12::In_Series() && target != nullptr && target->WhatAmI() == AbstractType::Building
			&& selected != nullptr && selected->WhatAmI() == AbstractType::Infantry
			&& Gamma1::Rubble_Repairable(static_cast<BuildingClass const *>(target))) {
			return Cursor_Of("RepairTrench");
		}
		return -1;
	case 0x11:
		return Cursor_Of("Tote");
	default:
		return -1;
	}
}

DisplayClass::MouseCursor const * Cursor_Data(int cursor)
{
	if (!In_Series()) {
		return nullptr;
	}
	Build();
	if (cursor >= 0 && cursor < 86) {
		auto const found = Overrides.find(cursor);
		return found != Overrides.end() ? &found->second : nullptr;
	}
	if (cursor >= FirstNamedCursor) {
		return Data_Of(cursor);
	}
	if (cursor == Gamma2::EngineerDamageCursorId) {
		return Data_Of(Cursor_Of("EngineerDamage"));
	}
	if (cursor == Gamma6::TogglePowerCursorId) {
		return Data_Of(Cursor_Of("TogglePower"));
	}
	if (cursor == Gamma6::TogglePowerNoCursorId) {
		return Data_Of(Cursor_Of("NoTogglePower"));
	}
	if (Gamma1::Custom_Cursor(cursor) != -1) {
		int const index = (cursor - 0x200) / 2; // Gamma 1's First_Action
		bool const cannot = (cursor - 0x200) % 2 != 0;
		std::string const * const name = Name_Of(SuperWeaponTypeClass::Array.Items[index], cannot ? 1 : 0);
		if (name != nullptr) {
			DisplayClass::MouseCursor const * const data = Data_Of(Cursor_Of(name->c_str()));
			if (data != nullptr) {
				return data;
			}
		}
		if (cannot) {
			return Data_Of(60); // NoCursor: Disallowed
		}
		// Not given: Gamma 1's own; a name not defined: Gamma 1's default
		// (Gamma 1 reads the name as numbers).
		static DisplayClass::MouseCursor const Attack_Frames{31, 10, 5, 42, 10, Hot, Hot};
		return name != nullptr ? &Attack_Frames : nullptr;
	}
	return nullptr;
}

bool Super_Mini_Off(SuperWeaponTypeClass const * type, bool stock)
{
	if (!In_Series()) {
		return stock;
	}
	std::string const * const name = Name_Of(type, 0);
	DisplayClass::MouseCursor const * const data = name != nullptr ? Data_Of(Cursor_Of(name->c_str())) : nullptr;
	return data != nullptr ? data->MiniFrame == -1 : stock;
}

void Reset_Cursors()
{
	Ids.clear();
	Overrides.clear();
	Extra.clear();
	Owners.clear();
	Built = false;
}

} // namespace Gamma9
} // namespace Library
