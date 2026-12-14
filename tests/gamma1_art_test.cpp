// Library Gamma 1 (Ares 0.1), part n: IsCow=, IsDesolator=, Gunner=yes
// vehicles' IFV keys, Insignia.*=, Parachute.Anim=, AlternateTheaterArt=,
// [Art] CameoPalette= and [SuperWeapon] SidebarPalette=.

#include "w10a_world.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

World * worldPointer = nullptr;

void TestKinds()
{
	InfantryTypeClass & cow = *new InfantryTypeClass("COW"); // kept: registered
	InfantryTypeClass & goat = *new InfantryTypeClass("G1ARTGOAT");
	InfantryTypeClass & soldier = *new InfantryTypeClass("G1ARTSOLDIER");
	UnitTypeClass & ifv = *new UnitTypeClass("G1ARTIFV");
	ifv.Gunner = true;
	UnitTypeClass & tank = *new UnitTypeClass("G1ARTTANK");
	CCINIClass ini;
	ini.WriteString("COW", "IsCow", "no");
	ini.WriteString("G1ARTGOAT", "IsCow", "yes");
	ini.WriteString("G1ARTGOAT", "IsDesolator", "yes");

	Library::Clear();
	Library::Gamma1::Read_Art_Keys(&cow, &ini);
	Check("gamemd: the name decides", Library::Gamma1::Is_Cow(&cow, true) && !Library::Gamma1::Is_Cow(&goat, false)
		&& !Library::Gamma1::Gunner_Reads_IFV(&ifv));
	Library::Select(Library::Id::Gamma1);
	for (InfantryTypeClass * const type : {&cow, &goat, &soldier}) {
		Library::Gamma1::Read_Art_Keys(type, &ini);
	}
	Check("IsCow=no on the cow", !Library::Gamma1::Is_Cow(&cow, true));
	Check("IsCow=yes on another", Library::Gamma1::Is_Cow(&goat, false));
	Check("IsDesolator=yes", Library::Gamma1::Is_Desolator(&goat, false));
	Check("no key: the name decides", !Library::Gamma1::Is_Cow(&soldier, false)
		&& Library::Gamma1::Is_Desolator(&soldier, true));
	Check("a gunner reads the IFV keys", Library::Gamma1::Gunner_Reads_IFV(&ifv)
		&& !Library::Gamma1::Gunner_Reads_IFV(&tank));
	Library::Clear();
	Check("cleared: the name again", Library::Gamma1::Is_Cow(&cow, true));
}

void TestParachuteAndPalettes()
{
	AnimTypeClass & canopy = *new AnimTypeClass("G1ARTCANOPY"); // kept: registered
	AnimTypeClass & standard = *new AnimTypeClass("G1ARTPARACH");
	BuildingTypeClass & crate = *new BuildingTypeClass("G1ARTCRATE");
	BuildingTypeClass & plain = *new BuildingTypeClass("G1ARTPLAIN");
	std::strcpy(crate.ImageFile, "G1ARTCRATEART");
	SuperWeaponTypeClass & storm = *new SuperWeaponTypeClass("G1ARTSTORM");
	CCINIClass ini;
	ini.WriteString("G1ARTCRATE", "Parachute.Anim", "G1ARTCANOPY");
	ini.WriteString("G1ARTCRATE", "Insignia.Elite", "G1ARTNOSUCHSHAPE");
	ini.WriteString("G1ARTSTORM", "SidebarPalette", "G1ARTNOSUCH.PAL");
	CCINIClass::INI_Art.WriteString("G1ARTCRATEART", "CameoPalette", "G1ARTNOSUCH.PAL");

	FakeBuilding dropped;
	dropped.Type = &crate;
	FakeBuilding other;
	other.Type = &plain;

	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Read_Art_Keys(&crate, &ini);
	Library::Gamma1::Read_Art_Keys(&plain, &ini);
	Library::Gamma1::Read_Sidebar_Palette(&storm, &ini);
	Check("Parachute.Anim=", Library::Gamma1::Parachute_Anim(&dropped, &standard) == &canopy);
	Check("no key: the rules' canopy", Library::Gamma1::Parachute_Anim(&other, &standard) == &standard);
	Check("an insignia no archive holds: gamemd's chevron",
		!Library::Gamma1::Draw_Insignia(&dropped, nullptr, nullptr));
	ConvertClass * const fallback = reinterpret_cast<ConvertClass *>(&ini); // only compared
	Check("a palette no file holds: cameo.pal", Library::Gamma1::Cameo_Palette(&crate, nullptr, fallback) == fallback);
	Check("a super weapon's: cameo.pal", Library::Gamma1::Cameo_Palette(nullptr, storm.SidebarImage, fallback) == fallback);
	Library::Clear();
	Check("cleared: the rules' canopy", Library::Gamma1::Parachute_Anim(&dropped, &standard) == &standard);
	Retire(dropped);
	Retire(other);
}

void TestTheaterArt()
{
	World & world = *worldPointer;
	int const oldTheater = world.Scenario.Theater;
	CCINIClass * const oldRules = CCINIClass::INI_Rules;
	CCINIClass rules;
	CCINIClass::INI_Rules = &rules;
	rules.WriteString("G1JUNK", "AlternateTheaterArt", "yes");
	CCINIClass::INI_Art.WriteString("G1JUNKA", "Sequence", "G1JUNKSEQ");
	CCINIClass::INI_Art.WriteString("G1JUNK", "Sequence", "G1JUNKSEQ");
	UnitTypeClass & junk = *new UnitTypeClass("G1JUNK"); // kept
	UnitTypeClass & plain = *new UnitTypeClass("G1JUNKPLAIN");
	std::strcpy(plain.ImageFile, "G1JUNK");

	Library::Clear();
	world.Scenario.Theater = 1; // snow
	Library::Gamma1::Theater_Art(&junk);
	Check("gamemd: the image as it is", std::strcmp(junk.ImageFile, "G1JUNK") == 0);
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Theater_Art(&junk);
	Check("gamma1: not before 0.2", std::strcmp(junk.ImageFile, "G1JUNK") == 0);
	Library::Select(Library::Id::Gamma2);
	Library::Gamma1::Theater_Art(&junk);
	Check("snow: the A section", std::strcmp(junk.ImageFile, "G1JUNKA") == 0);
	Library::Gamma1::Theater_Art(&junk);
	Check("again: not twice", std::strcmp(junk.ImageFile, "G1JUNKA") == 0);
	world.Scenario.Theater = 3; // desert: no D section
	Library::Gamma1::Theater_Art(&junk);
	Check("desert without its section: the image's own", std::strcmp(junk.ImageFile, "G1JUNK") == 0);
	Library::Gamma1::Theater_Art(&plain);
	Check("without the key: untouched", std::strcmp(plain.ImageFile, "G1JUNK") == 0);
	world.Scenario.Theater = 1;
	std::strcpy(junk.ImageFile, "G1JUNK"); // read again from the rules
	Library::Gamma1::Theater_Art(&junk);
	Check("read again: from the image read", std::strcmp(junk.ImageFile, "G1JUNKA") == 0);
	Library::Clear();

	CCINIClass::INI_Rules = oldRules;
	world.Scenario.Theater = oldTheater;
}

} // namespace

int main()
{
	static World world;
	worldPointer = &world;
	TestKinds();
	TestParachuteAndPalettes();
	TestTheaterArt();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
