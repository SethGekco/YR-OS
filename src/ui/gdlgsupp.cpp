#include "ui/gdlgsupp.h"

// gamemd 0x4E3320 GDlgSupp::ControlEId(int) (?)
int GDlgSupp::ControlEId(int row)
{
	switch (row) {
	case 0:
		return 0x6DA;
	case 1:
		return 0x6DB;
	case 2:
		return 0x6DC;
	case 3:
		return 0x6DD;
	case 4:
		return 0x6DE;
	case 5:
		return 0x6DF;
	case 6:
		return 0x6E0;
	case 7:
		return 0x6E1;
	default:
		return -1;
	}
}

// gamemd 0x4E3380 GDlgSupp::RowOfControlE(int) (?)
int GDlgSupp::RowOfControlE(int id)
{
	switch (id) {
	case 0x6DA:
		return 0;
	case 0x6DB:
		return 1;
	case 0x6DC:
		return 2;
	case 0x6DD:
		return 3;
	case 0x6DE:
		return 4;
	case 0x6DF:
		return 5;
	case 0x6E0:
		return 6;
	case 0x6E1:
		return 7;
	default:
		return -1;
	}
}

// gamemd 0x4E3440 GDlgSupp::PingId(int) (?)
int GDlgSupp::PingId(int row)
{
	switch (row) {
	case 0:
		return 0x754;
	case 1:
		return 0x755;
	case 2:
		return 0x756;
	case 3:
		return 0x757;
	case 4:
		return 0x758;
	case 5:
		return 0x759;
	case 6:
		return 0x75A;
	case 7:
		return 0x75B;
	default:
		return -1;
	}
}

// gamemd 0x4E37D0 GDlgSupp::ControlAId(int) (?)
int GDlgSupp::ControlAId(int row)
{
	switch (row) {
	case 0:
		return 0x6A1;
	case 1:
		return 0x510;
	case 2:
		return 0x513;
	case 3:
		return 0x51E;
	case 4:
		return 0x514;
	case 5:
		return 0x51F;
	case 6:
		return 0x520;
	case 7:
		return 0x521;
	default:
		return -1;
	}
}

// gamemd 0x4E3830 GDlgSupp::RowOfControlA(int) (?)
int GDlgSupp::RowOfControlA(int id)
{
	switch (id) {
	case 0x6A1:
		return 0;
	case 0x510:
		return 1;
	case 0x513:
		return 2;
	case 0x51E:
		return 3;
	case 0x514:
		return 4;
	case 0x51F:
		return 5;
	case 0x520:
		return 6;
	case 0x521:
		return 7;
	default:
		return -1;
	}
}

// gamemd 0x4E41D0 GDlgSupp::ControlBId(int) (?)
int GDlgSupp::ControlBId(int row)
{
	switch (row) {
	case 0:
		return 0x6A2;
	case 1:
		return 0x522;
	case 2:
		return 0x523;
	case 3:
		return 0x524;
	case 4:
		return 0x525;
	case 5:
		return 0x526;
	case 6:
		return 0x527;
	case 7:
		return 0x528;
	default:
		return -1;
	}
}

// gamemd 0x4E4230 GDlgSupp::RowOfControlB(int) (?)
int GDlgSupp::RowOfControlB(int id)
{
	switch (id) {
	case 0x6A2:
		return 0;
	case 0x522:
		return 1;
	case 0x523:
		return 2;
	case 0x524:
		return 3;
	case 0x525:
		return 4;
	case 0x526:
		return 5;
	case 0x527:
		return 6;
	case 0x528:
		return 7;
	default:
		return -1;
	}
}

// gamemd 0x4E4E60 GDlgSupp::ControlCId(int) (?)
int GDlgSupp::ControlCId(int row)
{
	switch (row) {
	case 0:
		return 0x6A3;
	case 1:
		return 0x6A4;
	case 2:
		return 0x6A5;
	case 3:
		return 0x6A6;
	case 4:
		return 0x6A7;
	case 5:
		return 0x6A8;
	case 6:
		return 0x6AA;
	case 7:
		return 0x6AB;
	default:
		return -1;
	}
}

// gamemd 0x4E4EC0 GDlgSupp::RowOfControlC(int) (?)
int GDlgSupp::RowOfControlC(int id)
{
	switch (id) {
	case 0x6A3:
		return 0;
	case 0x6A4:
		return 1;
	case 0x6A5:
		return 2;
	case 0x6A6:
		return 3;
	case 0x6A7:
		return 4;
	case 0x6A8:
		return 5;
	case 0x6AA:
		return 6;
	case 0x6AB:
		return 7;
	default:
		return -1;
	}
}

// gamemd 0x4E5940 GDlgSupp::ControlDId(int) (?)
int GDlgSupp::ControlDId(int row)
{
	switch (row) {
	case 0:
		return 0x76D;
	case 1:
		return 0x76E;
	case 2:
		return 0x76F;
	case 3:
		return 0x770;
	case 4:
		return 0x771;
	case 5:
		return 0x772;
	case 6:
		return 0x773;
	case 7:
		return 0x774;
	default:
		return -1;
	}
}

// gamemd 0x4E59A0 GDlgSupp::RowOfControlD(int) (?)
int GDlgSupp::RowOfControlD(int id)
{
	switch (id) {
	case 0x76D:
		return 0;
	case 0x76E:
		return 1;
	case 0x76F:
		return 2;
	case 0x770:
		return 3;
	case 0x771:
		return 4;
	case 0x772:
		return 5;
	case 0x773:
		return 6;
	case 0x774:
		return 7;
	default:
		return -1;
	}
}

#include "housetype/housetypeclass.h"
#include "library/alpha1.h"
#include "library/alpha7.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/gamma2dropdown.h"
#include "library/library.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"

#include <cstdint>
#include <cstdio>

