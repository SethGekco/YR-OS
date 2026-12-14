#include "library/gamma10.h"

#include "file/ccfileclass.h"
#include "graphics/motlib.h"
#include "graphics/voxlib.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "runtime/debuglog.h"
#include "techno/technoclass.h"
#include "text/stringtable.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <new>
#include <string>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 10's gunner keys (Ares 0.E,
// new/gunner); gamma10.h.

namespace Library {
namespace Gamma10 {

namespace {

char const SourceFile[] = "gamma10gunner.cpp";

// gamemd's arrays: TechnoTypeClass's Weapon, EliteWeapon and TurretWeapon,
// ObjectTypeClass's ChargerTurrets and ChargerBarrels.
int const Slots = TechnoTypeClass::MaxWeapons;
// "values above 127 are not supported" (TurretCount=).
int const MostTurrets = 127;

struct Gunner
{
	std::vector<WeaponStruct> Weapons;        // Weapon19= on (index 18 on)
	std::vector<WeaponStruct> Elites;         // EliteWeapon19= on
	std::vector<int> Turrets;                 // the IFV mapping of weapon 18 on
	std::vector<int> TurretIndex;             // WeaponTurretIndexX= from X=1; -1 unset
	std::vector<std::string> UINames;         // WeaponUINameX= from X=1; empty unset
	std::vector<VoxelStruct> ChargerTurrets;  // %sTUR18 on
	std::vector<VoxelStruct> ChargerBarrels;  // %sBARL18 on
};
std::unordered_map<TechnoTypeClass const *, Gunner> Gunners;

// What an index past a type's weapons gets (gamemd: the bytes behind the
// arrays); cleared each time it is handed out.
WeaponStruct Empty{};
VoxelStruct NoVoxel{};

Gunner * Gunner_Of(TechnoTypeClass const * type)
{
	if (type == nullptr || Gunners.empty()) {
		return nullptr;
	}
	auto const found = Gunners.find(type);
	return found != Gunners.end() ? &found->second : nullptr;
}

template<class T>
T & Slot(std::vector<T> & table, std::size_t index, T const & fill)
{
	if (table.size() <= index) {
		table.resize(index + 1, fill);
	}
	return table[index];
}

// The type's turrets as far as the library holds them.
int Turrets_Of(TechnoTypeClass const * type)
{
	return type->TurretCount < MostTurrets ? type->TurretCount : MostTurrets;
}

// <name>.VXL and <name>.HVA into `part` as ObjectTypeClass's charger
// loaders do: the old pair deleted first, the motion scaled by the body's
// first section; false when the body file is missing (no change) or a
// part did not load (both deleted).
bool Load_Pair(VoxelStruct & part, char const * name, bool & missing)
{
	char fileName[0x104];
	std::snprintf(fileName, sizeof fileName, "%s.VXL", name);
	CCFileClass bodyFile(fileName);
	missing = !bodyFile.Exists(false);
	if (missing) {
		return false;
	}
	part.Release();
	part.VXL = new (std::nothrow) VoxLib(&bodyFile, false);
	bool const bodyOk = part.VXL != nullptr && !part.VXL->Initialized;
	std::snprintf(fileName, sizeof fileName, "%s.HVA", name);
	CCFileClass motionFile(fileName);
	part.HVA = new (std::nothrow) MotLib(&motionFile);
	bool const motionOk = part.HVA != nullptr && !part.HVA->LoadedFailed;
	if (bodyOk && motionOk) {
		part.HVA->Scale(part.VXL->leaSectionTailer(0, 0)->HVAMultiplier);
		return true;
	}
	part.Release();
	return false;
}

} // namespace

bool Load_Voxel_Pair(VoxelStruct & part, char const * name, bool & missing)
{
	return Load_Pair(part, name, missing);
}

int Weapon_Cap(int count)
{
	return In_Series() && count > Slots ? Slots : count;
}

int Turret_Cap(int count)
{
	return In_Series() && count > Slots ? Slots : count;
}

int Weapon_Limit(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr || type->TurretCount <= 0) {
		return Slots;
	}
	return type->WeaponCount > Slots ? type->WeaponCount : Slots;
}

void Read_Gunner_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	int const count = type->WeaponCount;
	char key[0x40];
	char value[0x80];

