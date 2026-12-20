#include "library/beta2.h"

#include "file/ccfileclass.h"
#include "graphicmenu/graphicmenu.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "runtime/wstring.h"

#include <cctype>
#include <cstdio>
#include <string>

// Not game functions: library Beta 2's main menu (NewMenus.htm); beta2.h.

namespace Library {
namespace Beta2 {

namespace {

bool NewMainMenu = true;

// A shortcut's keys as the help writes them ("[ctrl+] or [alt+] + key
// (ctrl+v for example)") as gamemd's reader takes them (Key_From_Text:
// "ctrl-", "alt-", "shift-"); lowered, as that reader lowers them.
std::string Engine_Keys(char const * keys)
{
	std::string text(keys);
	for (char & c : text) {
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	}
	for (char const * const modifier : {"ctrl+", "alt+", "shift+"}) {
		std::string const from(modifier);
		std::string to(from);
		to.back() = '-';
		for (std::size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size())) {
			text.replace(at, from.size(), to);
		}
	}
	return text;
}

} // namespace

void Read_Main_Menu_Key(CCINIClass * rules)
{
	NewMainMenu = true;
	if (rules != nullptr) {
		// Beta 6 (NPSE 2.0): the old menu unless asked.
		NewMainMenu = rules->ReadBool("UISettings", "UseNewMainMenu", Beta_Series() != 6);
	}
}

bool Use_New_Main_Menu()
{
	return In_Series() && NewMainMenu;
}

bool Fit_Main_Menu(INIClass & ini)
{
	if (ini.GetSection("MainMenu") == nullptr) {
		return false;
	}
	char value[0x100];
	if (ini.ReadString("MainMenu", "Background", "", value, sizeof(value)) == 0) {
		ini.WriteString("MainMenu", "Background", "Title");
	}
	int const last = ini.ReadInteger("MainMenu", "ItemMax", 100);
	for (int index = 0; index <= last; ++index) {
		char key[0x10];
		std::snprintf(key, sizeof(key), "%d", index);
		char section[0x100];
		if (ini.ReadString("MainMenu", key, "", section, sizeof(section)) == 0) {
			continue;
		}
		if (ini.ReadString(section, "Type", "", value, sizeof(value)) == 0 || std::string(value) != "Shortcut") {
			continue;
		}
		if (ini.ReadString(section, "Keys", "", value, sizeof(value)) == 0) {
			continue;
		}
		ini.WriteString(section, "Keys", Engine_Keys(value).c_str());
	}
	return true;
}

int Run_Main_Menu()
{
	if (!In_Series()) {
		return -1;
	}
	// "UISettings section" of the rules: read as the menu opens (before
	// any game reads the rules' sections).
	Read_Main_Menu_Key(CCINIClass::INI_Rules);
	if (!Use_New_Main_Menu()) {
		return -1;
	}
	// "It can be placed in YR directory or in the MIX file": gamemd's
	// GraphicMenu::Load's way, with the help's defaults put in first.
	CCFileClass file("MainMenu.ini");
	if (!file.Exists(false)) {
		return -1;
	}
	INIClass ini;
	if (!ini.Load(file, false) || !Fit_Main_Menu(ini)) {
		return -1;
	}
	Wstring section("MainMenu");
	GraphicMenu * const menu = GraphicMenu::Read_INI(ini, section);
	if (menu == nullptr) {
		return -1;
	}
	int const chosen = menu->Run();
	delete menu;
	return chosen;
}

void Reset_Main_Menu()
{
	NewMainMenu = true;
}

} // namespace Beta2
} // namespace Library