namespace {

char const SourceFile[] = "D:\\ra2mdpost\\GDlgSupp.cpp"; // 0x8229C0

WideChar const * Text(char const * label, int line)
{
	return StringTable::LoadString(label, nullptr, SourceFile, line); // 0x734E60
}

std::intptr_t Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return Platform::Send_Message(window, message, wParam, lParam); // SendMessageA, 0x7E14A4
}

std::intptr_t AddText(void * window, void const * text)
{
	return Send(window, 0x4C2, 0, static_cast<std::intptr_t>(reinterpret_cast<std::uintptr_t>(text)));
}

// Not a game function: the body three fillers share (0x4E4770, 0x4E5260,
// 0x4E5CB0, each a copy in the executable): the combo emptied and given
// the one text with data -2 and colour -1, selected.
void FillWithOne(void * dialog, int id, char const * label, int line)
{
	void * const combo = Platform::Get_Dialog_Item(dialog, id); // GetDlgItem
	bool const wasHidden = Platform::Show_Window(combo, 0) == 0; // SW_HIDE
	Send(combo, 0x14B, 0, 0); // CB_RESETCONTENT
	Send(combo, 0x4DD, 0, 1);
	Send(combo, 0x4DE, 0, 9);
	std::intptr_t const item = AddText(combo, Text(label, line));
	Send(combo, 0x151, static_cast<std::uintptr_t>(item), -2); // CB_SETITEMDATA
	Send(combo, 0x498, static_cast<std::uintptr_t>(item), -1);
	Send(combo, 0x14E, 0, 0); // CB_SETCURSEL
	Send(combo, 0x4F1, 0, 1);
	if (!wasHidden) {
		Platform::Show_Window(combo, 5); // SW_SHOW
	}
}

// Not a game function: the item data of item `index` (the selection when
// -1), the start of the four getters.
int ItemData(void * dialog, int id, int index)
{
	std::intptr_t item = index;
	if (index == -1) {
		item = Platform::Send_Dialog_Item_Message(dialog, id, 0x147, 0, 0); // CB_GETCURSEL
	}
	return static_cast<int>(Platform::Send_Dialog_Item_Message(dialog, id, 0x150, // CB_GETITEMDATA
		static_cast<std::uintptr_t>(item), 0));
}

// The texts of the start positions and of the fifth team: L"0" .. L"8"
// (0x822BA4 .. 0x822BC4, four bytes apart).
WideChar const Digit0[] = u"0";
WideChar const Digit1[] = u"1";
WideChar const Digit2[] = u"2";
WideChar const Digit3[] = u"3";
WideChar const Digit4[] = u"4";
WideChar const Digit5[] = u"5";
WideChar const Digit6[] = u"6";
WideChar const Digit7[] = u"7";
WideChar const Digit8[] = u"8";

// The text of a colour swatch item (0x822B78: the bytes "ab").
char const SwatchText[] = "ab";

} // namespace

GDlgSupp::Choice GDlgSupp::StartChoices[9]; // 0x8B3F30
GDlgSupp::Choice GDlgSupp::TeamChoices[5]; // 0x8B3FC0
GDlgSupp::Choice GDlgSupp::ColorChoices[9]; // 0x8B4038
int GDlgSupp::ColorValues[9] = {0x0DE2DD, 0x1919FF, 0xE2742A, 0x2ED13E, 0x19A0FF, 0xE6D732, 0xBD2895, 0xEB9AFF, 0x606060}; // 0x8316A8

// gamemd 0x4E38A0 GDlgSupp::SideName(int) (?)
WideChar const * GDlgSupp::SideName(int side)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 MenuText.Status= (Ares 0.1): the country's own.
		if (char const * const label = Library::Gamma1::Status_Label(side)) {
			return Text(label, 0);
		}
	}
	switch (side) {
	case -2:
		return Text("STT:PlayerSideRandom", 0xED);
	case -3:
		return Text("STT:PlayerSideObserver", 0xEF);
	case 0:
		return Text("STT:PlayerSideAmerica", 0xF1);
	case 1:
		return Text("STT:PlayerSideKorea", 0xF3);
	case 2:
		return Text("STT:PlayerSideFrance", 0xF5);
	case 3:
		return Text("STT:PlayerSideGermany", 0xF7);
	case 4:
		return Text("STT:PlayerSideBritain", 0xF9);
	case 5:
		return Text("STT:PlayerSideLibya", 0xFB);
	case 6:
		return Text("STT:PlayerSideIraq", 0xFD);
	case 7:
		return Text("STT:PlayerSideCuba", 0xFF);
	case 8:
		return Text("STT:PlayerSideRussia", 0x101);
	case 9:
		return Text("STT:PlayerSideYuriCountry", 0x103);
	default:
		if constexpr (Library::Points) {
			// LIBRARY Alpha1 NewPlayableCountries (1.02): STT:Countryn.
			if (side > 9 && Library::Alpha1::More_Countries()) {
				char label[32];
				std::snprintf(label, sizeof(label), "STT:Country%d", side);
				return Text(label, 0);
			}
		}
		return nullptr;
	}
}

