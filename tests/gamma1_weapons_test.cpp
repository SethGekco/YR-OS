// Library Gamma 1 (Ares 0.1), part h1: the [WeaponTypes] section, and the
// superweapons' SpyPlane.Count= and Nuke.Sound=.

#include "w10a_world.h"

#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

void TestWeaponList()
{
	CCINIClass ini;
	ini.WriteString("WeaponTypes", "1", "G1SHRAP");
	ini.WriteString("WeaponTypes", "2", "G1SHRAP"); // twice: one weapon
	ini.WriteString("WeaponTypes", "3", "G1NOVA");
	Library::Clear();
	Library::Select(Library::Id::Beta3);
	Library::Read_General(&ini);
	Check("beta3: not read", WeaponTypeClass::FindIndex("G1SHRAP") == -1);
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	int const before = WeaponTypeClass::Array.Count;
	Library::Read_General(&ini);
	Check("each listed weapon made once", WeaponTypeClass::FindIndex("G1SHRAP") != -1
		&& WeaponTypeClass::FindIndex("G1NOVA") != -1 && WeaponTypeClass::Array.Count == before + 2);
	Library::Clear();
}

void TestSupers()
{
	SuperWeaponTypeClass & spy = *new SuperWeaponTypeClass; // kept, as the other tests' types
	std::strcpy(spy.ID, "G1SPY");
	SuperWeaponTypeClass & nuke = *new SuperWeaponTypeClass;
	std::strcpy(nuke.ID, "G1NUKE");
	SuperWeaponTypeClass & plain = *new SuperWeaponTypeClass;
	std::strcpy(plain.ID, "G1PLAIN");
	// The sounds' names are kept and answered only with the audio system
	// started.
	int const savedStarted = AudioController::SystemStarted;
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	VocClass::TrackedList.InitHead();
	VocClass * const siren = new VocClass("G1SIREN"); // never deleted
	int const sirenIndex = VocClass::IndexOf(siren);
	CCINIClass ini;
	ini.WriteString("G1SPY", "SpyPlane.Count", "3");
	ini.WriteString("G1NUKE", "Nuke.Sound", "G1SIREN");
	ini.WriteString("G1PLAIN", "Nuke.Sound", "G1NOSUCH");

	Library::Clear();
	Check("not chosen: gamemd's", Library::Gamma1::Spy_Plane_Count(&spy) == -1
		&& Library::Gamma1::Nuke_Sound(&nuke, 7) == 7);
	Library::Select(Library::Id::Gamma1);
	Library::Read_Super_Weapon_Type(&spy, &ini);
	Library::Read_Super_Weapon_Type(&nuke, &ini);
	Library::Read_Super_Weapon_Type(&plain, &ini);
	Check("spy planes: the weapon's number", Library::Gamma1::Spy_Plane_Count(&spy) == 3);
	Check("spy planes: one without the key", Library::Gamma1::Spy_Plane_Count(&nuke) == 1);
	Check("siren: the weapon's", sirenIndex != -1 && Library::Gamma1::Nuke_Sound(&nuke, 7) == sirenIndex);
	Check("siren: DigSound without the key", Library::Gamma1::Nuke_Sound(&spy, 7) == 7);
	Check("siren: a name that is no sound, none", Library::Gamma1::Nuke_Sound(&plain, 7) == -1);
	CCINIClass map;
	map.WriteString("G1SPY", "Name", "kept");
	Library::Read_Super_Weapon_Type(&spy, &map);
	Check("a later read without the key keeps it", Library::Gamma1::Spy_Plane_Count(&spy) == 3);
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Check("cleared: the defaults", Library::Gamma1::Spy_Plane_Count(&spy) == 1
		&& Library::Gamma1::Nuke_Sound(&nuke, 7) == 7);
	Library::Clear();
	AudioController::SystemStarted = savedStarted;
}

} // namespace

int main()
{
	static World world;
	TestWeaponList();
	TestSupers();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
