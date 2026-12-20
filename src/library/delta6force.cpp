// Library Delta 6 (Phobos 0.5): the weapons forced by the target's state,
// range and kind; delta6.h.
//
// A TechnoType's keys, asked in this order after Delta 3's
// ForceWeapon.Naval.Decloaked= and Delta 4's ForceWeapon.Cloaked= and
// ForceWeapon.Disguised= (TechnoClass::SelectWeapon through Delta 4's
// Select_Weapon); the first that holds names the weapon (-1, the
// default: not forced):
// - ForceWeapon.UnderEMP=: against a techno under EMP.
// - ForceWeapon.InRange= (a list of weapon indexes) with
//   ForceWeapon.InRange.Overrides= (cells, one for each position; missing
//   or below 0: that weapon's Range=): the first position whose range
//   holds the target. ForceAAWeapon.InRange= and its .Overrides= take its
//   place against a target in the air when given. A position of -1 that
//   holds ends the forcing: the normal choice. ForceWeapon.InRange.
//   TechnoOnly= ([General]'s, yes): only against technos (no: the ground
//   too). ForceWeapon.InRange.ApplyRangeModifiers= and
//   ForceAAWeapon.InRange.ApplyRangeModifiers= ([General]'s, no): the
//   firer's range modifiers (Delta 4's WeaponRange.Multiplier= and
//   .ExtraRange=) on that range. The distance is the 3D one (modelled).
// - ForceWeapon.Defenses= (a BuildCat=Combat building), then
//   ForceWeapon.Buildings=; ForceWeapon.Infantry=, ForceWeapon.Naval.Units=
//   (a Naval=yes vehicle) then ForceWeapon.Units=, ForceWeapon.Aircraft=;
//   ForceAAWeapon.Infantry=, .Units=, .Aircraft= take their place against
//   a target in the air when given (ahead of ForceWeapon.Naval.Units=).

#include "library/delta6.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta4.h"
#include "buildingtype/buildingtypeclass.h"
#include "building/buildingclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta6 {

namespace {

struct InRange
{
	std::vector<int> Weapons;   // ForceWeapon.InRange= / ForceAAWeapon.InRange=
	std::vector<double> Cells;  // .Overrides=
	int Modifiers = -1;         // .ApplyRangeModifiers= (-1 not given)
};

struct ForceKeys
{
	int UnderEMP = -1;
	InRange Ground;
	InRange Air;
	int TechnoOnly = -1; // ForceWeapon.InRange.TechnoOnly= (-1 not given)
	int Buildings = -1;
	int Defenses = -1;
	int Infantry = -1;
	int NavalUnits = -1;
	int Units = -1;
	int Aircraft = -1;
	int AirInfantry = -1;
	int AirUnits = -1;
	int AirAircraft = -1;
};

std::unordered_map<TechnoTypeClass const *, ForceKeys> forces;
bool technoOnly = true;     // [General] ForceWeapon.InRange.TechnoOnly=
bool groundModifiers = false; // [General] ForceWeapon.InRange.ApplyRangeModifiers=
bool airModifiers = false;    // [General] ForceAAWeapon.InRange.ApplyRangeModifiers=

char const * const allKeys[] = {"ForceWeapon.UnderEMP", "ForceWeapon.InRange", "ForceWeapon.InRange.Overrides",
	"ForceWeapon.InRange.TechnoOnly", "ForceWeapon.InRange.ApplyRangeModifiers", "ForceAAWeapon.InRange",
	"ForceAAWeapon.InRange.Overrides", "ForceAAWeapon.InRange.ApplyRangeModifiers", "ForceWeapon.Buildings",
	"ForceWeapon.Defenses", "ForceWeapon.Infantry", "ForceWeapon.Naval.Units", "ForceWeapon.Units",
	"ForceWeapon.Aircraft", "ForceAAWeapon.Infantry", "ForceAAWeapon.Units", "ForceAAWeapon.Aircraft"};

template <class T>
void Read_List(INIClass * ini, char const * section, char const * key, std::vector<T> & list)
{
	if (!ini->Exists(section, key)) {
		return;
	}
	char value[0x200];
	ini->ReadString(section, key, "", value, sizeof(value));
	list.clear();
	for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
		list.push_back(static_cast<T>(std::atof(word)));
	}
}

int Read_Flag(INIClass * ini, char const * section, char const * key, int value)
{
	if (!ini->Exists(section, key)) {
		return value;
	}
	return ini->ReadBool(section, key, value == 1) ? 1 : 0;
}

// The position's weapon of `list` whose range holds the target: its
// index, -2 for a -1 position that holds (the normal choice), -1 none.
int In_Range(TechnoClass const * techno, AbstractClass * target, InRange const & list, bool modifiers)
{
	TechnoClass * const self = const_cast<TechnoClass *>(techno);
	int const distance = techno->DistanceFrom3D(target);
	for (std::size_t i = 0; i < list.Weapons.size(); ++i) {
		int const index = list.Weapons[i];
		WeaponStruct const * const slot = index >= 0 ? self->GetWeapon(index) : nullptr;
		WeaponTypeClass const * const weapon = slot != nullptr ? slot->WeaponType : nullptr;
		int range = -1;
		if (i < list.Cells.size() && list.Cells[i] >= 0.0) {
			range = static_cast<int>(list.Cells[i] * 256.0);
		} else if (weapon != nullptr) {
			range = weapon->Range;
		}
		if (range < 0 || (index >= 0 && weapon == nullptr)) {
			continue;
		}
		if (modifiers) {
			range = Delta4::Attached_Range(techno, weapon, range);
		}
		if (distance <= range) {
			return index >= 0 ? index : -2;
		}
	}
	return -1;
}

} // namespace

