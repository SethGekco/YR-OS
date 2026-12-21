// Library Delta 1: Phobos 0.1 and 0.1.1; delta1.h.

#include "library/delta1.h"

#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "platform/stricmp.h"
#include "super/superweapontypeclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cmath>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta1 {

namespace {

struct TechnoKeys
{
	bool LowPriority = false;   // LowSelectionPriority=
	bool HideHealth = false;    // HealthBar.Hide=
	bool RememberTarget = false; // Deployed.RememberTarget=
	unsigned Owners = 1;        // PowersUp.Owner= (bits: 1 Self, 2 Ally, 4 Enemy)
	std::vector<std::string> Buildings; // PowersUp.Buildings=
};

struct WarheadKeys
{
	int Money = 0;      // TransactMoney=
	bool SpySat = false; // SpySat=
	bool BigGap = false; // BigGap=
};

std::unordered_map<TechnoTypeClass const *, TechnoKeys> Technos;
std::unordered_map<WarheadTypeClass const *, WarheadKeys> Warheads;
std::unordered_map<WeaponTypeClass const *, double> Radii; // DiskLaser.Radius=
bool Filtering = true; // RA2MD.INI [Phobos] PrioritySelectionFiltering=

// A list's entries, blanks trimmed, empty ones left out.
std::vector<std::string> Entries(char const * value)
{
	std::vector<std::string> entries;
	std::string entry;
	for (char const * c = value;; ++c) {
		if (*c == ',' || *c == '\0') {
			std::size_t const first = entry.find_first_not_of(" \t");
			std::size_t const last = entry.find_last_not_of(" \t");
			if (first != std::string::npos) {
				entries.push_back(entry.substr(first, last - first + 1));
			}
			entry.clear();
			if (*c == '\0') {
				break;
			}
		} else {
			entry += *c;
		}
	}
	return entries;
}

TechnoKeys const * Keys_Of(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr || Technos.empty()) {
		return nullptr;
	}
	auto const found = Technos.find(type);
	return found != Technos.end() ? &found->second : nullptr;
}

bool Low_Priority(ObjectClass const * object)
{
	if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return false;
	}
	TechnoKeys const * const keys = Keys_Of(object->GetTechnoType());
	return keys != nullptr && keys->LowPriority;
}

} // namespace

bool In_Series()
{
	return Delta_Series() >= 1;
}

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Technos.erase(type);
	}
	char const * const section = type->ID;
	Read_Description(type, section, ini);
	char const * const keys[] = {"LowSelectionPriority", "HealthBar.Hide", "Deployed.RememberTarget", "PowersUp.Owner",
		"PowersUp.Buildings"};
	bool any = false;
	for (char const * key : keys) {
		any = any || ini->Exists(section, key);
	}
	if (!any) {
		return;
	}
	TechnoKeys & entry = Technos[type];
	entry.LowPriority = ini->ReadBool(section, "LowSelectionPriority", entry.LowPriority);
	entry.HideHealth = ini->ReadBool(section, "HealthBar.Hide", entry.HideHealth);
	entry.RememberTarget = ini->ReadBool(section, "Deployed.RememberTarget", entry.RememberTarget);
	char value[0x800];
	if (type->WhatAmI() == AbstractType::BuildingType && ini->Exists(section, "PowersUp.Owner")) {
		ini->ReadString(section, "PowersUp.Owner", "", value, sizeof(value));
		unsigned owners = 0;
		for (std::string const & name : Entries(value)) {
			if (Platform_Stricmp(name.c_str(), "Self") == 0) {
				owners |= 1;
			} else if (Platform_Stricmp(name.c_str(), "Ally") == 0) {
				owners |= 2;
			} else if (Platform_Stricmp(name.c_str(), "Enemy") == 0) {
				owners |= 4;
			} else if (Delta_Series() >= 3) {
				// 0.3: the affected-house names.
				static struct {
					char const * Name;
					unsigned Bits;
				} const more[] = {{"none", 0}, {"owner", 1}, {"allies", 2}, {"team", 3}, {"enemies", 4}, {"all", 7}};
				for (auto const & entry : more) {
					if (Platform_Stricmp(name.c_str(), entry.Name) == 0) {
						owners |= entry.Bits;
					}
				}
			}
		}
		entry.Owners = owners;
	}
	if (type->WhatAmI() == AbstractType::BuildingType && ini->Exists(section, "PowersUp.Buildings")) {
		ini->ReadString(section, "PowersUp.Buildings", "", value, sizeof(value));
		entry.Buildings = Entries(value);
	}
}