// gamemd 0x4E3A00 GDlgSupp::FillSideCombo(HWND, int) (?)
void GDlgSupp::FillSideCombo(void * dialog, int id)
{
	void * const combo = Platform::Get_Dialog_Item(dialog, id);
	bool const wasHidden = Platform::Show_Window(combo, 0) == 0;
	Send(combo, 0x14B, 0, 0);
	Send(combo, 0x4DE, 0, 7);
	std::intptr_t const random = AddText(combo, Text("GUI:RandomEx", 0x114));
	Send(combo, 0x151, static_cast<std::uintptr_t>(random), -2);
	int const count = HouseTypeClass::ArrayCount; // 0xA83CA8, read once
	for (int i = 0; i < count; ++i) {
		int at = i;
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 ListIndex (Ares 0.2): the countries in their
			// ListIndex= order, a negative one not listed.
			at = Library::Gamma2::Listed_Country(i, count);
			if (at < 0) {
				continue;
			}
		}
		HouseTypeClass const * const country = HouseTypeClass::ArrayItems[at]; // 0xA83C9C
		if (country == nullptr || !country->Multiplay) { // +0x1A5
			continue;
		}
		if (country->ArrayIndex <= -3 || country->ArrayIndex > 9) { // +0xB8
			bool listed = false;
			if constexpr (Library::Points) {
				// LIBRARY Alpha1 NewPlayableCountries (1.02): the countries
				// past the tenth are offered too; Gamma1 (Ares 0.1) up to
				// the 32nd.
				listed = (country->ArrayIndex > 9 && Library::Alpha1::More_Countries())
					|| Library::Gamma1::Playable_Country(country->ArrayIndex);
			}
			if (!listed) {
				continue;
			}
		}
		if (country->UIName[0] == 0) { // +0x60
			continue;
		}
		std::intptr_t const item = AddText(combo, country->UIName);
		Send(combo, 0x151, static_cast<std::uintptr_t>(item), country->ArrayIndex);
	}
	Send(combo, 0x4F1, 0, 0);
	Send(combo, 0x14E, 0, 0);
	if (!wasHidden) {
		Platform::Show_Window(combo, 5);
	}
}

// gamemd 0x4E3B00 GDlgSupp::FillObserverCombo(HWND, int) (?)
void GDlgSupp::FillObserverCombo(void * dialog, int id)
{
	void * const combo = Platform::Get_Dialog_Item(dialog, id);
	bool const wasHidden = Platform::Show_Window(combo, 0) == 0;
	Send(combo, 0x14B, 0, 0);
	Send(combo, 0x4DE, 0, 7);
	std::intptr_t const item = AddText(combo, Text("GUI:Observer", 0x135));
	Send(combo, 0x151, static_cast<std::uintptr_t>(item), -3);
	Send(combo, 0x14E, 0, 0);
	Send(combo, 0x4F1, 0, 1);
	if (!wasHidden) {
		Platform::Show_Window(combo, 5);
	}
}

// gamemd 0x4E4170 GDlgSupp::SelectedSide(HWND, int, int) (?)
int GDlgSupp::SelectedSide(void * dialog, int id, int index)
{
	int const side = ItemData(dialog, id, index); // SendDlgItemMessageA, 0x7E1490
	bool newCountry = false;
	if constexpr (Library::Points) {
		// LIBRARY Alpha1 NewPlayableCountries (1.02): a country past the
		// tenth is a choice; Gamma1 (Ares 0.1) up to the 32nd.
		newCountry = (side > 9 && side < HouseTypeClass::ArrayCount && Library::Alpha1::More_Countries())
			|| Library::Gamma1::Playable_Country(side);
	}
	if ((side < -3 || side > 9) && !newCountry) {
		MPGameModeClass * const mode = SessionClass::Instance.MPGameMode; // 0xA8B23C
		if (mode != nullptr) {
			return mode->vt_entry_28(); // slot 10
		}
		return -2;
	}
	return side;
}

// gamemd 0x4E42A0 GDlgSupp::ColorName(int) (?)
WideChar const * GDlgSupp::ColorName(int color)
{
	if constexpr (Library::Points) {
		if (color >= 9) {
			return Library::Alpha7::Color_Name(color, nullptr);
		}
		// LIBRARY Gamma2 [Colors] SlotX.Tooltip=, Observer.Tooltip= (Ares
		// 0.2).
		if (char const * const label = Library::Gamma2::Slot_Label(color)) {
			return Text(label, 0);
		}
	}
	switch (color) {
	case -2:
		return Text("STT:PlayerColorRandom", 0x1C1);
	case 0:
		return Text("STT:PlayerColorGold", 0x1C3);
	case 1:
		return Text("STT:PlayerColorRed", 0x1C5);
	case 2:
		return Text("STT:PlayerColorBlue", 0x1C7);
	case 3:
		return Text("STT:PlayerColorGreen", 0x1C9);
	case 4:
		return Text("STT:PlayerColorOrange", 0x1CB);
	case 5:
		return Text("STT:PlayerColorSkyBlue", 0x1CD);
	case 6:
		return Text("STT:PlayerColorPurple", 0x1CF);
	case 7:
		return Text("STT:PlayerColorPink", 0x1D1);
	case 8:
		return Text("STT:PlayerColorObserver", 0x1D3);
	default:
		return nullptr;
	}
}

// gamemd 0x4E43C0 GDlgSupp::InitColorChoices() (?)
void GDlgSupp::InitColorChoices()
{
	ColorChoices[0].Name = Text("GUI:GoldAbbrev", 0x1DB);
	ColorChoices[1].Name = Text("GUI:RedAbbrev", 0x1DC);
	ColorChoices[2].Name = Text("GUI:BlueAbbrev", 0x1DD);
	ColorChoices[3].Name = Text("GUI:GreenAbbrev", 0x1DE);
	ColorChoices[4].Name = Text("GUI:OrangeAbbrev", 0x1DF);
	ColorChoices[5].Name = Text("GUI:SkyBlueAbbrev", 0x1E0);
	ColorChoices[6].Name = Text("GUI:PurpleAbbrev", 0x1E1);
	ColorChoices[7].Name = Text("GUI:PinkAbbrev", 0x1E2);
	ColorChoices[8].Name = Text("GUI:GrayAbbrev", 0x1E3);
	for (int i = 0; i < 9; ++i) {
		ColorChoices[i].Value = ColorValues[i];
		ColorChoices[i].Owner = -1;
	}
	if constexpr (Library::Points) {
		Library::Alpha7::Init_Color_Choices();
	}
}

// gamemd 0x4E4580 GDlgSupp::ColorTaken(int) (?)
bool GDlgSupp::ColorTaken(int index)
{
	if constexpr (Library::Points) {
		bool taken = false;
		if (Library::Alpha7::Color_Taken(index, &taken)) {
			return taken;
		}
	}
	return ColorChoices[index].Owner != -1; // unchecked index
}

