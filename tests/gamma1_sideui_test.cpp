// Library Gamma 1 (Ares 0.1), part g2: the country sections' File.Flag=,
// File.LoadScreen=, File.LoadScreenPAL=, File.Taunt=, LoadScreenText.*=
// and MenuText.Status=, up to 32 playable countries, and the side
// sections' LoadScreenText.Color=, Sidebar.MixFileIndex= and
// Sidebar.YuriFileNames=.

#include "w10a_world.h"

#include "convert/colorscheme.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"
#include "ui/progressscreenclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace W10a;

namespace {

void TestCountries()
{
	HouseTypeClass * items[34];
	for (int i = 0; i < 34; ++i) {
		items[i] = new HouseTypeClass; // kept: types outlive the arrays they are lent to
		std::snprintf(items[i]->ID, sizeof(items[i]->ID), "Land%d", i);
		items[i]->Multiplay = i < 33;
	}
	LentArray<HouseTypeClass *> lent(HouseTypeClass::Array, items, 34);

	CCINIClass ini;
	ini.WriteString("Land0", "File.LoadScreen", "ls%sustates.shp");
	ini.WriteString("Land0", "File.LoadScreenPAL", "mplsu2.pal");
	ini.WriteString("Land0", "File.Taunt", "Taunts\\tauus%02i.wav");
	ini.WriteString("Land0", "LoadScreenText.Name", "Name:Land0");
	ini.WriteString("Land0", "LoadScreenText.SpecialName", "Name:Land0SW");
	ini.WriteString("Land0", "LoadScreenText.Brief", "LoadBrief:Land0");
	ini.WriteString("Land0", "MenuText.Status", "STT:Land0");
	ini.WriteString("Land1", "File.LoadScreen", "ls%d.shp");
	ini.WriteString("Land1", "File.Taunt", "tau%s%02i.wav");
	ini.WriteString("Land2", "File.LoadScreen", "ls%s%s.shp");
	ini.WriteString("Land2", "File.Taunt", "100%%_%02i.wav");
	ini.WriteString("Land3", "File.LoadScreen", "plain.shp");
	ini.WriteString("Land16", "File.Taunt", "tau16_%02i.wav");
	ini.WriteString("Land31", "MenuText.Status", "STT:Land31");
	ini.WriteString("Land32", "MenuText.Status", "STT:Land32");

	Library::Clear();
	Library::Read_General(&ini);
	char name[0x40] = "";
	Check("not chosen: none", !Library::Gamma1::Load_Screen(0, "800", name, sizeof name)
		&& Library::Gamma1::Status_Label(0) == nullptr && !Library::Gamma1::Playable_Country(10));

	Library::Select(Library::Id::Gamma1);
	Library::Read_General(&ini);
	Check("load screen: %s the width", Library::Gamma1::Load_Screen(0, "800", name, sizeof name)
		&& std::strcmp(name, "ls800ustates.shp") == 0);
	std::strcpy(name, "kept");
	Check("load screen: another conversion, two, or none: none, the name kept",
		!Library::Gamma1::Load_Screen(1, "800", name, sizeof name) && !Library::Gamma1::Load_Screen(2, "640", name, sizeof name)
		&& !Library::Gamma1::Load_Screen(3, "640", name, sizeof name) && !Library::Gamma1::Load_Screen(4, "640", name, sizeof name)
		&& std::strcmp(name, "kept") == 0);
	char tiny[8];
	Check("load screen: too long for the buffer, none", !Library::Gamma1::Load_Screen(0, "800", tiny, sizeof tiny));
	Check("palette", Library::Gamma1::Load_Screen_Palette(0) != nullptr
		&& std::strcmp(Library::Gamma1::Load_Screen_Palette(0), "mplsu2.pal") == 0
		&& Library::Gamma1::Load_Screen_Palette(1) == nullptr);
	Check("taunt: %02i the number", Library::Gamma1::Taunt_Name(0, 3, name, sizeof name)
		&& std::strcmp(name, "Taunts\\tauus03.wav") == 0);
	Check("taunt: %% a percent sign", Library::Gamma1::Taunt_Name(2, 8, name, sizeof name)
		&& std::strcmp(name, "100%_08.wav") == 0);
	Check("taunt: another conversion none; past the 16th none", !Library::Gamma1::Taunt_Name(1, 3, name, sizeof name)
		&& !Library::Gamma1::Taunt_Name(16, 3, name, sizeof name));
	Check("texts", std::strcmp(Library::Gamma1::Load_Screen_Label(0, 0), "Name:Land0") == 0
		&& std::strcmp(Library::Gamma1::Load_Screen_Label(0, 1), "Name:Land0SW") == 0
		&& std::strcmp(Library::Gamma1::Load_Screen_Label(0, 2), "LoadBrief:Land0") == 0
		&& std::strcmp(Library::Gamma1::Status_Label(0), "STT:Land0") == 0
		&& Library::Gamma1::Load_Screen_Label(1, 0) == nullptr);
	Check("the 32nd country's keys; the 33rd's not read", Library::Gamma1::Status_Label(31) != nullptr
		&& Library::Gamma1::Status_Label(32) == nullptr);
	Check("playable: 11th to 32nd", !Library::Gamma1::Playable_Country(9) && Library::Gamma1::Playable_Country(10)
		&& Library::Gamma1::Playable_Country(31) && !Library::Gamma1::Playable_Country(32));
	Check("no flag file: none", Library::Gamma1::Country_Flag(0) == nullptr);

	// Random: the first 32 Multiplay countries.
	bool inRange = true;
	for (int i = 0; i < 2000; ++i) {
		SessionClass::Instance.SetSide(-2, true);
		if (SessionClass::Instance.Side < 0 || SessionClass::Instance.Side > 31) {
			inRange = false;
		}
	}
	SessionClass::Instance.SetSide(-2, false);
	Check("Random in the menu: the first 32; without drawing the first", inRange && SessionClass::Instance.Side == 0);
	Library::Clear();
	Check("cleared: none", Library::Gamma1::Status_Label(0) == nullptr);
}

void TestSides()
{
	SideClass sides[4];
	char const * const names[4] = {"GDI", "Nod", "ThirdSide", "FourthSide"};
	SideClass * sideItems[4];
	for (int index = 0; index < 4; ++index) {
		std::strcpy(sides[index].ID, names[index]);
		sideItems[index] = &sides[index];
	}
	LentArray<SideClass *> lentSides(SideClass::Array, sideItems, 4);
	CCINIClass ini;
	ini.WriteString("FourthSide", "LoadScreenText.Color", "200,40,10");
	ini.WriteString("FourthSide", "Sidebar.MixFileIndex", "2");
	ini.WriteString("FourthSide", "Sidebar.YuriFileNames", "yes");
	ini.WriteString("ThirdSide", "Sidebar.YuriFileNames", "no");
	ini.WriteString("Nod", "LoadScreenText.Color", "bad");
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_General(&ini);
	Check("sidebar archives: the side's number; none without", Library::Gamma1::Sidebar_Mix(3) == 2
		&& Library::Gamma1::Sidebar_Mix(2) == 0 && Library::Gamma1::Sidebar_Mix(-1) == 0);
	Check("Yuri's names: yes, no, no key", Library::Gamma1::Yuri_File_Names(3) == 1
		&& Library::Gamma1::Yuri_File_Names(2) == 0 && Library::Gamma1::Yuri_File_Names(0) == -1);
	// The scheme made of the colour (made as [Colors]' are, which needs a
	// screen; made beforehand here under the name the library gives it).
	ColorScheme * const made = new ColorScheme; // kept: the schemes are never destroyed
	char const name[] = "G1LoadC8280A";
	made->ID = static_cast<char *>(std::malloc(sizeof name));
	std::strcpy(made->ID, name);
	made->ShadeCount = 1;
	int const before = ColorScheme::Array.Count;
	ColorScheme * const colour = Library::Gamma1::Load_Scheme(3);
	Check("load colour: the scheme of its R,G,B", colour == made && colour == Library::Gamma1::Load_Scheme(3)
		&& ColorScheme::Array.Count == before);
	Check("load colour: not three numbers, none", Library::Gamma1::Load_Scheme(1) == nullptr
		&& Library::Gamma1::Load_Scheme(0) == nullptr);
	ProgressScreenClass::Instance.SetSide(3);
	Check("the loading screen's side colour", ProgressScreenClass::Instance.GetSideScheme() == colour);
	ProgressScreenClass::Instance.SetSide(0);
	Library::Clear();
	Check("cleared: none", Library::Gamma1::Sidebar_Mix(3) == 0 && Library::Gamma1::Yuri_File_Names(3) == -1);
}

} // namespace

int main()
{
	static World world;
	TestCountries();
	TestSides();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
