// Library Gamma 2 (Ares 0.2): "Menu Button Customization" (docs/LIBRARIES.md,
// Gamma 2's UI rows): uimd.ini's [UISettings] SinglePlayerButton=,
// NetworkButton=, WWOnlineButton=, MoviesAndCreditsButton=,
// CampaignButton=, SkirmishButton=, SneakPeeksButton=, PlayMoviesButton=,
// ViewCreditsButton= (default, disable, hide, message, credits, sneakpeek),
// applied by the main, single player and extras menus' procedures.
// Not game functions: no addresses.
#include "library/gamma2menu.h"
#include "library/gamma2.h"
#include "library/gamma6.h"

#include "file/ccfileclass.h"
#include "ini/cciniclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "text/stricmp.h"
#include "text/stringtable.h"
#include "ui/wwmessagebox.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>
#include <vector>

namespace Library {
namespace Gamma2 {

namespace {

struct MenuButton
{
	char const * Key; // the [UISettings] key
	int Menu;         // 0 main, 1 single player, 2 extras
	int Id;           // the button's control
};

MenuButton const Buttons[] = {
	{"SinglePlayerButton", 0, 0x683},
	{"WWOnlineButton", 0, 0x684},
	{"NetworkButton", 0, 0x578},
	{"MoviesAndCreditsButton", 0, 0x686},
	{"CampaignButton", 1, 0x688},
	{"SkirmishButton", 1, 0x579},
	{"SneakPeeksButton", 2, 0x68D},
	{"PlayMoviesButton", 2, 0x68E},
	{"ViewCreditsButton", 2, 0x68F},
};
int const ButtonCount = sizeof(Buttons) / sizeof(Buttons[0]);

// The buttons of each menu's column, the customizable ones among them.
int const MainColumn[] = {0x683, 0x684, 0x578, 0x686, 0x55C, 0x3EE};
int const SingleColumn[] = {0x688, 0x689, 0x579, 0x68A, 0x686};
int const ExtrasColumn[] = {0x68D, 0x68E, 0x68F, 0x686};

int Actions[ButtonCount] = {};
bool Read = false;

int Action_Of(char const * value)
{
	static char const * const Names[] = {"default", "disable", "hide", "message", "credits", "sneakpeek"};
	for (int i = 0; i < 6; ++i) {
		if (Game_stricmp(value, Names[i]) == 0) {
			return i;
		}
	}
	return Menu_Default;
}

void Read_Settings()
{
	if (Read) {
		return;
	}
	Read = true;
	CCINIClass ui;
	CCFileClass file("UIMD.INI");
	if (file.Exists(false)) {
		ui.ReadCCFile(&file, false, false);
	}
	Read_Menu_Buttons(&ui);
	// Gamma 6 (Ares 0.8): [VersionInfo] for the debug log.
	Gamma6::Read_Version(&ui);
}

int Button_Of(int menu, int id)
{
	for (int i = 0; i < ButtonCount; ++i) {
		if (Buttons[i].Menu == menu && Buttons[i].Id == id) {
			return i;
		}
	}
	return -1;
}

struct Placed
{
	void * Window;
	int Id;
	LTRBStruct Rect;
};

// Hidden buttons gone, the column's others take its places from the top.
void Lay_Out(void * dialog, int menu)
{
	int const * column = MainColumn;
	int count = sizeof(MainColumn) / sizeof(int);
	if (menu == 1) {
		column = SingleColumn;
		count = sizeof(SingleColumn) / sizeof(int);
	} else if (menu == 2) {
		column = ExtrasColumn;
		count = sizeof(ExtrasColumn) / sizeof(int);
	}
	Point2D origin{0, 0};
	Platform::Client_To_Screen(dialog, &origin);
	std::vector<Placed> buttons;
	for (int i = 0; i < count; ++i) {
		void * const window = Platform::Get_Dialog_Item(dialog, column[i]);
		if (window == nullptr) {
			continue;
		}
		Placed placed{window, column[i], {}};
		Platform::Get_Window_Rect(window, &placed.Rect);
		placed.Rect.Left -= origin.X;
		placed.Rect.Right -= origin.X;
		placed.Rect.Top -= origin.Y;
		placed.Rect.Bottom -= origin.Y;
		buttons.push_back(placed);
	}
	std::stable_sort(buttons.begin(), buttons.end(),
		[](Placed const & a, Placed const & b) { return a.Rect.Top < b.Rect.Top; });
	std::size_t slot = 0;
	bool moved = false;
	for (Placed const & button : buttons) {
		int const index = Button_Of(menu, button.Id);
		if (index != -1 && Actions[index] == Menu_Hide) {
			Platform::Show_Window(button.Window, 0); // SW_HIDE
			moved = true;
			continue;
		}
		if (moved) {
			// SWP_NOSIZE, SWP_NOZORDER, SWP_NOACTIVATE.
			Platform::Set_Window_Pos(button.Window, nullptr, button.Rect.Left, buttons[slot].Rect.Top, -1, -1, 0x15);
		}
		++slot;
	}
}

} // namespace

void Read_Menu_Buttons(INIClass * ui)
{
	for (int i = 0; i < ButtonCount; ++i) {
		Actions[i] = Menu_Default;
		char value[0x40];
		if (ui != nullptr && ui->ReadString("UISettings", Buttons[i].Key, "", value, sizeof value) != 0) {
			Actions[i] = Action_Of(value);
		}
	}
	Read = true;
}

int Menu_Action(int menu, int id)
{
	if (!In_Series()) {
		return Menu_Default;
	}
	Read_Settings();
	int const index = Button_Of(menu, id);
	return index != -1 ? Actions[index] : Menu_Default;
}

std::string Menu_Message_Label(int menu, int id)
{
	int const index = Button_Of(menu, id);
	if (index == -1) {
		return std::string();
	}
	std::string label = std::string("TXT_") + Buttons[index].Key + "_MSG";
	for (char & c : label) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return label;
}

bool Menu_Hook(void * dialog, int menu, unsigned message, std::uintptr_t wParam, int * answer)
{
	if (!In_Series()) {
		return false;
	}
	if (message == 0x497) { // the dialog's start
		Read_Settings();
		for (int i = 0; i < ButtonCount; ++i) {
			if (Buttons[i].Menu == menu && Actions[i] == Menu_Disable) {
				if (void * const button = Platform::Get_Dialog_Item(dialog, Buttons[i].Id)) {
					Platform::Enable_Window(button, 0);
				}
			}
		}
		Lay_Out(dialog, menu);
		return false;
	}
	if (message != 0x111) {
		return false;
	}
	int const id = static_cast<int>(wParam & 0xFFFF);
	switch (Menu_Action(menu, id)) {
	case Menu_Disable:
	case Menu_Hide:
		return true;
	case Menu_Message: {
		std::string const label = Menu_Message_Label(menu, id);
		WideChar const * const text = StringTable::LoadString(label.c_str(), nullptr, "gamma2menu.cpp", 0);
		WideChar const * const ok = StringTable::LoadString("TXT_OK", nullptr, "gamma2menu.cpp", 0);
		WWMessageBox box(u" ");
		box.Process(text, ok, nullptr, nullptr, false);
		return true;
	}
	case Menu_Credits:
		if (answer != nullptr) {
			*answer = 0xF;
		}
		return true;
	case Menu_Sneak_Peek:
		if (answer != nullptr) {
			*answer = 0xD;
		}
		return true;
	default:
		return false;
	}
}

void Reset_Menu()
{
	Read = false;
	for (int & action : Actions) {
		action = Menu_Default;
	}
}

} // namespace Gamma2
} // namespace Library
