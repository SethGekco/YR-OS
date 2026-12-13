// Library Beta 2 (NPatch SE): the new main menu (NewMenus.htm), as the
// rules' key and MainMenu.ini's [MainMenu] are taken before gamemd's
// graphic menu reads them.

#include "graphicmenu/graphicmenu.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/beta2.h"
#include "library/library.h"
#include "runtime/wstring.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestKey()
{
	CCINIClass * const before = CCINIClass::INI_Rules;
	CCINIClass rules;
	rules.WriteString("UISettings", "UseNewMainMenu", "no");

	Library::Clear();
	Library::Select(Library::Id::Beta1);
	Check("beta1: gamemd's menu", Library::Beta2::Run_Main_Menu() == -1 && !Library::Beta2::Use_New_Main_Menu());

	Library::Clear();
	Library::Select(Library::Id::Beta2);
	Library::Beta2::Read_Main_Menu_Key(nullptr);
	Check("beta2: on by default", Library::Beta2::Use_New_Main_Menu());
	CCINIClass::INI_Rules = &rules;
	Check("beta2: off in the rules, gamemd's menu", Library::Beta2::Run_Main_Menu() == -1
		&& !Library::Beta2::Use_New_Main_Menu());
	rules.WriteString("UISettings", "UseNewMainMenu", "yes");
	Check("beta2: on, but no MainMenu.ini: gamemd's menu", Library::Beta2::Run_Main_Menu() == -1
		&& Library::Beta2::Use_New_Main_Menu());
	CCINIClass::INI_Rules = before;
	Library::Clear();
	Check("cleared: gamemd's menu", !Library::Beta2::Use_New_Main_Menu());
}

void TestFit()
{
	INIClass ini;
	Check("no [MainMenu]: none", !Library::Beta2::Fit_Main_Menu(ini));

	ini.WriteString("MainMenu", "0", "ExitKeyItem");
	ini.WriteString("MainMenu", "1", "SkirmishKeyItem");
	ini.WriteString("MainMenu", "2", "ExitItem");
	ini.WriteString("MainMenu", "ItemMax", "2");
	ini.WriteString("ExitKeyItem", "Type", "Shortcut");
	ini.WriteString("ExitKeyItem", "ID", "6");
	ini.WriteString("ExitKeyItem", "Keys", "ESC");
	ini.WriteString("SkirmishKeyItem", "Type", "Shortcut");
	ini.WriteString("SkirmishKeyItem", "ID", "11");
	ini.WriteString("SkirmishKeyItem", "Keys", "Ctrl+S,alt+k");
	ini.WriteString("ExitItem", "Type", "Image");
	ini.WriteString("ExitItem", "ID", "6");
	ini.WriteString("ExitItem", "Keys", "ctrl+x");
	Check("a [MainMenu]: taken", Library::Beta2::Fit_Main_Menu(ini));

	char value[0x40];
	ini.ReadString("MainMenu", "Background", "", value, sizeof(value));
	Check("no Background: Title (\"default Title.PCX\")", std::strcmp(value, "Title") == 0);
	ini.ReadString("SkirmishKeyItem", "Keys", "", value, sizeof(value));
	Check("ctrl+ and alt+ as gamemd's reader takes them", std::strcmp(value, "ctrl-s,alt-k") == 0);
	ini.ReadString("ExitItem", "Keys", "", value, sizeof(value));
	Check("not a shortcut: left", std::strcmp(value, "ctrl+x") == 0);

	Wstring section("SkirmishKeyItem");
	GraphicMenuItem * const item = GraphicMenuShortcutItem::Read_INI(section, ini);
	Check("the shortcut answers ctrl+S and alt+K", item != nullptr && item->ID == 11
		&& item->Handles_Key(0x200 | 'S') && item->Handles_Key(0x400 | 'K') && !item->Handles_Key('S'));
	delete item;
	Wstring escape("ExitKeyItem");
	GraphicMenuItem * const exit = GraphicMenuShortcutItem::Read_INI(escape, ini);
	Check("ESC", exit != nullptr && exit->ID == 6 && exit->Handles_Key(0x1B));
	delete exit;

	INIClass given;
	given.WriteString("MainMenu", "Background", "Back");
	Library::Beta2::Fit_Main_Menu(given);
	given.ReadString("MainMenu", "Background", "", value, sizeof(value));
	Check("a Background given: kept", std::strcmp(value, "Back") == 0);
}

} // namespace

int main()
{
	TestKey();
	TestFit();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
