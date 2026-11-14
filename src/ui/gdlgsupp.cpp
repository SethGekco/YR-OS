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
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"

#include <cstdint>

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

// The colours' COLORREFs (the table at 0x8316A8): gold, red, blue, green,
// orange, sky blue, purple, pink, gray.
int const ColorValues[9] = {
	0x0DE2DD, 0x1919FF, 0xE2742A, 0x2ED13E, 0x19A0FF, 0xE6D732, 0xBD2895, 0xEB9AFF, 0x606060,
};

// The text of a colour swatch item (0x822B78: the bytes "ab").
char const SwatchText[] = "ab";

} // namespace

GDlgSupp::Choice GDlgSupp::StartChoices[9];
GDlgSupp::Choice GDlgSupp::TeamChoices[5];
GDlgSupp::Choice GDlgSupp::ColorChoices[9];

// gamemd 0x4E38A0 GDlgSupp::SideName(int) (?)
WideChar const * GDlgSupp::SideName(int side)
{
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
		HouseTypeClass const * const country = HouseTypeClass::ArrayItems[i]; // 0xA83C9C
		if (country == nullptr || !country->Multiplay) { // +0x1A5
			continue;
		}
		if (country->ArrayIndex <= -3 || country->ArrayIndex > 9) { // +0xB8
			continue;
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
	if (side < -3 || side > 9) {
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
}

// gamemd 0x4E4580 GDlgSupp::ColorTaken(int) (?)
bool GDlgSupp::ColorTaken(int index)
{
	return ColorChoices[index].Owner != -1; // unchecked index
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
	// The original writes past the nine entries for a count above nine and
	// before them for a negative one; here only the nine are written.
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