// gamemd 0x4E44E0 GDlgSupp::RowColorChoice(int) (?)
int GDlgSupp::RowColorChoice(int id)
{
	int const row = RowOfControlB(id); // in line
	for (int i = 0; i < 9; ++i) {
		if (ColorChoices[i].Owner == row) { // 0x8B4040, 0xC apart
			return i;
		}
	}
	if constexpr (Library::Points) {
		return Library::Alpha7::Row_Color_Choice(row, -1);
	} else {
		return -1;
	}
}

// gamemd 0x4E5A10 GDlgSupp::ColorTip(int) (?)
WideChar const * GDlgSupp::ColorTip(int color)
{
	switch (color) {
	case -2:
		return Text("STT:PlayerColorRandom", 0x422); // 0x822AC4
	case 0:
		return Text("STT:PlayerColorGold", 0x424); // 0x822AB0
	case 1:
		return Text("STT:PlayerColorRed", 0x426); // 0x822A9C
	case 2:
		return Text("STT:PlayerColorBlue", 0x428); // 0x822A88
	case 3:
		return Text("STT:PlayerColorGreen", 0x42A); // 0x822A70
	case 4:
		return Text("STT:PlayerColorObserver", 0x42C); // 0x8229FC
	default:
		return nullptr;
	}
}

// gamemd 0x4E45A0 GDlgSupp::FillColorCombo(HWND, int) (?)
void GDlgSupp::FillColorCombo(void * dialog, int id)
{
	void * const combo = Platform::Get_Dialog_Item(dialog, id);
	bool const wasHidden = Platform::Show_Window(combo, 0) == 0;
	Send(combo, 0x14B, 0, 0);
	Send(combo, 0x4DD, 0, 1);
	Send(combo, 0x4DE, 0, 9);
	std::intptr_t const random = AddText(combo, Text("GUI:RandomAsSymbols", 0x20A));
	Send(combo, 0x151, static_cast<std::uintptr_t>(random), -2);
	Send(combo, 0x498, static_cast<std::uintptr_t>(random), -1);
	int const row = RowOfControlB(id); // inline in the executable
	std::intptr_t selected = 0;
	for (int i = 0; i < 8; ++i) {
		int const owner = ColorChoices[i].Owner;
		bool const own = owner == row;
		if (own || owner == -1) {
			std::intptr_t const item = AddText(combo, SwatchText);
			Send(combo, 0x498, static_cast<std::uintptr_t>(item), ColorChoices[i].Value);
			Send(combo, 0x151, static_cast<std::uintptr_t>(item), i);
			if (own) {
				selected = item;
			}
		}
	}
	if constexpr (Library::Points) {
		selected = Library::Alpha7::Fill_Extra_Colors(combo, row, SwatchText, selected);
	}
	Send(combo, 0x14E, static_cast<std::uintptr_t>(selected), 0);
	Send(combo, 0x4F1, 0, 0);
	if (!wasHidden) {
		Platform::Show_Window(combo, 5);
	}
}

// gamemd 0x4E4770 GDlgSupp::FillRandomColorCombo(HWND, int) (?)
void GDlgSupp::FillRandomColorCombo(void * dialog, int id)
{
	FillWithOne(dialog, id, "GUI:RandomAsSymbols", 0x237);
}

// gamemd 0x4E4E20 GDlgSupp::SelectedColor(HWND, int, int) (?)
int GDlgSupp::SelectedColor(void * dialog, int id, int index)
{
	return ItemData(dialog, id, index);
}

// gamemd 0x4E4F30 GDlgSupp::HostStartText() (?)
WideChar const * GDlgSupp::HostStartText()
{
	return Text("STT:HostComboStart", 0x2EB);
}

// gamemd 0x4E4F50 GDlgSupp::InitStartChoices() (?)
void GDlgSupp::InitStartChoices()
{
	StartChoices[0].Name = Digit1;
	StartChoices[1].Name = Digit2;
	StartChoices[2].Name = Digit3;
	StartChoices[3].Name = Digit4;
	StartChoices[4].Name = Digit5;
	StartChoices[5].Name = Digit6;
	StartChoices[6].Name = Digit7;
	StartChoices[7].Name = Digit8;
	StartChoices[8].Name = Digit0;
	for (Choice & choice : StartChoices) {
		choice.Owner = -1;
	}
}

// gamemd 0x4E4FC0 GDlgSupp::ResetStartChoices(int) (?)
void GDlgSupp::ResetStartChoices(int open)
{
	// Modelling: the executable writes past the nine entries for a count
	// above nine (a map claiming more starts) and before them for a
	// negative one, into the globals next to 0x8B3F38; those are not laid
	// out here as there, so what such a write would hit cannot be copied.
	// Here only the nine are written.
	for (int i = 0; i < open && i < 9; ++i) {
		StartChoices[i].Owner = -1;
	}
	if (open < 9) {
		for (int i = open < 0 ? 0 : open; i < 9; ++i) {
			StartChoices[i].Owner = -2;
		}
	}
}

// gamemd 0x4E50A0 GDlgSupp::StartTaken(int) (?)
bool GDlgSupp::StartTaken(int index)
{
	return StartChoices[index].Owner != -1; // unchecked index
}

// gamemd 0x4E5000 GDlgSupp::RowStartChoice(int) (?)
int GDlgSupp::RowStartChoice(int id)
{
	int const row = RowOfControlC(id); // in line
	for (int i = 0; i < 9; ++i) {
		if (StartChoices[i].Owner == row) { // 0x8B3F38, 0xC apart
			return i;
		}
	}
	return -1;
}

// gamemd 0x4E5B40 GDlgSupp::TeamTaken(int) (?)
bool GDlgSupp::TeamTaken(int index)
{
	return TeamChoices[index].Owner != -1; // 0x8B3FC8; unchecked index
}

