// Library Gamma 2 (Ares 0.2): Customizable Dropdown Colors (uimd.ini
// [Colors] Count=, SlotX.DisplayColor=, .ColorScheme=, .Tooltip=,
// Observer.*) through Alpha 7's menu colours.

#include "w10a_world.h"

#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "file/filesystem.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "library/alpha7.h"
#include "library/gamma2dropdown.h"
#include "library/library.h"
#include "ui/gdlgsupp.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

int Rgb(int r, int g, int b)
{
	return r | g << 8 | b << 16;
}

void TestDropDown()
{
	using namespace Library::Gamma2;
	BSurface screen(1, 1, 2, nullptr);
	Surface * const savedPrimary = ScreenSurface::Primary;
	ScreenSurface::Primary = &screen;
	int const before = ColorScheme::Array.Count;
	char const * const names[3] = {"G2DTEAL", "NeonBlue", "G2DGREY"};
	for (char const * const name : names) {
		ColorStruct const base{100, 200, 200};
		ColorScheme::FindByName(name, base, FileSystem::UnitPalette, FileSystem::TEMPERAT_PAL, 1);
		ColorScheme::FindByName(name, base, FileSystem::UnitPalette, FileSystem::TEMPERAT_PAL, 53);
	}
	int values[9];
	for (int index = 0; index < 9; ++index) {
		values[index] = GDlgSupp::ColorValues[index];
	}
	CCINIClass ui;
	ui.WriteString("Colors", "Count", "40");
	ui.WriteString("Colors", "Slot2.DisplayColor", "1,2,3");
	ui.WriteString("Colors", "Slot2.ColorScheme", "G2DTEAL");
	ui.WriteString("Colors", "Slot3.Tooltip", "G2D:Three");
	ui.WriteString("Colors", "Slot16.DisplayColor", "9,9,9");
	ui.WriteString("Colors", "Observer.DisplayColor", "7,7,7");
	ui.WriteString("Colors", "Observer.ColorScheme", "G2DGREY");
	int scheme = -1;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Read_Drop_Down_Colors(&ui);
	Check("gamma1: gamemd's", !Apply_Slot_Colors() && Slot_Count() == 8 && !Slot_Scheme(1, &scheme)
		&& Slot_Label(2) == nullptr);

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Read_Drop_Down_Colors(&ui);
	Check("Count=40 held to 16", Slot_Count() == 16);
	Library::Alpha7::Init_Color_Choices();
	Check("Slot2.DisplayColor=, Observer.DisplayColor=; slot 1 gamemd's",
		GDlgSupp::ColorValues[1] == Rgb(1, 2, 3) && GDlgSupp::ColorChoices[1].Value == Rgb(1, 2, 3)
		&& GDlgSupp::ColorValues[8] == Rgb(7, 7, 7) && GDlgSupp::ColorValues[0] == values[0]);
	int value = 0;
	Check("slots 9 to 16: eight more, the page's defaults", Library::Alpha7::Extra_Colors() == 8
		&& Library::Alpha7::Extra_Color_Value(9, &value) && value == Rgb(148, 93, 239)
		&& Library::Alpha7::Extra_Color_Value(15, &value) && value == Rgb(255, 255, 255)
		&& Library::Alpha7::Extra_Color_Value(16, &value) && value == Rgb(9, 9, 9));
	Check("schemes: the key's, gamemd's for slot 1, the default for slot 9",
		Library::Alpha7::Color_Scheme(1, &scheme) && scheme == ColorScheme::FindIndex("G2DTEAL", 53)
		&& !Slot_Scheme(0, &scheme) && Slot_Scheme(9, &scheme) && scheme == ColorScheme::FindIndex("NeonBlue", 53)
		&& Slot_Scheme(-2, &scheme) && scheme == ColorScheme::FindIndex("G2DGREY", 53));
	Check("Slot 10's LightBlue is no entry here: gamemd's", !Slot_Scheme(10, &scheme));
	Check("tooltips: the key's, gamemd's, the page's", Slot_Label(2) != nullptr
		&& std::strcmp(Slot_Label(2), "G2D:Three") == 0 && Slot_Label(0) == nullptr
		&& std::strcmp(Slot_Label(14), "STT:PlayerColorCharcoal") == 0 && std::strcmp(Slot_Label(16), "NOSTR:") == 0);

	CCINIClass few;
	few.WriteString("Colors", "Count", "3");
	Read_Drop_Down_Colors(&few);
	Library::Alpha7::Init_Color_Choices();
	Check("Count=3 held to 8: no extra colours", Slot_Count() == 8 && Library::Alpha7::Extra_Colors() == 0);

	Library::Clear();
	Check("cleared: gamemd's colours back", GDlgSupp::ColorValues[1] == values[1]
		&& GDlgSupp::ColorValues[8] == values[8] && Library::Alpha7::Extra_Colors() == 0);
	while (ColorScheme::Array.Count > before) {
		delete ColorScheme::Array.Items[ColorScheme::Array.Count - 1];
	}
	ScreenSurface::Primary = savedPrimary;
}

} // namespace

int main()
{
	static World world;
	TestDropDown();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
