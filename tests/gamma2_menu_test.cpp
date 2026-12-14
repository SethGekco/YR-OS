// Library Gamma 2 (Ares 0.2): Menu Button Customization (uimd.ini
// [UISettings] SinglePlayerButton= and the others): Menu_Action,
// Menu_Message_Label and Menu_Hook's start and clicks.

#include "w12n_common.h"

#include "ini/cciniclass.h"
#include "library/gamma2menu.h"
#include "library/library.h"
#include "platform/window.h"
#include "platform/windowops.h"

#include <cstdio>
#include <map>
#include <vector>

using namespace W12n;

namespace {

int Controls[0x800];
std::map<void *, int> Tops;    // each button's screen top
std::map<void *, int> MovedTo; // Set_Window_Pos's client top
std::vector<void *> Hidden;
std::vector<void *> Disabled;
int const Column[] = {0x683, 0x684, 0x578, 0x686, 0x55C, 0x3EE};

void * Item(void *, int id)
{
	for (int const column : Column) {
		if (column == id) {
			return &Controls[id];
		}
	}
	return nullptr;
}

int Rect(void * window, LTRBStruct * rect)
{
	int const top = Tops[window];
	*rect = LTRBStruct{600, top, 700, top + 30};
	return 1;
}

int To_Screen(void *, Point2D * point)
{
	point->X += 100;
	point->Y += 50;
	return 1;
}

int Pos(void * window, void *, int, int y, int, int, unsigned)
{
	MovedTo[window] = y;
	return 1;
}

int Show(void * window, int command)
{
	if (command == 0) {
		Hidden.push_back(window);
	}
	return 1;
}

int Enable(void * window, int enable)
{
	if (enable == 0) {
		Disabled.push_back(window);
	}
	return 1;
}

void TestMenu()
{
	using namespace Library::Gamma2;
	CCINIClass ui;
	ui.WriteString("UISettings", "SinglePlayerButton", "hide");
	ui.WriteString("UISettings", "NetworkButton", "disable");
	ui.WriteString("UISettings", "MoviesAndCreditsButton", "credits");
	ui.WriteString("UISettings", "WWOnlineButton", "Message");
	ui.WriteString("UISettings", "CampaignButton", "sneakpeek");
	ui.WriteString("UISettings", "SkirmishButton", "bogus");
	int answer = 0x12;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Read_Menu_Buttons(&ui);
	Check("gamma1: the buttons' own", Menu_Action(0, 0x683) == Menu_Default
		&& !Menu_Hook(nullptr, 0, 0x111, 0x686, &answer) && answer == 0x12);

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Read_Menu_Buttons(&ui);
	Check("the actions by menu and button", Menu_Action(0, 0x683) == Menu_Hide && Menu_Action(0, 0x578) == Menu_Disable
		&& Menu_Action(0, 0x686) == Menu_Credits && Menu_Action(0, 0x684) == Menu_Message
		&& Menu_Action(1, 0x688) == Menu_Sneak_Peek);
	Check("another word, and back (0x686) in a sub-menu: default", Menu_Action(1, 0x579) == Menu_Default
		&& Menu_Action(1, 0x686) == Menu_Default && Menu_Action(2, 0x68F) == Menu_Default);
	Check("TXT_<KEY>_MSG", Menu_Message_Label(0, 0x684) == "TXT_WWONLINEBUTTON_MSG");
	Check("credits from the main menu", Menu_Hook(nullptr, 0, 0x111, 0x686, &answer) && answer == 0xF);
	answer = 0x12;
	Check("the sneak peek from the single player menu", Menu_Hook(nullptr, 1, 0x111, 0x688, &answer) && answer == 0xD);
	answer = 0x12;
	Check("a hidden or disabled button's click goes nowhere; another's is its own",
		Menu_Hook(nullptr, 0, 0x111, 0x683, &answer) && Menu_Hook(nullptr, 0, 0x111, 0x578, &answer)
		&& !Menu_Hook(nullptr, 0, 0x111, 0x55C, &answer) && answer == 0x12);

	auto * const savedItem = Platform::DialogItemHandler;
	auto * const savedRect = Platform::WindowRectHandler;
	auto * const savedScreen = Platform::ClientToScreenHandler;
	auto * const savedPos = Platform::WindowPosHandler;
	auto * const savedShow = Platform::ShowWindowHandler;
	auto * const savedEnable = Platform::EnableWindowHandler;
	Platform::DialogItemHandler = &Item;
	Platform::WindowRectHandler = &Rect;
	Platform::ClientToScreenHandler = &To_Screen;
	Platform::WindowPosHandler = &Pos;
	Platform::ShowWindowHandler = &Show;
	Platform::EnableWindowHandler = &Enable;
	// Screen tops from 150 by 40, the dialog's client at (100, 50).
	for (int i = 0; i < 6; ++i) {
		Tops[&Controls[Column[i]]] = 150 + 40 * i;
	}
	int dialog = 0;
	Check("the start answers false", !Menu_Hook(&dialog, 0, 0x497, 0, &answer));
	Check("single player hidden, network disabled", Hidden.size() == 1 && Hidden[0] == &Controls[0x683]
		&& Disabled.size() == 1 && Disabled[0] == &Controls[0x578]);
	Check("the others up one place each", MovedTo.size() == 5 && MovedTo[&Controls[0x684]] == 100
		&& MovedTo[&Controls[0x578]] == 140 && MovedTo[&Controls[0x3EE]] == 260);
	Platform::DialogItemHandler = savedItem;
	Platform::WindowRectHandler = savedRect;
	Platform::ClientToScreenHandler = savedScreen;
	Platform::WindowPosHandler = savedPos;
	Platform::ShowWindowHandler = savedShow;
	Platform::EnableWindowHandler = savedEnable;
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestMenu();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