// gamemd 0x4E50C0 GDlgSupp::FillStartCombo(HWND, int) (?)
void GDlgSupp::FillStartCombo(void * dialog, int id)
{
	void * const combo = Platform::Get_Dialog_Item(dialog, id);
	bool const wasHidden = Platform::Show_Window(combo, 0) == 0;
	Send(combo, 0x14B, 0, 0);
	Send(combo, 0x4DD, 0, 1);
	Send(combo, 0x4DE, 0, 9);
	std::intptr_t const random = AddText(combo, Text("GUI:RandomAsSymbols", 0x341));
	Send(combo, 0x151, static_cast<std::uintptr_t>(random), -2);
	int const row = RowOfControlC(id); // inline in the executable
	std::intptr_t selected = 0;
	for (int i = 0; i < 8; ++i) {
		int const owner = StartChoices[i].Owner;
		if (owner == row || owner == -1) {
			std::intptr_t const item = AddText(combo, StartChoices[i].Name);
			Send(combo, 0x151, static_cast<std::uintptr_t>(item), i);
			if (owner == row) {
				selected = item;
			}
		}
	}
	Send(combo, 0x14E, static_cast<std::uintptr_t>(selected), 0);
	Send(combo, 0x4F1, 0, 0);
	if (!wasHidden) {
		Platform::Show_Window(combo, 5);
	}
}

// gamemd 0x4E5260 GDlgSupp::FillRandomStartCombo(HWND, int) (?)
void GDlgSupp::FillRandomStartCombo(void * dialog, int id)
{
	FillWithOne(dialog, id, "GUI:RandomAsSymbols", 0x36C);
}

// gamemd 0x4E5900 GDlgSupp::SelectedStart(HWND, int, int) (?)
int GDlgSupp::SelectedStart(void * dialog, int id, int index)
{
	return ItemData(dialog, id, index);
}

// gamemd 0x4E5AC0 GDlgSupp::InitTeamChoices() (?)
void GDlgSupp::InitTeamChoices()
{
	TeamChoices[0].Name = Text("LETTER_A", 0x437);
	TeamChoices[1].Name = Text("LETTER_B", 0x438);
	TeamChoices[2].Name = Text("LETTER_C", 0x439);
	TeamChoices[3].Name = Text("LETTER_D", 0x43A);
	TeamChoices[4].Name = Digit0;
}

// gamemd 0x4E5CB0 GDlgSupp::FillNoTeamCombo(HWND, int) (?)
void GDlgSupp::FillNoTeamCombo(void * dialog, int id)
{
	FillWithOne(dialog, id, "GUI:NoneAsSymbols", 0x48D);
}

// gamemd 0x4E6030 GDlgSupp::SelectedTeam(HWND, int, int) (?)
int GDlgSupp::SelectedTeam(void * dialog, int id, int index)
{
	return ItemData(dialog, id, index);
}

// ---- Wave 14a (dialog pass): the per-row functions -------------------------

#include "graphics/surface.h"
#include "session/nodenametype.h"
#include "session/wol.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"