	// The numbered weapons past the 18, as TechnoTypeClass's reader reads
	// the first (a type with turrets; an empty key keeps the weapon).
	if (type->TurretCount > 0 && count > Slots) {
		Gunner & gunner = Gunners[type];
		for (int i = Slots + 1; i <= count; ++i) {
			std::size_t const at = static_cast<std::size_t>(i - 1 - Slots);
			WeaponStruct & weapon = Slot(gunner.Weapons, at, WeaponStruct{});
			WeaponStruct & elite = Slot(gunner.Elites, at, WeaponStruct{});
			std::snprintf(key, sizeof key, "Weapon%d", i);
			if (ini->ReadString(section, key, "", value, sizeof value) != 0) {
				weapon.WeaponType = WeaponTypeClass::FindOrAllocate(value);
			}
			std::snprintf(key, sizeof key, "EliteWeapon%d", i);
			if (ini->ReadString(section, key, "", value, sizeof value) != 0) {
				elite.WeaponType = WeaponTypeClass::FindOrAllocate(value);
			}
		}
		// Their art, as the art reader reads the first: the elite keys
		// default to the plain weapon's values.
		CCINIClass & art = CCINIClass::INI_Art;
		char const * const image = type->ImageFile;
		for (int i = Slots + 1; i <= count; ++i) {
			std::size_t const at = static_cast<std::size_t>(i - 1 - Slots);
			WeaponStruct & weapon = gunner.Weapons[at];
			WeaponStruct & elite = gunner.Elites[at];
			CoordStruct read;
			std::snprintf(key, sizeof key, "Weapon%dFLH", i);
			weapon.FLH = art.ReadPoint3D(read, image, key, weapon.FLH);
			std::snprintf(key, sizeof key, "Weapon%dBarrelLength", i);
			weapon.BarrelLength = art.ReadInteger(image, key, weapon.BarrelLength);
			std::snprintf(key, sizeof key, "Weapon%dBarrelThickness", i);
			weapon.BarrelThickness = art.ReadInteger(image, key, weapon.BarrelThickness);
			std::snprintf(key, sizeof key, "Weapon%dTurretLocked", i);
			weapon.TurretLocked = art.ReadBool(image, key, weapon.TurretLocked);
			std::snprintf(key, sizeof key, "EliteWeapon%dFLH", i);
			elite.FLH = art.ReadPoint3D(read, image, key, weapon.FLH);
			std::snprintf(key, sizeof key, "EliteWeapon%dBarrelLength", i);
			elite.BarrelLength = art.ReadInteger(image, key, weapon.BarrelLength);
			std::snprintf(key, sizeof key, "EliteWeapon%dBarrelThickness", i);
			elite.BarrelThickness = art.ReadInteger(image, key, weapon.BarrelThickness);
			std::snprintf(key, sizeof key, "EliteWeapon%dTurretLocked", i);
			elite.TurretLocked = art.ReadBool(image, key, weapon.TurretLocked);
		}
	}

	// WeaponTurretIndexX= and WeaponUINameX=, X = 1..WeaponCount.
	for (int x = 1; x <= count; ++x) {
		std::size_t const at = static_cast<std::size_t>(x - 1);
		std::snprintf(key, sizeof key, "WeaponTurretIndex%d", x);
		if (ini->Exists(section, key)) {
			int turret = ini->ReadInteger(section, key, -1);
			if (turret < -1 || turret >= Turrets_Of(type)) {
				Debug::Log("[%s] %s=%d names no turret of the %d; ignored.\n", section, key, turret, type->TurretCount);
				turret = -1;
			}
			Slot(Gunners[type].TurretIndex, at, -1) = turret;
		}
		std::snprintf(key, sizeof key, "WeaponUIName%d", x);
		if (ini->Exists(section, key)) {
			ini->ReadString(section, key, "", value, sizeof value);
			Slot(Gunners[type].UINames, at, std::string{}) = value;
		}
	}
}

bool Map_Turret(TechnoTypeClass * type, char const * key, int turret, int weapon)
{
	if (!In_Series() || type == nullptr) {
		return false;
	}
	if (weapon == -1) {
		return true; // not given: the mapping kept
	}
	if (weapon < 0 || weapon >= Weapon_Limit(type)) {
		Debug::Log("[%s] %s=%d names no weapon of the %d; ignored.\n", type->ID, key != nullptr ? key : "",
			weapon, type->WeaponCount);
		return true;
	}
	if (turret < 0 || turret >= MostTurrets) {
		Debug::Log("[%s] the turret %d for weapon %d is not supported; ignored.\n", type->ID, turret, weapon);
		return true;
	}
	if (weapon < Slots) {
		type->TurretWeapon[weapon] = turret;
	} else {
		Slot(Gunners[type].Turrets, static_cast<std::size_t>(weapon - Slots), 0) = turret;
	}
	return true;
}