void Read_Force_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	technoOnly = ini->ReadBool("General", "ForceWeapon.InRange.TechnoOnly", technoOnly);
	groundModifiers = ini->ReadBool("General", "ForceWeapon.InRange.ApplyRangeModifiers", groundModifiers);
	airModifiers = ini->ReadBool("General", "ForceAAWeapon.InRange.ApplyRangeModifiers", airModifiers);
}

void Read_Force_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	bool given = false;
	for (char const * key : allKeys) {
		given = given || ini->Exists(section, key);
	}
	if (!given) {
		return;
	}
	ForceKeys & keys = forces[type];
	keys.UnderEMP = ini->ReadInteger(section, "ForceWeapon.UnderEMP", keys.UnderEMP);
	Read_List(ini, section, "ForceWeapon.InRange", keys.Ground.Weapons);
	Read_List(ini, section, "ForceWeapon.InRange.Overrides", keys.Ground.Cells);
	keys.Ground.Modifiers = Read_Flag(ini, section, "ForceWeapon.InRange.ApplyRangeModifiers", keys.Ground.Modifiers);
	Read_List(ini, section, "ForceAAWeapon.InRange", keys.Air.Weapons);
	Read_List(ini, section, "ForceAAWeapon.InRange.Overrides", keys.Air.Cells);
	keys.Air.Modifiers = Read_Flag(ini, section, "ForceAAWeapon.InRange.ApplyRangeModifiers", keys.Air.Modifiers);
	keys.TechnoOnly = Read_Flag(ini, section, "ForceWeapon.InRange.TechnoOnly", keys.TechnoOnly);
	keys.Buildings = ini->ReadInteger(section, "ForceWeapon.Buildings", keys.Buildings);
	keys.Defenses = ini->ReadInteger(section, "ForceWeapon.Defenses", keys.Defenses);
	keys.Infantry = ini->ReadInteger(section, "ForceWeapon.Infantry", keys.Infantry);
	keys.NavalUnits = ini->ReadInteger(section, "ForceWeapon.Naval.Units", keys.NavalUnits);
	keys.Units = ini->ReadInteger(section, "ForceWeapon.Units", keys.Units);
	keys.Aircraft = ini->ReadInteger(section, "ForceWeapon.Aircraft", keys.Aircraft);
	keys.AirInfantry = ini->ReadInteger(section, "ForceAAWeapon.Infantry", keys.AirInfantry);
	keys.AirUnits = ini->ReadInteger(section, "ForceAAWeapon.Units", keys.AirUnits);
	keys.AirAircraft = ini->ReadInteger(section, "ForceAAWeapon.Aircraft", keys.AirAircraft);
}

int Forced_Weapon(TechnoClass const * techno, AbstractClass * target)
{
	if (forces.empty() || !In_Series() || techno == nullptr || target == nullptr) {
		return -1;
	}
	auto const found = forces.find(techno->GetTechnoType());
	if (found == forces.end()) {
		return -1;
	}
	ForceKeys const & keys = found->second;
	TechnoClass const * const victim = (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		? static_cast<TechnoClass const *>(target) : nullptr;
	bool const air = target->IsInAir();
	if (victim != nullptr && keys.UnderEMP >= 0 && victim->IsUnderEMP()) {
		return keys.UnderEMP;
	}
	bool const onlyTechnos = keys.TechnoOnly >= 0 ? keys.TechnoOnly == 1 : technoOnly;
	if (victim != nullptr || !onlyTechnos) {
		bool const useAir = air && !keys.Air.Weapons.empty();
		InRange const & list = useAir ? keys.Air : keys.Ground;
		int const modifiers = list.Modifiers;
		bool const apply = modifiers >= 0 ? modifiers == 1 : useAir ? airModifiers : groundModifiers;
		int const picked = In_Range(techno, target, list, apply);
		if (picked >= 0) {
			return picked;
		}
		if (picked == -2) {
			return -1; // the normal choice
		}
	}
	if (victim == nullptr) {
		return -1;
	}
	switch (victim->WhatAmI()) {
	case AbstractType::Building: {
		BuildingTypeClass const * const type = static_cast<BuildingClass const *>(victim)->Type;
		if (type->BuildCat == 5 && keys.Defenses >= 0) {
			return keys.Defenses;
		}
		return keys.Buildings;
	}
	case AbstractType::Infantry:
		return air && keys.AirInfantry >= 0 ? keys.AirInfantry : keys.Infantry;
	case AbstractType::Unit:
		if (air && keys.AirUnits >= 0) {
			return keys.AirUnits;
		}
		if (victim->GetTechnoType()->Naval && keys.NavalUnits >= 0) {
			return keys.NavalUnits;
		}
		return keys.Units;
	case AbstractType::Aircraft:
		return air && keys.AirAircraft >= 0 ? keys.AirAircraft : keys.Aircraft;
	default:
		return -1;
	}
}

void Reset_Force()
{
	forces.clear();
	technoOnly = true;
	groundModifiers = false;
	airModifiers = false;
}

} // namespace Delta6
} // namespace Library
