// Library Gamma 2 (Ares 0.2): "User Interface Colors" (docs/LIBRARIES.md,
// Gamma 2's UI rows; gamma2uicolors.h). Not game functions: no addresses.
#include "library/gamma2uicolors.h"
#include "library/gamma2.h"
#include "library/gamma3.h"

#include "file/ccfileclass.h"
#include "ini/cciniclass.h"
#include "ui/ownerdraw.h"

#include <cstdlib>
#include <string>

namespace Library {
namespace Gamma2 {

namespace {

struct UiKeys
{
	int Text = -1;      // a COLORREF (R | G << 8 | B << 16), -1 not given
	int Selection = -1;
	int Disabled = -1;
};

char const * const Kinds[Ui_Kinds] = {"Button", "Label", "List", "Checkbox", "Combobox", "Observer", "Groupbox",
	"Slider", "Edit"};
UiKeys Global;
UiKeys Own[Ui_Kinds];
int Border1 = -1;
int Border2 = -1;
bool ColorsRead = false;

// R,G,B, each 0 to 255; -1 for a key not given or not three numbers.
int Rgb(INIClass * ui, std::string const & key)
{
	char value[0x40];
	if (ui->ReadString("UISettings", key.c_str(), "", value, sizeof value) == 0) {
		return -1;
	}
	int parts[3];
	char * at = value;
	for (int & part : parts) {
		char * end = nullptr;
		long const number = std::strtol(at, &end, 10);
		if (end == at || number < 0 || number > 255) {
			Gamma3::Note_Bad_Triple("UISettings", key.c_str(), value);
			return -1;
		}
		part = static_cast<int>(number);
		while (*end == ' ' || *end == '\t') {
			++end;
		}
		at = *end == ',' ? end + 1 : end;
	}
	return parts[0] | parts[1] << 8 | parts[2] << 16;
}

void Read_Keys(INIClass * ui, std::string const & prefix, UiKeys & keys)
{
	keys.Text = Rgb(ui, prefix + "Text");
	keys.Selection = Rgb(ui, prefix + "Selection");
	keys.Disabled = Rgb(ui, prefix + "Disabled");
}

void Read_Colors()
{
	if (ColorsRead) {
		return;
	}
	CCINIClass ui;
	CCFileClass file("UIMD.INI");
	if (file.Exists(false)) {
		ui.ReadCCFile(&file, false, false);
	}
	Read_Ui_Colors(&ui);
}

void Put(unsigned & target, int color)
{
	if (color != -1) {
		target = static_cast<unsigned>(color);
	}
}

} // namespace

void Read_Ui_Colors(INIClass * ui)
{
	ColorsRead = true;
	Global = UiKeys();
	Border1 = -1;
	Border2 = -1;
	for (UiKeys & keys : Own) {
		keys = UiKeys();
	}
	if (ui == nullptr) {
		return;
	}
	Border1 = Rgb(ui, "Color.Border1");
	Border2 = Rgb(ui, "Color.Border2");
	Read_Keys(ui, "Color.", Global);
	for (int kind = 0; kind < Ui_Kinds; ++kind) {
		Read_Keys(ui, std::string("Color.") + Kinds[kind] + ".", Own[kind]);
	}
}

void Ui_Global_Colors()
{
	if (!In_Series()) {
		return;
	}
	Read_Colors();
	using namespace OwnerDraw;
	Put(BevelLightColor, Border1);
	Put(BevelShadowColor, Border2);
	Put(PrimaryTextColor, Global.Text);
	Put(ListSelectionFillColor, Global.Selection);
	Put(DisabledTextColor, Global.Disabled);
	Put(AltComboTextColor, Own[Ui_Observer].Text);
	Put(AltSelectionFillColor, Own[Ui_Observer].Selection);
	Put(AltDisabledTextColor, Own[Ui_Observer].Disabled);
}

unsigned Ui_Color(int kind, unsigned color)
{
	if (!In_Series() || kind < 0 || kind >= Ui_Kinds) {
		return color;
	}
	Read_Colors();
	UiKeys const & keys = Own[kind];
	if (keys.Text != -1 && color == OwnerDraw::PrimaryTextColor) {
		return static_cast<unsigned>(keys.Text);
	}
	if (keys.Disabled != -1 && color == OwnerDraw::DisabledTextColor) {
		return static_cast<unsigned>(keys.Disabled);
	}
	if (keys.Selection != -1 && color == OwnerDraw::ListSelectionFillColor) {
		return static_cast<unsigned>(keys.Selection);
	}
	return color;
}

unsigned Ui_Button_Disabled(unsigned color)
{
	if (!In_Series()) {
		return color;
	}
	Read_Colors();
	return Own[Ui_Button].Disabled != -1 ? static_cast<unsigned>(Own[Ui_Button].Disabled) : color;
}

void Reset_Ui_Colors()
{
	ColorsRead = false;
	Global = UiKeys();
	Border1 = -1;
	Border2 = -1;
	for (UiKeys & keys : Own) {
		keys = UiKeys();
	}
}

} // namespace Gamma2
} // namespace Library
