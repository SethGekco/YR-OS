// Library Gamma 2 (Ares 0.2): "Customizable Dropdown Colors"
// (docs/LIBRARIES.md, Gamma 2's UI rows; gamma2dropdown.h). Not game
// functions: no addresses.
#include "library/gamma2dropdown.h"
#include "library/gamma2.h"
#include "library/gamma3.h"

#include "convert/colorscheme.h"
#include "file/ccfileclass.h"
#include "ini/cciniclass.h"
#include "library/alpha1.h"
#include "library/alpha7.h"

#include <cstdio>
#include <cstdlib>
#include <string>

namespace Library {
namespace Gamma2 {

namespace {

struct Slot
{
	int Display = -1;     // R | G << 8 | B << 16; -1 not given
	std::string Scheme;   // empty: not given
	std::string Tooltip;  // empty: not given
};

// The page's defaults: slots 1 to 14 (1 to 8 gamemd's own), the others,
// and the observer.
struct Default
{
	int R, G, B;
	char const * Scheme;
	char const * Tooltip;
};
Default const Defaults[14] = {
	{221, 226, 13, "Gold", "STT:PlayerColorGold"},
	{255, 25, 25, "DarkRed", "STT:PlayerColorRed"},
	{42, 116, 226, "DarkBlue", "STT:PlayerColorBlue"},
	{62, 209, 46, "DarkGreen", "STT:PlayerColorGreen"},
	{255, 160, 25, "Orange", "STT:PlayerColorOrange"},
	{50, 215, 230, "DarkSky", "STT:PlayerColorSkyBlue"},
	{149, 40, 189, "Purple", "STT:PlayerColorPurple"},
	{255, 154, 235, "Magenta", "STT:PlayerColorPink"},
	{148, 93, 239, "NeonBlue", "STT:PlayerColorLilac"},
	{115, 255, 231, "LightBlue", "STT:PlayerColorLightBlue"},
	{255, 239, 99, "Yellow", "STT:PlayerColorLime"},
	{8, 195, 90, "Green", "STT:PlayerColorTeal"},
	{189, 85, 0, "Red", "STT:PlayerColorBrown"},
	{128, 128, 128, "Grey", "STT:PlayerColorCharcoal"},
};
Default const Others = {255, 255, 255, "LightGrey", "NOSTR:"};

Slot Slots[16];
Slot Observer;
int Count = 8;
bool Read = false;

int Rgb(INIClass * ui, char const * key)
{
	char value[0x40];
	if (ui->ReadString("Colors", key, "", value, sizeof value) == 0) {
		return -1;
	}
	int parts[3];
	char * at = value;
	for (int & part : parts) {
		char * end = nullptr;
		long const number = std::strtol(at, &end, 10);
		if (end == at || number < 0 || number > 255) {
			Gamma3::Note_Bad_Triple("Colors", key, value);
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

void Read_Slot(INIClass * ui, char const * prefix, Slot & slot)
{
	std::string const name(prefix);
	slot = Slot();
	slot.Display = Rgb(ui, (name + ".DisplayColor").c_str());
	char value[0x40];
	if (ui->ReadString("Colors", (name + ".ColorScheme").c_str(), "", value, sizeof value) != 0) {
		slot.Scheme = value;
	}
	if (ui->ReadString("Colors", (name + ".Tooltip").c_str(), "", value, sizeof value) != 0) {
		slot.Tooltip = value;
	}
}

void Read_Once()
{
	if (Read) {
		return;
	}
	CCINIClass ui;
	CCFileClass file("UIMD.INI");
	if (file.Exists(false)) {
		ui.ReadCCFile(&file, false, false);
	}
	Read_Drop_Down_Colors(&ui);
}

Default const & Default_Of(int slot)
{
	return slot >= 1 && slot <= 14 ? Defaults[slot - 1] : Others;
}

// The slot of a colour (1 to 16), 0 the observer's (8, or -2: random, as
// gamemd's table has it), -1 none.
int Slot_Of(int color)
{
	if (color == 8 || color == -2) {
		return 0;
	}
	if (color >= 0 && color < 8) {
		return color + 1;
	}
	if (color >= 9 && color <= 16) {
		return color;
	}
	return -1;
}

} // namespace

void Read_Drop_Down_Colors(INIClass * ui)
{
	Read = true;
	Count = 8;
	Observer = Slot();
	for (Slot & slot : Slots) {
		slot = Slot();
	}
	if (ui == nullptr) {
		return;
	}
	int const count = ui->ReadInteger("Colors", "Count", 8);
	Count = count < 8 ? 8 : count > 16 ? 16 : count;
	for (int index = 0; index < 16; ++index) {
		char prefix[8];
		std::snprintf(prefix, sizeof prefix, "Slot%d", index + 1);
		Read_Slot(ui, prefix, Slots[index]);
	}
	Read_Slot(ui, "Observer", Observer);
}

int Slot_Count()
{
	if (!In_Series()) {
		return 8;
	}
	Read_Once();
	return Count;
}

bool Apply_Slot_Colors()
{
	if (!In_Series()) {
		return false;
	}
	Read_Once();
	for (int index = 0; index < 8; ++index) {
		if (Slots[index].Display != -1) {
			Alpha1::Put_Menu_Color(index, Slots[index].Display);
		}
	}
	if (Observer.Display != -1) {
		Alpha7::Put_Menu_Color(9, Observer.Display);
	}
	Alpha7::Clear_Extra_Colors();
	for (int slot = 9; slot <= Count; ++slot) {
		Default const & fallback = Default_Of(slot);
		int const given = Slots[slot - 1].Display;
		Alpha7::Put_Menu_Color(slot + 1, given != -1 ? given : fallback.R | fallback.G << 8 | fallback.B << 16);
	}
	return true;
}

bool Slot_Scheme(int color, int * scheme)
{
	if (!In_Series()) {
		return false;
	}
	Read_Once();
	int const slot = Slot_Of(color);
	if (slot == -1 || slot > Count) {
		return false;
	}
	Slot const & keys = slot == 0 ? Observer : Slots[slot - 1];
	std::string name = keys.Scheme;
	if (name.empty()) {
		if (slot <= 8) {
			return false; // gamemd's table
		}
		name = Default_Of(slot).Scheme;
	}
	int const found = ColorScheme::FindIndex(name.c_str(), 53);
	if (found == -1) {
		return false;
	}
	*scheme = found;
	return true;
}

char const * Slot_Label(int color)
{
	if (!In_Series()) {
		return nullptr;
	}
	Read_Once();
	int const slot = Slot_Of(color);
	if (slot == -1 || slot > Count || color == -2) {
		return nullptr;
	}
	Slot const & keys = slot == 0 ? Observer : Slots[slot - 1];
	if (!keys.Tooltip.empty()) {
		return keys.Tooltip.c_str();
	}
	return slot >= 9 ? Default_Of(slot).Tooltip : nullptr;
}

void Reset_Drop_Down()
{
	Read = false;
	Count = 8;
	Observer = Slot();
	for (Slot & slot : Slots) {
		slot = Slot();
	}
}

} // namespace Gamma2
} // namespace Library
