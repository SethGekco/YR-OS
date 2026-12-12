// Library Alpha 5 (RockPatch 1.08, docs/LIBRARIES.md) as
// src/library/alpha5.cpp models it: the series and its renames,
// [NewInfDeaths] withdrawn, InfDeathAnim= read, DontSayUnitLost= and
// ScreenshotFileName=. The infantry deaths themselves are in
// w20l_inf_damage_test.
#include "w10a_world.h"

#include "animtype/animtypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha1.h"
#include "library/alpha2.h"
#include "library/alpha4.h"
#include "library/alpha5.h"
#include "library/library.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "super/superweapontypeclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <string>

using namespace W10a;

namespace {

void TestSeries()
{
	Library::Clear();
	Check("name and find", std::strcmp(Library::Name(Library::Id::Alpha5), "Alpha5") == 0
		&& Library::Find("ALPHA5") == Library::Id::Alpha5);
	Library::Select(Library::Id::Alpha4);
	Library::Select(Library::Id::Alpha5);
	Check("Alpha5 replaces Alpha4: series 5", Library::Alpha_Series() == 5 && !Library::Active(Library::Id::Alpha4)
		&& Library::Alpha5::Renamed());
	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Check("alpha4: the old names", !Library::Alpha5::Renamed());
	Library::Clear();
}

// A clone's lighting as Start_Dominator puts it in force.
int Clone_Red(SuperWeaponTypeClass const * type)
{
	Library::Alpha2::Start_Dominator(type);
	LightingStruct const * const light = Library::Alpha2::Dominator_Lighting();
	int const red = light != nullptr ? light->Tint.Red : -1;
	Library::Alpha2::Start_Dominator(nullptr);
	return red;
}

void TestRenames()
{
	SuperWeaponTypeClass * const type = new SuperWeaponTypeClass("A5DOM"); // never deleted
	CCINIClass ini;
	ini.WriteString("A5DOM", "Type", "NewDominator");
	ini.WriteString("A5DOM", "DomRed", "40");
	ini.WriteString("A5DOM", "LightRed", "70");
	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Library::Read_Super_Weapon_Type(type, &ini);
	Check("alpha4: DomRed", Library::Alpha2::Is_Dominator_Clone(type) && Clone_Red(type) == 40);
	Library::Clear();
	Library::Select(Library::Id::Alpha5);
	Library::Read_Super_Weapon_Type(type, &ini);
	Check("alpha5: LightRed", Library::Alpha2::Is_Dominator_Clone(type) && Clone_Red(type) == 70);

	// UseRadColor is IsCustomColor.
	WeaponTypeClass * const old = new WeaponTypeClass; // never deleted
	WeaponTypeClass * const renamed = new WeaponTypeClass;
	std::strcpy(old->ID, "A5OLDCOLOR");
	std::strcpy(renamed->ID, "A5NEWCOLOR");
	ini.WriteString("A5OLDCOLOR", "RadColor", "1,2,3");
	ini.WriteString("A5OLDCOLOR", "UseRadColor", "yes");
	ini.WriteString("A5NEWCOLOR", "RadColor", "4,5,6");
	ini.WriteString("A5NEWCOLOR", "IsCustomColor", "yes");
	Library::Read_Weapon_Type(old, &ini);
	Library::Read_Weapon_Type(renamed, &ini);
	ColorStruct color{};
	Check("alpha5: UseRadColor no longer read", !Library::Alpha4::Rad_Color(old, &color));
	Check("alpha5: IsCustomColor", Library::Alpha4::Rad_Color(renamed, &color) && color.R == 4 && color.G == 5
		&& color.B == 6);
	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Library::Read_Weapon_Type(old, &ini);
	Library::Read_Weapon_Type(renamed, &ini);
	Check("alpha4: UseRadColor, not IsCustomColor", Library::Alpha4::Rad_Color(old, &color) && color.R == 1
		&& !Library::Alpha4::Rad_Color(renamed, &color));
	Library::Clear();
}

void TestInfDeathAnim()
{
	static AnimTypeClass own("A5DEATH");
	WarheadTypeClass * const warhead = WarheadTypeClass::FindOrAllocate("A5WH");
	WarheadTypeClass * const plain = WarheadTypeClass::FindOrAllocate("A5PLAINWH");
	warhead->InfDeath = 2;
	plain->InfDeath = 2;
	CCINIClass ini;
	ini.WriteString("A5WH", "InfDeathAnim", "A5DEATH");
	ini.WriteString("NewInfDeaths", "1", "A5DEATH");
	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Library::Read_General(&ini);
	Library::Read_Warhead_Type(warhead, &ini);
	Check("alpha4: no InfDeathAnim, the list", Library::Alpha5::Inf_Death_Anim(warhead, 2) == nullptr
		&& Library::Alpha1::New_Infantry_Death(101) == &own);
	Library::Clear();
	Library::Select(Library::Id::Alpha5);
	Library::Read_General(&ini);
	Library::Read_Warhead_Type(warhead, &ini);
	Library::Read_Warhead_Type(plain, &ini);
	Check("alpha5: the list withdrawn", Library::Alpha1::New_Infantry_Death(101) == nullptr
		&& Library::Alpha1::New_Infantry_Mutation(11) == nullptr);
	Check("alpha5: the warhead's own", Library::Alpha5::Inf_Death_Anim(warhead, 2) == &own);
	Check("alpha5: a death changed from InfDeath keeps gamemd's", Library::Alpha5::Inf_Death_Anim(warhead, 3) == nullptr);
	Check("alpha5: none given, none", Library::Alpha5::Inf_Death_Anim(plain, 2) == nullptr
		&& Library::Alpha5::Inf_Death_Anim(nullptr, 2) == nullptr);
	Library::Clear();
	Check("cleared: none", Library::Alpha5::Inf_Death_Anim(warhead, 2) == nullptr);
}

void TestUnitLost()
{
	UnitTypeClass * const quiet = GameNew<UnitTypeClass>("A5QUIET");
	UnitTypeClass * const loud = GameNew<UnitTypeClass>("A5LOUD");
	CCINIClass ini;
	ini.WriteString("A5QUIET", "DontSayUnitLost", "yes");
	ini.WriteString("A5LOUD", "DontSayUnitLost", "no");
	Library::Clear();
	Library::Select(Library::Id::Alpha5);
	Library::Read_Techno_Type(quiet, &ini);
	Library::Read_Techno_Type(loud, &ini);
	Check("alpha5: DontSayUnitLost", Library::Alpha5::Dont_Say_Unit_Lost(quiet)
		&& !Library::Alpha5::Dont_Say_Unit_Lost(loud) && !Library::Alpha5::Dont_Say_Unit_Lost(nullptr));
	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Library::Read_Techno_Type(quiet, &ini);
	Check("alpha4: not read", !Library::Alpha5::Dont_Say_Unit_Lost(quiet));
	Library::Clear();
}

bool Named(char const * form, int number, char const * expected)
{
	CCINIClass ini;
	if (form != nullptr) {
		ini.WriteString("General", "ScreenshotFileName", form);
	}
	Library::Alpha5::Reset();
	Library::Alpha5::Read_General(&ini);
	char name[0x80] = "";
	bool const named = Library::Alpha5::Screenshot_Name(name, sizeof(name), number);
	if (expected == nullptr) {
		return !named;
	}
	return named && std::strcmp(name, expected) == 0;
}

void TestScreenshots()
{
	Library::Clear();
	Library::Select(Library::Id::Alpha5);
	Check("the help's example", Named("test%02d.pcx", 3, "test03.pcx"));
	Check("a subfolder", Named("MyScreenshots\\shot%04d.pcx", 12, "MyScreenshots\\shot0012.pcx"));
	Check("a percent sign and flags", Named("100%%_%-3d.pcx", 7, "100%_7  .pcx"));
	Check("not given: gamemd's", Named(nullptr, 1, nullptr));
	Check("no number: gamemd's", Named("shot.pcx", 1, nullptr));
	Check("two numbers: gamemd's", Named("a%db%d.pcx", 1, nullptr));
	Check("another conversion: gamemd's", Named("%s%d.pcx", 1, nullptr) && Named("%x.pcx", 1, nullptr)
		&& Named("shot%", 1, nullptr));
	Check("longer than the buffer: gamemd's", Named((std::string(120, 'a') + "%04d.pcx").c_str(), 1, nullptr));
	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Check("alpha4: gamemd's", Named("test%02d.pcx", 3, nullptr));
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestSeries();
	TestRenames();
	TestInfDeathAnim();
	TestUnitLost();
	TestScreenshots();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