void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Warheads.erase(warhead);
	}
	char const * const section = warhead->ID;
	if (!ini->Exists(section, "TransactMoney") && !ini->Exists(section, "SpySat") && !ini->Exists(section, "BigGap")) {
		return;
	}
	WarheadKeys & keys = Warheads[warhead];
	keys.Money = ini->ReadInteger(section, "TransactMoney", keys.Money);
	keys.SpySat = ini->ReadBool(section, "SpySat", keys.SpySat);
	keys.BigGap = ini->ReadBool(section, "BigGap", keys.BigGap);
}

void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Radii.erase(weapon);
	}
	if (ini->Exists(weapon->ID, "DiskLaser.Radius")) {
		auto const found = Radii.find(weapon);
		Radii[weapon] = ini->ReadDouble(weapon->ID, "DiskLaser.Radius",
			found != Radii.end() ? found->second : (Delta_Series() >= 3 ? 240.0 : 38.2));
	}
}

void Read_General(CCINIClass * ini)
{
	(void)ini;
	if (!In_Series()) {
		return;
	}
	Filtering = CCINIClass::INI_RA2MD.ReadBool("Phobos", "PrioritySelectionFiltering", true);
	Read_Side_Keys(ini);
}

void Read_Super_Weapon_Type(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (type != nullptr) {
		Read_Description(type, type->ID, ini);
	}
}

void Detonated(WarheadTypeClass const * warhead, CoordStruct const & coords, TechnoClass * firer)
{
	// Delta 6 (Phobos 0.5): Reveal= and CreateGap= by range.
	Delta6::Gap_Detonated(warhead, coords, firer);
	if (!In_Series() || warhead == nullptr || Warheads.empty() || firer == nullptr || firer->Owner == nullptr) {
		return;
	}
	auto const found = Warheads.find(warhead);
	if (found == Warheads.end()) {
		return;
	}
	WarheadKeys const & keys = found->second;
	HouseClass * const house = firer->Owner;
	if (keys.Money > 0) {
		house->GiveMoney(keys.Money);
	} else if (keys.Money < 0) {
		long const available = house->Available_Money();
		long const taken = -static_cast<long>(keys.Money) < available ? -static_cast<long>(keys.Money) : available;
		if (taken > 0) {
			house->TakeMoney(static_cast<int>(taken));
		}
	}
	if (keys.SpySat) {
		MapClass::Instance.Reveal(house);
	}
	if (keys.BigGap) {
		for (int i = 0; i < HouseClass::Array.Count; ++i) {
			HouseClass * const other = HouseClass::Array.Items[i];
			if (other != nullptr && other != house && !house->IsAlliedWith(other)) {
				other->ReshroudMap();
			}
		}
	}
}

CoordStruct Disk_Point(WeaponTypeClass const * weapon, CoordStruct const & point)
{
	if (!In_Series() || weapon == nullptr || Radii.empty()) {
		return point;
	}
	auto const found = Radii.find(weapon);
	if (found == Radii.end()) {
		return point;
	}
	// Delta 3 (0.3): the radius itself, in leptons (0.3 corrected the
	// factor: default 240, older radii times 2 pi).
	double const radius = Delta_Series() >= 3 ? found->second : found->second * 2.0 * 3.14159265358979323846;
	double const scale = radius / 240.0;
	return CoordStruct{static_cast<int>(std::lround(point.X * scale)), static_cast<int>(std::lround(point.Y * scale)), point.Z};
}