int Turret_Of(TechnoTypeClass const * type, int index)
{
	if (type == nullptr || index < 0) {
		return 0;
	}
	Gunner const * const gunner = Gunner_Of(type);
	if (gunner != nullptr && static_cast<std::size_t>(index) < gunner->TurretIndex.size()
		&& gunner->TurretIndex[static_cast<std::size_t>(index)] >= 0) {
		return gunner->TurretIndex[static_cast<std::size_t>(index)];
	}
	if (index < Slots) {
		return type->TurretWeapon[index];
	}
	std::size_t const at = static_cast<std::size_t>(index - Slots);
	return gunner != nullptr && at < gunner->Turrets.size() ? gunner->Turrets[at] : 0;
}

WeaponStruct * Extra_Weapon(TechnoTypeClass const * type, int index, bool elite)
{
	Gunner * const gunner = Gunner_Of(type);
	if (gunner != nullptr && index >= Slots) {
		std::vector<WeaponStruct> & table = elite ? gunner->Elites : gunner->Weapons;
		std::size_t const at = static_cast<std::size_t>(index - Slots);
		if (at < table.size()) {
			return &table[at];
		}
	}
	Empty = WeaponStruct{};
	return &Empty;
}

bool Load_Chargers(TechnoTypeClass const * type, char const * imageFile, bool barrels)
{
	if (!In_Series() || type == nullptr || imageFile == nullptr) {
		return true;
	}
	int const turrets = Turrets_Of(type);
	if (turrets <= Slots) {
		return true;
	}
	Gunner & gunner = Gunners[type];
	std::vector<VoxelStruct> & table = barrels ? gunner.ChargerBarrels : gunner.ChargerTurrets;
	for (int i = Slots; i < turrets; ++i) {
		char name[0x100];
		std::snprintf(name, sizeof name, barrels ? "%sBARL%d" : "%sTUR%d", imageFile, i);
		VoxelStruct & part = Slot(table, static_cast<std::size_t>(i - Slots), VoxelStruct{});
		bool missing = false;
		if (!Load_Pair(part, name, missing)) {
			if (missing && barrels) {
				continue; // a missing barrel is no failure
			}
			return false;
		}
	}
	return true;
}

void Release_Chargers(TechnoTypeClass const * type)
{
	Gunner * const gunner = Gunner_Of(type);
	if (gunner == nullptr) {
		return;
	}
	for (VoxelStruct & part : gunner->ChargerTurrets) {
		part.Release();
	}
	for (VoxelStruct & part : gunner->ChargerBarrels) {
		part.Release();
	}
}

VoxelStruct const * Charger_Turret(TechnoTypeClass const * art, int turret)
{
	if (turret < Slots || !In_Series()) {
		return &art->ChargerTurrets[turret];
	}
	Gunner const * const gunner = Gunner_Of(art);
	std::size_t const at = static_cast<std::size_t>(turret - Slots);
	return gunner != nullptr && at < gunner->ChargerTurrets.size() ? &gunner->ChargerTurrets[at] : &NoVoxel;
}

VoxelStruct const * Charger_Barrel(TechnoTypeClass const * art, int turret)
{
	if (turret < Slots || !In_Series()) {
		return &art->ChargerBarrels[turret];
	}
	Gunner const * const gunner = Gunner_Of(art);
	std::size_t const at = static_cast<std::size_t>(turret - Slots);
	return gunner != nullptr && at < gunner->ChargerBarrels.size() ? &gunner->ChargerBarrels[at] : &NoVoxel;
}

char16_t const * Weapon_UI_Name(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr) {
		return nullptr;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type == nullptr || !type->Gunner) {
		return nullptr;
	}
	Gunner const * const gunner = Gunner_Of(type);
	int const weapon = techno->CurrentWeaponNumber;
	if (gunner == nullptr || weapon < 0 || static_cast<std::size_t>(weapon) >= gunner->UINames.size()) {
		return nullptr;
	}
	std::string const & label = gunner->UINames[static_cast<std::size_t>(weapon)];
	if (label.empty()) {
		return nullptr;
	}
	return StringTable::LoadString(label.c_str(), nullptr, SourceFile, 0);
}

void Reset_Gunners()
{
	for (auto & entry : Gunners) {
		for (VoxelStruct & part : entry.second.ChargerTurrets) {
			part.Release();
		}
		for (VoxelStruct & part : entry.second.ChargerBarrels) {
			part.Release();
		}
	}
	Gunners.clear();
}

} // namespace Gamma10
} // namespace Library
