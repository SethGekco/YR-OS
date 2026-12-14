#include "library/alpha7.h"

#include "convert/colorscheme.h"
#include "ini/cciniclass.h"
#include "library/beta2.h"
#include "library/gamma2.h"
#include "library/gamma2dropdown.h"
#include "library/library.h"
#include "platform/window.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"

#include <cstdint>
#include <cstdio>

// Not game functions: library Alpha 7's menu colours past the eight
// (RockPatch_Docs_Customizing_the_Dropdown_Colors.htm; alpha7.h).

namespace Library {
namespace Alpha7 {

namespace {

// The players' colours after the eight: [MenuColors] 10 to 16, the
// colours 9 to 15 (8, the ninth entry, is the observer's, gamemd's own).
// Gamma 2's [Colors] slots 9 to 16 take one more (Ares 0.2: 16 colours);
// [MenuColors] reads 10 to 16 (AlphaExtra).
int const MaxExtra = 8;
int const AlphaExtra = 7;
GDlgSupp::Choice Extra[MaxExtra];
int ExtraValues[MaxExtra];
int ExtraCount = 0;

// The observer's colour (GDlgSupp::ColorValues[8]) before [MenuColors] 9.
int SavedObserver = 0;
bool ObserverSaved = false;

// The help's remap table: a colour's [Colors] entry ("MP00 01 ... MP15
// 16"); its scheme the entry's second (2 * entry + 1), as gamemd's table
// (0x83ED14) has for the first eight.
unsigned char const ColorsEntry[16] = {1, 5, 10, 14, 6, 12, 8, 7, 0, 2, 3, 4, 9, 13, 15, 16};

// The help's labels for the colours 9 to 15.
char const * const ExtraLabels[MaxExtra] = {"STT:PlayerColor9", "STT:PlayerColorA", "STT:PlayerColorB",
	"STT:PlayerColorC", "STT:PlayerColorD", "STT:PlayerColorE", "STT:PlayerColorF", "STT:PlayerColorG"};

// An extra colour's label: Gamma 2's slot tooltip, else the help's.
char const * Label_Of(int color)
{
	char const * const slot = Gamma2::Slot_Label(color);
	return slot != nullptr ? slot : ExtraLabels[color - 9];
}

char const SourceFile[] = "alpha7colors.cpp";

int Colorref(ColorStruct const & color)
{
	return color.R | (color.G << 8) | (color.B << 16);
}

// The choice of colour `color` (0 to 8 gamemd's table, 9 on the extra
// colours read), or none.
GDlgSupp::Choice * Choice_Of(int color)
{
	if (color >= 0 && color < 9) {
		return &GDlgSupp::ColorChoices[color];
	}
	if (color >= 9 && color < 9 + ExtraCount) {
		return &Extra[color - 9];
	}
	return nullptr;
}

// The row's colour freed: the first choice it holds, gamemd's table first.
void Release_Color(int row)
{
	for (int index = 0; index < 9; ++index) {
		if (GDlgSupp::ColorChoices[index].Owner == row) {
			GDlgSupp::ColorChoices[index].Owner = -1;
			return;
		}
	}
	for (int index = 0; index < ExtraCount; ++index) {
		if (Extra[index].Owner == row) {
			Extra[index].Owner = -1;
			return;
		}
	}
}

// The colour held by the row unless -2 (random) or no colour.
void Hold_Color(std::intptr_t color, int row)
{
	if (color < 0 || color >= 9 + ExtraCount) {
		return;
	}
	GDlgSupp::Choice * const choice = Choice_Of(static_cast<int>(color));
	if (choice != nullptr) {
		choice->Owner = row;
	}
}

} // namespace

void Read_Menu_Colors(CCINIClass * ini)
{
	if (!Renamed() || ini->GetSection("MenuColors") == nullptr || Beta2::In_Series()) {
		return;
	}
	ExtraCount = 0;
	ColorStruct const black = {0, 0, 0};
	char value[0x20];
	// The ninth, the observer's ("color 9 - observer color. Strongly
	// recommended to set it to gray"), when given.
	if (ini->ReadString("MenuColors", "9", "", value, sizeof(value)) != 0) {
		if (!ObserverSaved) {
			SavedObserver = GDlgSupp::ColorValues[8];
			ObserverSaved = true;
		}
		ColorStruct color = black;
		ini->ReadColor(&color, "MenuColors", "9", black);
		GDlgSupp::ColorValues[8] = Colorref(color);
	}
	// 10 to 16 ("Since RPCE, you can add to dropdown list up to 16
	// color"): as many as are given in a row.
	for (int index = 0; index < AlphaExtra; ++index) {
		char key[4];
		std::snprintf(key, sizeof(key), "%d", 10 + index);
		if (ini->ReadString("MenuColors", key, "", value, sizeof(value)) == 0) {
			break;
		}
		ColorStruct color = black;
		ini->ReadColor(&color, "MenuColors", key, black);
		ExtraValues[index] = Colorref(color);
		ExtraCount = index + 1;
	}
}

void Clear_Extra_Colors()
{
	ExtraCount = 0;
}

void Put_Menu_Color(int entry, int value)
{
	if (entry == 9) {
		if (!ObserverSaved) {
			SavedObserver = GDlgSupp::ColorValues[8];
			ObserverSaved = true;
		}
		GDlgSupp::ColorValues[8] = value;
		return;
	}
	int const index = entry - 10;
	if (index >= 0 && index < MaxExtra && index == ExtraCount) {
		ExtraValues[index] = value;
		ExtraCount = index + 1;
	}
}

bool Extended()
{
	return (Renamed() || Gamma2::In_Series()) && ExtraCount > 0;
}

int Extra_Colors()
{
	return Extended() ? ExtraCount : 0;
}

void Init_Color_Choices()
{
	// Gamma 2 (Ares 0.2): uimd.ini's [Colors] slots over the tables.
	if (Gamma2::Apply_Slot_Colors()) {
		for (int index = 0; index < 9; ++index) {
			GDlgSupp::ColorChoices[index].Value = GDlgSupp::ColorValues[index];
		}
	}
	for (int index = 0; index < MaxExtra; ++index) {
		Extra[index].Name = nullptr;
		Extra[index].Value = 0;
		Extra[index].Owner = -1;
		if (index < ExtraCount) {
			Extra[index].Name = StringTable::LoadString(Label_Of(9 + index), nullptr, SourceFile, 0);
			Extra[index].Value = ExtraValues[index];
		}
	}
}

WideChar const * Color_Name(int color, WideChar const * name)
{
	if (!Extended() || color < 9 || color >= 9 + ExtraCount) {
		return name;
	}
	return StringTable::LoadString(Label_Of(color), nullptr, SourceFile, 0);
}

bool Color_Taken(int color, bool * taken)
{
	if (!Extended() || color < 9) {
		return false;
	}
	GDlgSupp::Choice const * const choice = Choice_Of(color);
	*taken = choice != nullptr && choice->Owner != -1;
	return true;
}

int Row_Color_Choice(int row, int found)
{
	if (found != -1 || !Extended()) {
		return found;
	}
	for (int index = 0; index < ExtraCount; ++index) {
		if (Extra[index].Owner == row) {
			return 9 + index;
		}
	}
	return -1;
}

std::intptr_t Fill_Extra_Colors(void * combo, int row, void const * swatch, std::intptr_t selected)
{
	// As gamemd's FillColorCombo does the eight: each free colour, or the
	// row's own, as the swatch in its colour.
	int const count = Extra_Colors();
	for (int index = 0; index < count; ++index) {
		int const owner = Extra[index].Owner;
		bool const own = owner == row;
		if (own || owner == -1) {
			std::intptr_t const item = Platform::Send_Message(combo, 0x4C2, 0,
				static_cast<std::intptr_t>(reinterpret_cast<std::uintptr_t>(swatch)));
			Platform::Send_Message(combo, 0x498, static_cast<std::uintptr_t>(item), Extra[index].Value);
			Platform::Send_Message(combo, 0x151, static_cast<std::uintptr_t>(item), 9 + index);
			if (own) {
				selected = item;
			}
		}
	}
	return selected;
}

bool Select_Color(void * dialog, int id, int color, int row)
{
	if (!Extended()) {
		return false;
	}
	// gamemd's SelectColor over both tables: the combo hidden, the row's
	// colour freed, the item with `color` selected and held (unless -2).
	void * const combo = Platform::Get_Dialog_Item(dialog, id);
	bool const wasVisible = Platform::Show_Window(combo, 0) != 0;
	Release_Color(row);
	std::intptr_t const count = Platform::Send_Dialog_Item_Message(dialog, id, 0x146, 0, 0); // CB_GETCOUNT
	for (std::intptr_t item = 0; item < count; ++item) {
		std::intptr_t const data = Platform::Send_Dialog_Item_Message(dialog, id, 0x150, // CB_GETITEMDATA
			static_cast<std::uintptr_t>(item), 0);
		if (data == color) {
			Platform::Send_Dialog_Item_Message(dialog, id, 0x14E, static_cast<std::uintptr_t>(item), 0); // CB_SETCURSEL
			Hold_Color(data, row);
			break;
		}
	}
	if (wasVisible) {
		Platform::Show_Window(combo, 5);
	}
	return true;
}

bool Take_Selected_Color(void * dialog, int id, int row)
{
	if (!Extended()) {
		return false;
	}
	Release_Color(row);
	std::intptr_t const item = Platform::Send_Dialog_Item_Message(dialog, id, 0x147, 0, 0); // CB_GETCURSEL
	std::intptr_t const data = Platform::Send_Dialog_Item_Message(dialog, id, 0x150, // CB_GETITEMDATA
		static_cast<std::uintptr_t>(item), 0);
	Hold_Color(data, row);
	return true;
}

bool Extra_Color_Value(int color, int * value)
{
	if (!Extended() || color < 9 || color >= 9 + ExtraCount) {
		return false;
	}
	*value = ExtraValues[color - 9];
	return true;
}

bool Color_Scheme(int color, int * scheme)
{
	if (Gamma2::Slot_Scheme(color, scheme)) {
		return true;
	}
	if (!Renamed()) {
		return false;
	}
	if (Beta2::Drop_Down_Scheme(color, scheme)) {
		return true;
	}
	// -2 (random) as the ninth, as gamemd's table has it.
	int const index = color == -2 ? 8 : color;
	if (index < 0 || index >= 16) {
		return false;
	}
	int const made = 2 * ColorsEntry[index] + 1;
	// A [Colors] list too short for the entry: gamemd's.
	if (made >= ColorScheme::Array.Count) {
		return false;
	}
	*scheme = made;
	return true;
}

void Reset_Colors()
{
	if (ObserverSaved) {
		GDlgSupp::ColorValues[8] = SavedObserver;
		ObserverSaved = false;
	}
	ExtraCount = 0;
}

} // namespace Alpha7
} // namespace Library