bool Band_Has_Normal(TacticalClass const * tactical, RectangleStruct const * rect)
{
	if (!In_Series() || !Filtering || tactical == nullptr || rect == nullptr || Technos.empty()) {
		return false;
	}
	for (int i = 0; i < tactical->SelectableCount; ++i) {
		TacticalSelectableStruct const & entry = TacticalClass::TacticalSelectables[i];
		ObjectClass * const object = entry.Object;
		if (object == nullptr || !object->IsAlive) {
			continue;
		}
		int const x = entry.X - tactical->TacticalPos.X;
		int const y = entry.Y - tactical->TacticalPos.Y;
		if (x < rect->X || x >= rect->X + rect->Width || y < rect->Y || y >= rect->Y + rect->Height) {
			continue;
		}
		HouseClass * const owner = object->GetOwningHouse();
		if (owner != nullptr && owner->IsControlledByCurrentPlayer() && object->CanBeSelected() && !Low_Priority(object)) {
			return true;
		}
	}
	return false;
}

bool Skipped(ObjectClass const * object, bool hasNormal)
{
	return hasNormal && Low_Priority(object);
}

bool Health_Bar_Hidden(TechnoClass const * techno)
{
	if (techno == nullptr) {
		return false;
	}
	TechnoKeys const * const keys = Keys_Of(techno->GetTechnoType());
	return keys != nullptr && keys->HideHealth;
}

bool Remember_Target(TechnoTypeClass const * type)
{
	// Delta 2 (Phobos 0.2): always on, the key gone.
	if (Delta_Series() >= 2) {
		return type != nullptr;
	}
	TechnoKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->RememberTarget;
}

bool Debris_Shadow(AnimTypeClass const * type)
{
	if (Delta4::In_Series()) {
		return Delta4::Extra_Shadow(type); // Phobos 0.4's ExtraShadow=
	}
	return !In_Series() || type == nullptr || type->Shadow;
}

bool Upgrade_Owner(BuildingTypeClass const * upgrade, HouseClass const * house, HouseClass const * owner)
{
	TechnoKeys const * const keys = In_Series() ? Keys_Of(upgrade) : nullptr;
	unsigned const owners = keys != nullptr ? keys->Owners : 1u;
	if (house == owner) {
		return (owners & 1) != 0;
	}
	// gamemd's own test (the same house) unless Ally or Enemy is allowed.
	if (house == nullptr || owner == nullptr || (owners & 6u) == 0) {
		return false;
	}
	return (owners & (house->IsAlliedWith(owner) ? 2u : 4u)) != 0;
}

bool Upgrade_Fits(BuildingTypeClass const * upgrade, BuildingTypeClass const * building)
{
	if (upgrade == nullptr || building == nullptr) {
		return false;
	}
	TechnoKeys const * const keys = Keys_Of(upgrade);
	if (keys != nullptr && !keys->Buildings.empty()) {
		for (std::string const & name : keys->Buildings) {
			if (Platform_Stricmp(name.c_str(), building->ID) == 0) {
				return true;
			}
		}
		return false;
	}
	return Platform_Stricmp(upgrade->PowersUpBuilding, building->ID) == 0;
}

void Upgrade_Placed(BuildingClass const * upgrade, BuildingClass * target)
{
	if (!In_Series() || upgrade == nullptr || target == nullptr || target->Owner == nullptr || target->Owner == upgrade->Owner) {
		return;
	}
	HouseClass * const house = target->Owner;
	house->RecheckRadar = true;
	house->RecheckPower = true;
	house->AISupers();
	house->RecheckTechTree = true;
	if (upgrade->Type->IsThreatRatingNode) {
		house->AcquiredThreatNode();
	}
}

void Reset()
{
	Technos.clear();
	Warheads.clear();
	Radii.clear();
	Filtering = true;
	Reset_Deploy();
	Reset_UI();
	Reset_Media();
}

} // namespace Delta1
} // namespace Library
