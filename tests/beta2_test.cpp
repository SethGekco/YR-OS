// Library Beta 2 (NPatch SE): its series; [MenuColors] deprecated for
// [UISettings] UseDropDownColors with [Colors] MPC01 to MPC16;
// Prerequisite2=.

#include "w10a_world.h"

#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "file/filesystem.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha7.h"
#include "library/beta1.h"
#include "library/beta2.h"
#include "library/library.h"
#include "runtime/color.h"
#include "session/sessionclass.h"
#include "ui/gdlgsupp.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <memory>

using namespace W10a;

namespace {

void TestChoosing()
{
	Library::Clear();
	Library::Select(Library::Id::Beta2);
	Check("beta2: series 2, reads as Alpha 8", Library::Beta_Series() == 2 && Library::Alpha_Series() == 8
		&& Library::Beta1::In_Series() && Library::Beta2::In_Series());
	Library::Select(Library::Id::Alpha3);
	Check("an Alpha chosen with it gives way", Library::Alpha_Series() == 8);
	Library::Select(Library::Id::Beta1);
	Check("Beta 1 chosen: replaces it", Library::Beta_Series() == 1 && !Library::Beta2::In_Series()
		&& Library::Active(Library::Id::Beta1) && !Library::Active(Library::Id::Beta2));
	Check("named Beta2", Library::Find("Beta2") == Library::Id::Beta2
		&& std::strcmp(Library::Name(Library::Id::Beta2), "Beta2") == 0);
	Library::Clear();
	Check("cleared: none", Library::Beta_Series() == 0 && !Library::Beta2::In_Series()
		&& Library::Beta2::Use_New_Main_Menu() == false);
}

void TestMenuColors()
{
	int const gold = GDlgSupp::ColorValues[0];
	CCINIClass ini;
	ini.WriteString("MenuColors", "1", "1,2,3");

	Library::Clear();
	Library::Select(Library::Id::Beta1);
	Library::Read_General(&ini);
	Check("beta1: [MenuColors] read", GDlgSupp::ColorValues[0] == (1 | 2 << 8 | 3 << 16));
	Library::Clear();
	Check("beta1 cleared: gamemd's", GDlgSupp::ColorValues[0] == gold);

	Library::Select(Library::Id::Beta2);
	Library::Read_General(&ini);
	Check("beta2: [MenuColors] deprecated", GDlgSupp::ColorValues[0] == gold);
	Check("beta2: the new main menu by default", Library::Beta2::Use_New_Main_Menu());
	Library::Clear();
}

int Rgb(HsvColor const & hsv)
{
	ColorStruct rgb;
	hsv.ToRgb(&rgb);
	return rgb.R | (rgb.G << 8) | (rgb.B << 16);
}

void TestDropDownColors()
{
	BSurface screen(1, 1, 2, nullptr);
	Surface * const savedPrimary = ScreenSurface::Primary;
	ScreenSurface::Primary = &screen;
	int const before = ColorScheme::Array.Count;
	// [Colors] MPC01, MPC09, MPC10, MPC12 (MPC11 missing: MPC12 not had).
	char const * const names[4] = {"MPC01", "MPC09", "MPC10", "MPC12"};
	HsvColor const colors[4] = {{0, 255, 255}, {0, 0, 128}, {80, 255, 255}, {160, 255, 255}};
	for (int index = 0; index < 4; ++index) {
		ColorStruct const base{colors[index].Hue, colors[index].Saturation, colors[index].Value};
		ColorScheme::FindByName(names[index], base, FileSystem::UnitPalette, FileSystem::TEMPERAT_PAL, 1);
		ColorScheme::FindByName(names[index], base, FileSystem::UnitPalette, FileSystem::TEMPERAT_PAL, 53);
	}
	int const values[9] = {GDlgSupp::ColorValues[0], GDlgSupp::ColorValues[1], GDlgSupp::ColorValues[2],
		GDlgSupp::ColorValues[3], GDlgSupp::ColorValues[4], GDlgSupp::ColorValues[5], GDlgSupp::ColorValues[6],
		GDlgSupp::ColorValues[7], GDlgSupp::ColorValues[8]};
	CCINIClass on;
	on.WriteString("UISettings", "UseDropDownColors", "yes");

	Library::Clear();
	Library::Select(Library::Id::Beta1);
	Library::Read_General(&on);
	Check("beta1: UseDropDownColors not read", GDlgSupp::ColorValues[0] == values[0]
		&& !Library::Beta2::Use_Drop_Down_Colors());

	Library::Clear();
	Library::Select(Library::Id::Beta2);
	CCINIClass off;
	Library::Read_General(&off);
	Check("beta2, off: gamemd's colours", GDlgSupp::ColorValues[0] == values[0]
		&& Library::Alpha7::Extra_Colors() == 0);
	int scheme = -1;
	Check("beta2, off: the remap table's scheme", !Library::Beta2::Drop_Down_Scheme(0, &scheme));

	Library::Read_General(&on);
	Check("beta2: MPC01 the first colour", Library::Beta2::Use_Drop_Down_Colors()
		&& GDlgSupp::ColorValues[0] == Rgb(colors[0]));
	Check("beta2: MPC02 not given: gamemd's", GDlgSupp::ColorValues[1] == values[1]);
	Check("beta2: MPC09 the observer's", GDlgSupp::ColorValues[8] == Rgb(colors[1]));
	int value = 0;
	Check("beta2: MPC10 the tenth, MPC12 after a gap not had", Library::Alpha7::Extra_Colors() == 1
		&& Library::Alpha7::Extra_Color_Value(9, &value) && value == Rgb(colors[2]));
	Check("beta2: colour 0's scheme MPC01's", Library::Alpha7::Color_Scheme(0, &scheme)
		&& scheme == ColorScheme::FindIndex("MPC01", 53));
	Check("beta2: colour 9's MPC10's", Library::Alpha7::Color_Scheme(9, &scheme)
		&& scheme == ColorScheme::FindIndex("MPC10", 53));
	Check("beta2: random's the observer's", Library::Alpha7::Color_Scheme(-2, &scheme)
		&& scheme == ColorScheme::FindIndex("MPC09", 53));
	CCINIClass menu;
	menu.WriteString("MenuColors", "1", "1,2,3");
	Library::Read_General(&menu);
	Check("beta2: [MenuColors] over them: not read", GDlgSupp::ColorValues[0] == Rgb(colors[0]));

	Library::Clear();
	Check("cleared: gamemd's colours back", GDlgSupp::ColorValues[0] == values[0]
		&& GDlgSupp::ColorValues[8] == values[8] && Library::Alpha7::Extra_Colors() == 0);

	while (ColorScheme::Array.Count > before) {
		delete ColorScheme::Array.Items[ColorScheme::Array.Count - 1];
	}
	ScreenSurface::Primary = savedPrimary;
}

void Set(CounterClass & counter, int index, int value)
{
	counter.GetItemCount(index); // grows it
	counter.Items[index] = value;
}

void TestPrerequisite2()
{
	int const oldMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 5; // a skirmish
	char const * const names[4] = {"B2WEAP", "B2NWEAP", "B2NTECH", "B2YTECH"};
	BuildingTypeClass * buildings[4];
	for (int index = 0; index < 4; ++index) {
		buildings[index] = new BuildingTypeClass; // kept: types outlive the arrays they are lent to
		std::strcpy(buildings[index]->ID, names[index]);
		buildings[index]->ArrayIndex = index;
	}
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, buildings, 4);