namespace {

// The game is a LAN or internet one (SessionClass GameMode 3 or 4).
bool IsNetworkGame()
{
	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	return mode == 3 || mode == 4;
}

// The node of player row `row` (0xA8DA90, read unchecked by row in the
// executable: a row outside 0..7 reads past the eight, e.g. OwnRow -1 the
// word before them). FIX GDlgRowNodeBound (see SelectPlayerColor) gives
// such a row no node.
NodeNameType * RowNode(int row)
{
	if constexpr (Fixes::Enabled) {
		// FIX GDlgRowNodeBound (see SelectPlayerColor)
		if (row < 0 || row >= 8) {
			return nullptr;
		}
	}
	NodeNameType * const * const rows = SessionClass::Instance.PlayerRowNodes;
	return rows[row]; // unchecked
}

// Not a game function: the fillers' observer test (inline in each), in a
// network game the row's node is the open observer placeholder OR an
// observer. Modelling: a null node that is not the placeholder is not an
// observer (the original reads its flag through null; in a network game
// the lobby fills every row with a node or a placeholder before any combo
// is filled, so only a headless host has null rows here).
bool FillerRowIsObserver(int row)
{
	if (!IsNetworkGame()) {
		return false;
	}
	NodeNameType * const node = RowNode(row);
	if (node == NodeNameType::OpenObserverSlot) { // 0xAC11B4
		return true;
	}
	return node != nullptr && node->SpectatorFlag == 0xFFFFFFFFu; // +0x6B
}

// Not a game function: the "select the player's" test (inline in each),
// in a network game the row's node is the open observer placeholder AND
// an observer. Modelling: a null placeholder is not read (the original
// reads its flag through null; the lobby makes the placeholders before
// any combo is filled, so only a headless host lacks them).
bool SelectRowIsObserver(int row)
{
	if (!IsNetworkGame()) {
		return false;
	}
	NodeNameType * const node = RowNode(row);
	return node == NodeNameType::OpenObserverSlot && node != nullptr && node->SpectatorFlag == 0xFFFFFFFFu;
}

// Not a game function: the shared body of SelectColor / SelectStart (one
// copy each in the executable over its own table): the combo hidden, the
// row's old choice freed, the item with `value` selected and, unless -2,
// held by the row; the combo shown again when it was visible.
void SelectAndHold(void * dialog, int id, int value, GDlgSupp::Choice (&choices)[9], int row)
{
	void * const combo = Platform::Get_Dialog_Item(dialog, id); // GetDlgItem
	bool const wasVisible = Platform::Show_Window(combo, 0) != 0; // SW_HIDE
	// The search stops at the first choice the row holds (the "index !=
	// -1" test after it is always true).
	for (GDlgSupp::Choice & choice : choices) {
		if (choice.Owner == row) {
			choice.Owner = -1;
			break;
		}
	}
	std::intptr_t const count = Platform::Send_Dialog_Item_Message(dialog, id, 0x146, 0, 0); // CB_GETCOUNT
	for (std::intptr_t item = 0; item < count; ++item) {
		std::intptr_t const data = Platform::Send_Dialog_Item_Message(dialog, id, 0x150, // CB_GETITEMDATA
			static_cast<std::uintptr_t>(item), 0);
		if (data == value) {
			Platform::Send_Dialog_Item_Message(dialog, id, 0x14E, static_cast<std::uintptr_t>(item), 0); // CB_SETCURSEL
			if (data != -2) {
				// Unchecked in the executable: a value outside the nine
				// choices writes before or past the table.
				bool hold = true;
				if constexpr (Fixes::Enabled) {
					// FIX GDlgHoldChoiceBound (see SelectColor)
					hold = data >= 0 && data < 9;
				}
				if (hold) {
					GDlgSupp::Choice * const table = choices;
					table[data].Owner = row; // unchecked
				}
			}
			break;
		}
	}
	if (wasVisible) {
		Platform::Show_Window(combo, 5); // SW_SHOW
	}
}

// Not a game function: the shared body of TakeSelectedColor /
// TakeSelectedStart: the row's old choice freed, the selected item's
// choice held by the row unless it is -2. Data outside the nine choices
// (CB_ERR -1 with nothing selected) writes before or past the table, as in
// the original; FIX GDlgTakeChoiceBound (see TakeSelectedColor) writes
// nothing.
void TakeSelected(void * dialog, int id, GDlgSupp::Choice (&choices)[9], int row)
{
	for (GDlgSupp::Choice & choice : choices) {
		if (choice.Owner == row) {
			choice.Owner = -1;
			break;
		}
	}
	std::intptr_t const item = Platform::Send_Dialog_Item_Message(dialog, id, 0x147, 0, 0); // CB_GETCURSEL
	std::intptr_t const data = Platform::Send_Dialog_Item_Message(dialog, id, 0x150, // CB_GETITEMDATA
		static_cast<std::uintptr_t>(item), 0);
	bool take = data != -2;
	if constexpr (Fixes::Enabled) {
		// FIX GDlgTakeChoiceBound (see TakeSelectedColor)
		take = take && data >= 0 && data < 9;
	}
	if (take) {
		GDlgSupp::Choice * const table = choices;
		table[data].Owner = row; // unchecked
	}
}

// Not a game function: selects the item whose data is `value` in combo
// `id` (hidden meanwhile, shown again when it was visible), the start of
// SelectPlayerSide and SelectSide.
void SelectItem(void * dialog, int id, int value)
{
	void * const combo = Platform::Get_Dialog_Item(dialog, id);
	bool const wasVisible = Platform::Show_Window(combo, 0) != 0;
	std::intptr_t const count = Platform::Send_Dialog_Item_Message(dialog, id, 0x146, 0, 0); // CB_GETCOUNT
	for (std::intptr_t item = 0; item < count; ++item) {
		std::intptr_t const data = Platform::Send_Dialog_Item_Message(dialog, id, 0x150,
			static_cast<std::uintptr_t>(item), 0);
		if (data == value) {
			Platform::Send_Dialog_Item_Message(dialog, id, 0x14E, static_cast<std::uintptr_t>(item), 0); // CB_SETCURSEL
			break;
		}
	}
	if (wasVisible) {
		Platform::Show_Window(combo, 5);
	}
}

// The picture files of the pings and the flags (the pointers at 0x844B18..
// 0x844B20 and 0x844AE8..0x844B14).
char const PingGreen[] = "pingg.pcx";
char const PingYellow[] = "pingy.pcx";
char const PingRed[] = "pingr.pcx";

} // namespace

// gamemd 0x4E34A0 GDlgSupp::ShowPing(HWND, int, int) (?)
void GDlgSupp::ShowPing(void * dialog, int row, int ping)
{
	void * const window = Platform::Get_Dialog_Item(dialog, GDlgSupp::PingId(row)); // GetDlgItem; 0x4E3440 in line
	BSurface * picture = nullptr;
	if (ping == 0) {
		picture = PCX::Instance.GetSurface(PingGreen, nullptr); // 0xAC4848
	} else if (ping == 1) {
		picture = PCX::Instance.GetSurface(PingYellow, nullptr);
	} else if (ping == 2) {
		picture = PCX::Instance.GetSurface(PingRed, nullptr);
	}
	// GetDlgItem answers null, not -1, for a missing control: a null window
	// is passed on (quirk kept). The answer in EAX is left over from the
	// calls; no caller reads it.
	if (window != reinterpret_cast<void *>(static_cast<std::intptr_t>(-1))) {
		OwnerDraw::SetStaticPCX(window, picture);
	}
}

// gamemd 0x4E33F0 GDlgSupp::PingPicture(int) (?)
BSurface * GDlgSupp::PingPicture(int ping)
{
	switch (ping) {
	case 0:
		return PCX::Instance.GetSurface(PingGreen, nullptr); // 0x844B18; 0xAC4848, 0x6BA140
	case 1:
		return PCX::Instance.GetSurface(PingYellow, nullptr); // 0x844B1C
	case 2:
		return PCX::Instance.GetSurface(PingRed, nullptr); // 0x844B20
	default:
		return nullptr;
	}
}

// gamemd 0x4E3560 GDlgSupp::SideIcon(int) (?)
BSurface * GDlgSupp::SideIcon(int side)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 File.Flag= (Ares 0.1): the country's own.
		if (BSurface * const own = Library::Gamma1::Country_Flag(side)) {
			return own;
		}
	}
	switch (side) {
	case -2:
		return PCX::Instance.GetSurface("rani.pcx", nullptr);
	case 0:
		return PCX::Instance.GetSurface("usai.pcx", nullptr);
	case 1:
		return PCX::Instance.GetSurface("japi.pcx", nullptr);
	case 2:
		return PCX::Instance.GetSurface("frai.pcx", nullptr);
	case 3:
		return PCX::Instance.GetSurface("geri.pcx", nullptr);
	case 4:
		return PCX::Instance.GetSurface("gbri.pcx", nullptr);
	case 5:
		return PCX::Instance.GetSurface("djbi.pcx", nullptr);
	case 6:
		return PCX::Instance.GetSurface("arbi.pcx", nullptr);
	case 7:
		return PCX::Instance.GetSurface("lati.pcx", nullptr);
	case 8:
		return PCX::Instance.GetSurface("rusi.pcx", nullptr);
	case -3:
		return PCX::Instance.GetSurface("obsi.pcx", nullptr);
	case 9:
		return PCX::Instance.GetSurface("yrii.pcx", nullptr);
	default:
		if constexpr (Library::Points) {
			// LIBRARY Alpha1 NewPlayableCountries (1.02): cn_flag.pcx.
			if (side > 9 && Library::Alpha1::More_Countries()) {
				return Library::Alpha1::Country_Flag(side);
			}
		}
		return nullptr; // xor eax, eax
	}
}

