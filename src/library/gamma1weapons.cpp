#include "library/gamma1.h"

#include "audio/vocclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"
#include "types/weapontypeclass.h"

#include <string>
#include <unordered_map>

// Not game functions: library Gamma 1's [WeaponTypes] section and the
// superweapons' SpyPlane.Count= and Nuke.Sound= (the manual's Type 2
// fixes "SpyPlane.Count Decoupled From AllyParaDropNum" and "DigSound");
// gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

struct SuperKeys
{
	int SpyPlanes = 1;  // SpyPlane.Count=
	int NukeSound = -2; // Nuke.Sound= (-2 none; -1 a name that is no sound)
};
std::unordered_map<std::string, SuperKeys> Supers; // by the weapon's ID, upper case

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

SuperKeys const * Keys_Of(SuperWeaponTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return nullptr;
	}
	auto const found = Supers.find(Upper(type->ID));
	return found != Supers.end() ? &found->second : nullptr;
}

} // namespace

void Read_Weapon_List(CCINIClass * ini)
{
	if (ini == nullptr) {
		return;
	}
	static char const Section[] = "WeaponTypes";
	int const count = ini->GetKeyCount(Section);
	for (int i = 0; i < count; ++i) {
		char name[0x20];
		if (ini->ReadString(Section, ini->GetKeyName(Section, i), "", name, sizeof(name)) != 0) {
			WeaponTypeClass::FindOrAllocate(name);
		}
	}
}

void Read_Super_Weapon_Keys(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr) {
		return;
	}
	SuperKeys & keys = Supers[Upper(type->ID)];
	keys.SpyPlanes = ini->ReadInteger(type->ID, "SpyPlane.Count", keys.SpyPlanes);
	char value[0x40];
	// Gamma 2 (0.2): named SW.ActivationSound.
	char const * const sound = Gamma_Series() >= 2 ? "SW.ActivationSound" : "Nuke.Sound";
	if (ini->ReadString(type->ID, sound, "", value, sizeof(value)) != 0) {
		keys.NukeSound = VocClass::FindIndex(value);
	}
}

int Spy_Plane_Count(SuperWeaponTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return -1;
	}
	SuperKeys const * const keys = Keys_Of(type);
	int const count = keys != nullptr ? keys->SpyPlanes : 1;
	return count > 0 ? count : 0;
}

int Nuke_Sound(SuperWeaponTypeClass const * type, int sound)
{
	SuperKeys const * const keys = Keys_Of(type);
	// Gamma 6: rulesmd.ini's DigSound in series 1 to 5.
	return keys != nullptr && keys->NukeSound != -2 ? keys->NukeSound : Gamma6::First_Int(Gamma6::FirstDigSound, sound);
}

void Reset_Weapons()
{
	Supers.clear();
}

} // namespace Gamma1
} // namespace Library
