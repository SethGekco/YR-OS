// Library Alpha 6 (RockPatch 1.08 SE, docs/LIBRARIES.md) as
// src/library/alpha6.cpp models it: the series, a Dominator clone's
// ActivateSound= in DomActivateSound='s place and [MenuColors] listed
// whole. The Dominator clones' catch is in w12a_psydomfire_test.
#include "w10a_world.h"

#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/alpha6.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"
#include "ui/gdlgsupp.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

void TestSeries()
{
	Library::Clear();
	Check("name and find", std::strcmp(Library::Name(Library::Id::Alpha6), "Alpha6") == 0
		&& Library::Find("ALPHA6") == Library::Id::Alpha6);
	Library::Select(Library::Id::Alpha5);
	Library::Select(Library::Id::Alpha6);
	Check("Alpha6 replaces Alpha5: series 6", Library::Alpha_Series() == 6 && !Library::Active(Library::Id::Alpha5)
		&& Library::Alpha6::Sound_Renamed());
	Library::Clear();
	Library::Select(Library::Id::Alpha5);
	Check("alpha5: DomActivateSound still", !Library::Alpha6::Sound_Renamed());
	Library::Clear();
}

void TestActivateSound()
{
	// The sounds' names are kept only with the audio system started.
	int const savedStarted = AudioController::SystemStarted;
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	VocClass::TrackedList.InitHead();
	VocClass * const old = new VocClass("A6OLDSOUND"); // never deleted
	VocClass * const renamed = new VocClass("A6NEWSOUND");
	int const oldIndex = VocClass::IndexOf(old);
	int const newIndex = VocClass::IndexOf(renamed);
	SuperWeaponTypeClass * const type = new SuperWeaponTypeClass("A6DOM"); // never deleted
	CCINIClass ini;
	ini.WriteString("A6DOM", "Type", "NewDominator");
	ini.WriteString("A6DOM", "DomActivateSound", "A6OLDSOUND");
	ini.WriteString("A6DOM", "ActivateSound", "A6NEWSOUND");
	Library::Clear();
	Library::Select(Library::Id::Alpha5);
	Library::Read_Super_Weapon_Type(type, &ini);
	Check("alpha5: DomActivateSound", oldIndex >= 0 && Library::Alpha2::Dominator_Activate_Sound(type, -1) == oldIndex);
	Library::Clear();
	Library::Select(Library::Id::Alpha6);
	Library::Read_Super_Weapon_Type(type, &ini);
	Check("alpha6: ActivateSound", newIndex >= 0 && Library::Alpha2::Dominator_Activate_Sound(type, -1) == newIndex);
	SuperWeaponTypeClass * const other = new SuperWeaponTypeClass("A6DOM2");
	CCINIClass second;
	second.WriteString("A6DOM2", "Type", "NewDominator");
	second.WriteString("A6DOM2", "DomActivateSound", "A6OLDSOUND");
	Library::Read_Super_Weapon_Type(other, &second);
	Check("alpha6: DomActivateSound no longer read", Library::Alpha2::Dominator_Activate_Sound(other, -1) == -1);
	Library::Clear();
	AudioController::SystemStarted = savedStarted;
}

void TestMenuColors()
{
	CCINIClass one;
	one.WriteString("MenuColors", "1", "10,20,30");
	Library::Clear();
	Library::Select(Library::Id::Alpha5);
	Library::Read_General(&one);
	Check("alpha5: one entry changes one colour", GDlgSupp::ColorValues[0] == (10 | 20 << 8 | 30 << 16)
		&& GDlgSupp::ColorValues[1] == 0x1919FF);
	Library::Clear();
	Library::Select(Library::Id::Alpha6);
	Library::Read_General(&one);
	Check("alpha6: the entries left out black", GDlgSupp::ColorValues[0] == (10 | 20 << 8 | 30 << 16)
		&& GDlgSupp::ColorValues[1] == 0 && GDlgSupp::ColorValues[7] == 0);
	Library::Clear();
	Check("cleared: the executable's again", GDlgSupp::ColorValues[0] == 0x0DE2DD && GDlgSupp::ColorValues[1] == 0x1919FF);
}

void TestCatchablePassThrough()
{
	Library::Clear();
	Library::Select(Library::Id::Alpha6);
	Library::Alpha6::Note_Dominator(nullptr);
	Check("the original's run: gamemd's answer", Library::Alpha6::Dominator_Catchable(nullptr, true)
		&& !Library::Alpha6::Dominator_Catchable(nullptr, false));
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestSeries();
	TestActivateSound();
	TestMenuColors();
	TestCatchablePassThrough();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