// gamemd 0x4E3690 GDlgSupp::UpdateSideIcon(HWND, int) (?)
void GDlgSupp::UpdateSideIcon(void * dialog, int row)
{
	void * const icon = Platform::Get_Dialog_Item(dialog, ControlEId(row)); // inline
	int const side = SelectedSide(dialog, ControlAId(row), -1);           // inline
	OwnerDraw::SetStaticPCX(icon, SideIcon(side)); // a tail jump
}

// gamemd 0x4E3B90 GDlgSupp::FillSideCombos(HWND) (?)
void GDlgSupp::FillSideCombos(void * dialog)
{
	for (int row = 0; row < 8; ++row) {
		// Quirk kept: the control asked is the row number itself (EDX =
		// row), not the row's name combo.
		std::intptr_t const data = NetShare::ComboItemData(dialog, row, -1); // 0x5E9B20
		NodeNameType * const placeholder = NodeNameType::OpenObserverSlot;   // 0xAC11B4
		bool const observer = placeholder != nullptr
			&& data == static_cast<std::intptr_t>(reinterpret_cast<std::uintptr_t>(placeholder));
		int const id = ControlAId(row); // inline
		if (observer) {
			FillObserverCombo(dialog, id); // inline, the same calls
		} else {
			FillSideCombo(dialog, id);
		}
	}
}

// gamemd 0x4E3CE0 GDlgSupp::SelectPlayerSide(HWND, int) (?)
void GDlgSupp::SelectPlayerSide(void * dialog, int row)
{
	SessionClass const & session = SessionClass::Instance;
	int side = session.Side; // +0x184
	if (session.Side2 == -2 || session.Side2 == -3) { // +0x188
		side = session.Side2;
	}
	int const id = ControlAId(row); // inline
	SelectItem(dialog, id, side);
	UpdateSideIcon(dialog, RowOfControlA(id)); // inline
}

// gamemd 0x4E3F70 GDlgSupp::SelectSide(HWND, int, int) (?)
void GDlgSupp::SelectSide(void * dialog, int id, int side)
{
	SelectItem(dialog, id, side);
	UpdateSideIcon(dialog, RowOfControlA(id)); // inline
}

// gamemd 0x4E4820 GDlgSupp::FillColorCombos(HWND) (?)
void GDlgSupp::FillColorCombos(void * dialog)
{
	for (int row = 0; row < 8; ++row) {
		int const id = ControlBId(row); // inline
		if (FillerRowIsObserver(row)) {
			FillRandomColorCombo(dialog, id);
		} else {
			FillColorCombo(dialog, id);
		}
	}
}

// gamemd 0x4E48E0 GDlgSupp::SelectPlayerColor(HWND, int) (?)
void GDlgSupp::SelectPlayerColor(void * dialog, int row)
{
	SessionClass const & session = SessionClass::Instance;
	int color = session.Color; // +0x17C
	if (session.Color2 == -2) { // +0x180
		color = -2;
	}
	int const id = ControlBId(row); // inline
	// FIX GDlgRowNodeBound: the executable reads the node of a row outside 0..7 (OwnRow -1 when this computer has no row) past the eight row nodes; C++ cannot reproduce those words (host pointers are wider; the default reads past this table); this gives such a row no node. (The same in SelectPlayerStart and SelectPlayerTeam.)
	if (SelectRowIsObserver(row)) {
		color = 8;
	}
	SelectColor(dialog, id, color);
}

// gamemd 0x4E49A0 GDlgSupp::SelectColor(HWND, int, int) (?)
void GDlgSupp::SelectColor(void * dialog, int id, int color)
{
	// FIX GDlgHoldChoiceBound: the executable makes the row the owner of a selected value outside the nine choices unchecked (before or past the table; C++ cannot reproduce which globals that lands on, the default writes past this table); this writes nothing. (The same in SelectStart.)
	if constexpr (Library::Points) {
		if (Library::Alpha7::Select_Color(dialog, id, color, RowOfControlB(id))) {
			FillColorCombos(dialog);
			return;
		}
	}
	SelectAndHold(dialog, id, color, ColorChoices, RowOfControlB(id)); // 0x8B4040, inline
	FillColorCombos(dialog); // inline
}

// gamemd 0x4E4C20 GDlgSupp::TakeSelectedColor(HWND, int) (?)
void GDlgSupp::TakeSelectedColor(void * dialog, int id)
{
	// FIX GDlgTakeChoiceBound: the executable makes the row the owner of the selected item's data unchecked, CB_ERR (-1, nothing selected) included (before or past the table; C++ cannot reproduce which globals that lands on, the default writes past this table); this writes nothing for data outside the nine choices. (The same in TakeSelectedStart.)
	if constexpr (Library::Points) {
		if (Library::Alpha7::Take_Selected_Color(dialog, id, RowOfControlB(id))) {
			FillColorCombos(dialog);
			return;
		}
	}
	TakeSelected(dialog, id, ColorChoices, RowOfControlB(id));
	FillColorCombos(dialog); // inline
}

// gamemd 0x4E5310 GDlgSupp::FillStartCombos(HWND) (?)
void GDlgSupp::FillStartCombos(void * dialog)
{
	for (int row = 0; row < 8; ++row) {
		int const id = ControlCId(row); // inline
		if (FillerRowIsObserver(row)) {
			FillRandomStartCombo(dialog, id);
		} else {
			FillStartCombo(dialog, id);
		}
	}
}

