// Library Gamma 2 (Ares 0.2): User Interface Colors (uimd.ini [UISettings]
// Color.*): Ui_Global_Colors, Ui_Color, Ui_Button_Disabled.

#include "w12n_common.h"

#include "ini/cciniclass.h"
#include "library/gamma2uicolors.h"
#include "library/library.h"
#include "ui/ownerdraw.h"

#include <cstdio>

using namespace W12n;

namespace {

unsigned Rgb(unsigned r, unsigned g, unsigned b)
{
	return r | g << 8 | b << 16;
}

void Gamemd_Colors()
{
	using namespace OwnerDraw;
	PrimaryTextColor = 0xFFFF;
	ListSelectionFillColor = 0xFF;
	DisabledTextColor = 0x9F;
	AltComboTextColor = 0xEEEEEE;
	AltSelectionFillColor = 0x626262;
	AltDisabledTextColor = 0x8F8F8F;
	BevelLightColor = 0xC5BEA7;
	BevelShadowColor = 0x807A68;
}

void TestColors()
{
	using namespace Library::Gamma2;
	using namespace OwnerDraw;
	unsigned const saved[8] = {PrimaryTextColor, ListSelectionFillColor, DisabledTextColor, AltComboTextColor,
		AltSelectionFillColor, AltDisabledTextColor, BevelLightColor, BevelShadowColor};
	CCINIClass ui;
	ui.WriteString("UISettings", "Color.Text", "1,2,3");
	ui.WriteString("UISettings", "Color.Border1", "10, 20, 30");
	ui.WriteString("UISettings", "Color.Observer.Text", "200,200,200");
	ui.WriteString("UISettings", "Color.Button.Text", "255,0,255");
	ui.WriteString("UISettings", "Color.List.Selection", "0,0,255");
	ui.WriteString("UISettings", "Color.Label.Disabled", "5,5,5");
	ui.WriteString("UISettings", "Color.Button.Disabled", "7,8,9");
	ui.WriteString("UISettings", "Color.Edit.Text", "300,0,0");

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Read_Ui_Colors(&ui);
	Gamemd_Colors();
	Ui_Global_Colors();
	Check("gamma1: gamemd's colours", PrimaryTextColor == 0xFFFF && BevelLightColor == 0xC5BEA7
		&& Ui_Color(Ui_Button, 0xFFFF) == 0xFFFF && Ui_Button_Disabled(0xA7) == 0xA7);

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Read_Ui_Colors(&ui);
	Gamemd_Colors();
	Ui_Global_Colors();
	Check("the global keys and the Observer's over the owner-draw colours", PrimaryTextColor == Rgb(1, 2, 3)
		&& BevelLightColor == Rgb(10, 20, 30) && AltComboTextColor == Rgb(200, 200, 200));
	Check("keys not given: gamemd's", BevelShadowColor == 0x807A68 && DisabledTextColor == 0x9F
		&& ListSelectionFillColor == 0xFF && AltSelectionFillColor == 0x626262);
	Check("Color.Button.Text= for the global text only", Ui_Color(Ui_Button, PrimaryTextColor) == Rgb(255, 0, 255)
		&& Ui_Color(Ui_Button, 0x123) == 0x123 && Ui_Color(Ui_Label, PrimaryTextColor) == PrimaryTextColor);
	Check("Color.List.Selection=, Color.Label.Disabled=", Ui_Color(Ui_List, ListSelectionFillColor) == Rgb(0, 0, 255)
		&& Ui_Color(Ui_Label, DisabledTextColor) == Rgb(5, 5, 5) && Ui_Color(Ui_List, DisabledTextColor) == 0x9F);
	Check("a value past 255 is not taken", Ui_Color(Ui_Edit, PrimaryTextColor) == PrimaryTextColor);
	Check("Color.Button.Disabled= over the button's shade", Ui_Button_Disabled(0xA7) == Rgb(7, 8, 9));
	Library::Clear();
	PrimaryTextColor = saved[0];
	ListSelectionFillColor = saved[1];
	DisabledTextColor = saved[2];
	AltComboTextColor = saved[3];
	AltSelectionFillColor = saved[4];
	AltDisabledTextColor = saved[5];
	BevelLightColor = saved[6];
	BevelShadowColor = saved[7];
}

} // namespace

int main()
{
	static World world;
	TestColors();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