	HouseTypeClass country;
	country.ArrayIndex = 0;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	house->IsHumanPlayer = true;
	UnitTypeClass shad;
	std::strcpy(shad.ID, "B2SHAD");
	shad.Unbuildable = false;
	shad.TechLevel = 1;
	shad.RequiredHouses = 0xFFFFFFFFu;
	shad.ForbiddenHouses = 0xFFFFFFFFu;
	shad.BuildLimit = 0x7FFFFFFF;
	shad.ArrayIndex = 0;
	shad.Prerequisite.AddItem(0);

	CCINIClass ini;
	ini.WriteString("B2SHAD", "AlternatePrerequisite", "B2NWEAP,B2NTECH");
	ini.WriteString("B2SHAD", "Prerequisite2", "B2YTECH");
	CanBuildResult const yes = CanBuildResult::Buildable;
	CanBuildResult const no = CanBuildResult::Unbuildable;
	auto const active = [&](int weap, int nweap, int ntech, int ytech) {
		Set(house->ActiveBuildingTypes, 0, weap);
		Set(house->ActiveBuildingTypes, 1, nweap);
		Set(house->ActiveBuildingTypes, 2, ntech);
		Set(house->ActiveBuildingTypes, 3, ytech);
	};

	Library::Clear();
	Library::Select(Library::Id::Beta1);
	Library::Read_Techno_Type(&shad, &ini);
	active(0, 0, 0, 1);
	Check("beta1: Prerequisite2= not read", house->CanBuild(&shad, false, false) == no);

	Library::Clear();
	Library::Select(Library::Id::Beta2);
	Library::Read_Techno_Type(&shad, &ini);
	active(0, 0, 0, 1);
	Check("beta2: Prerequisite2= met", house->CanBuild(&shad, false, false) == yes);
	active(0, 1, 1, 0);
	Check("beta2: AlternatePrerequisite= still", house->CanBuild(&shad, false, false) == yes);
	active(0, 1, 0, 0);
	Check("beta2: none of the three: no", house->CanBuild(&shad, false, false) == no);
	DynamicVectorClass<BuildingTypeClass *> owned;
	owned.AddItem(buildings[3]);
	Check("beta2 AI: Prerequisite2=", house->AllPrerequisitesAvailable(&shad, owned, owned.Count));
	owned.Clear();
	owned.AddItem(buildings[1]);
	Check("beta2 AI: half the alternate list", !house->AllPrerequisitesAvailable(&shad, owned, owned.Count));

	Library::Clear();
	SessionClass::Instance.GameMode = oldMode;
}

} // namespace

int main()
{
	static World world;
	TestChoosing();
	TestMenuColors();
	TestDropDownColors();
	TestPrerequisite2();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