// gamemd 0x4E53D0 GDlgSupp::SelectPlayerStart(HWND, int) (?)
void GDlgSupp::SelectPlayerStart(void * dialog, int row)
{
	int start = -2;
	int const id = ControlCId(row); // inline
	if (SelectRowIsObserver(row)) {
		start = 8;
	}
	SelectStart(dialog, id, start);
}

// gamemd 0x4E5480 GDlgSupp::SelectStart(HWND, int, int) (?)
void GDlgSupp::SelectStart(void * dialog, int id, int start)
{
	SelectAndHold(dialog, id, start, StartChoices, RowOfControlC(id)); // 0x8B3F38, inline
	FillStartCombos(dialog); // inline
}

// gamemd 0x4E5700 GDlgSupp::TakeSelectedStart(HWND, int) (?)
void GDlgSupp::TakeSelectedStart(void * dialog, int id)
{
	TakeSelected(dialog, id, StartChoices, RowOfControlC(id));
	FillStartCombos(dialog); // inline
}

// gamemd 0x4E5B60 GDlgSupp::FillTeamCombo(HWND, int) (?)
void GDlgSupp::FillTeamCombo(void * dialog, int id)
{
	void * combo = Platform::Get_Dialog_Item(dialog, id);
	bool const wasVisible = Platform::Show_Window(combo, 0) != 0;
	Send(combo, 0x14B, 0, 0); // CB_RESETCONTENT
	Send(combo, 0x4DD, 0, 1);
	Send(combo, 0x4DE, 0, 9);
	int line = 0;
	if (IsNetworkGame()) {
		MPGameModeClass * const mode = SessionClass::Instance.MPGameMode; // 0xA8B23C
		if (mode != nullptr && mode->vt_entry_2C() < 0) { // slot 11
			line = 0x456;
		}
	} else {
		MPGameModeClass * const mode = NetShare::ChosenMode(); // 0x5E2F80
		if (mode != nullptr && mode->vt_entry_2C() < 0) {
			line = 0x45F;
		}
	}
	if (line != 0) {
		std::intptr_t const item = AddText(combo, Text("GUI:NoneAsSymbols", line));
		Send(combo, 0x151, static_cast<std::uintptr_t>(item), -2); // CB_SETITEMDATA
	}
	// The loop runs to 0x8B3FF0: the first four choices, not the fifth.
	for (int team = 0; team < 4; ++team) {
		std::intptr_t const item = AddText(combo, TeamChoices[team].Name); // 0x8B3FC0
		Send(combo, 0x151, static_cast<std::uintptr_t>(item), team);
	}
	Send(combo, 0x14E, 0, 0); // CB_SETCURSEL
	Send(combo, 0x4F1, 0, 0);
	if (SessionClass::Instance.GameMode == 4 && WOL::IsTeamLockedGame()) { // 0x77D970
		Platform::Show_Window(combo, 0);
		combo = Platform::Get_Dialog_Item(dialog, 0x794);
		Platform::Show_Window(combo, 0);
		return;
	}
	if (wasVisible) {
		Platform::Show_Window(combo, 5);
	}
}

// gamemd 0x4E5D60 GDlgSupp::FillTeamCombos(HWND) (?)
void GDlgSupp::FillTeamCombos(void * dialog)
{
	for (int row = 0; row < 8; ++row) {
		int const id = ControlDId(row); // inline
		if (FillerRowIsObserver(row)) {
			FillNoTeamCombo(dialog, id);
		} else {
			FillTeamCombo(dialog, id);
		}
	}
}

// gamemd 0x4E5E20 GDlgSupp::SelectPlayerTeam(HWND, int) (?)
void GDlgSupp::SelectPlayerTeam(void * dialog, int row)
{
	int team = -1;
	int const id = ControlDId(row); // inline
	if (SelectRowIsObserver(row)) {
		team = 4;
	}
	SelectTeam(dialog, id, team);
}

// gamemd 0x4E5ED0 GDlgSupp::SelectTeam(HWND, int, int) (?)
void GDlgSupp::SelectTeam(void * dialog, int id, int team)
{
	void * combo = Platform::Get_Dialog_Item(dialog, id);
	bool const wasVisible = Platform::Show_Window(combo, 0) != 0;
	std::intptr_t const count = Platform::Send_Dialog_Item_Message(dialog, id, 0x146, 0, 0); // CB_GETCOUNT
	for (std::intptr_t item = 0; item < count; ++item) {
		std::intptr_t const data = Platform::Send_Dialog_Item_Message(dialog, id, 0x150,
			static_cast<std::uintptr_t>(item), 0);
		if (data == team) {
			Platform::Send_Dialog_Item_Message(dialog, id, 0x14E, static_cast<std::uintptr_t>(item), 0);
			if (data != -2) {
				// 0x8B3FC8: TeamChoices[data].Owner = the row (RowOfControlD,
				// inline); the old team is not freed. Unchecked: data
				// outside the five choices writes before or past the table.
				bool hold = true;
				if constexpr (Fixes::Enabled) {
					// FIX GDlgTeamChoiceBound: the executable makes the row the owner of a selected team outside the five choices unchecked (before or past the table; C++ cannot reproduce which globals that lands on, the default writes past this table); this writes nothing.
					hold = data >= 0 && data < 5;
				}
				if (hold) {
					Choice * const table = TeamChoices;
					table[data].Owner = RowOfControlD(id); // unchecked
				}
			}
			break;
		}
	}
	if (SessionClass::Instance.GameMode == 4 && WOL::IsTeamLockedGame()) { // 0x77D970
		Platform::Show_Window(combo, 0);
		combo = Platform::Get_Dialog_Item(dialog, 0x794);
		Platform::Show_Window(combo, 0);
		return;
	}
	if (wasVisible) {
		Platform::Show_Window(combo, 5);
	}
}
