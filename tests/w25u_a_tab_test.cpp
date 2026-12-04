// The tab layer's code between the functions (wave 25b; no call in the
// executable reaches these, their users hold them in line): the team
// button tests 0x6CFDF0 and 0x6CFE10, the command button shapes read
// 0x6D0F10 and freed 0x6D0F70, a command button set up 0x6D0FB0, the two
// thumbs set up 0x6D1130, the closed thumb added 0x6D1570 and removed
// 0x6D15F0, LastMouse's exit routine 0x6D0E50 (a lone ret) and the notice
// sink 0x6D1770 (the planning-mode button turned on and off). Expected
// values by hand from the pseudocode; the gadget list and a real tool tip
// manager are read back, the shapes come from the mix cache.
// VERIFIES 0x6CFDF0
// VERIFIES 0x6CFE10
// VERIFIES 0x6D0F10
// VERIFIES 0x6D0F70
// VERIFIES 0x6D0FB0
// VERIFIES 0x6D1130
// VERIFIES 0x6D1570
// VERIFIES 0x6D15F0
// VERIFIES 0x6D0E50
// VERIFIES 0x6D1770
#include "w10a_world.h"

#include "display/displayclass.h"
#include "game/initialvalues.h"
#include "graphics/shpstruct.h"
#include "graphics/sidebarpalette.h"
#include "mix/mixfileclass.h"
#include "runtime/crc.h"
#include "runtime/noticesink.h"
#include "sidebar/sidebarclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/tooltipmanager.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <type_traits>

using namespace W10a;

namespace {

bool Listed(GadgetClass * gadget)
{
	for (GadgetClass * at = DisplayClass::Buttons; at != nullptr; at = at->GetNext()) {
		if (at == gadget) {
			return true;
		}
	}
	return false;
}

int ListLength()
{
	int count = 0;
	for (GadgetClass * at = DisplayClass::Buttons; at != nullptr; at = at->GetNext()) {
		++count;
	}
	return count;
}

bool HasTip(ToolTipManager & tips, unsigned id)
{
	ToolTip tip;
	return tips.Find(id, &tip);
}

void AddTip(ToolTipManager & tips, unsigned id)
{
	ToolTip tip;
	tip.GadgetID = id;
	tip.Bounds = RectangleStruct{0, 0, 1, 1};
	tip.Text = "Tip:Test";
	tips.Add(tip);
}

int IdOf(char const * name)
{
	CRCEngine crc;
	return static_cast<int>(crc(name, static_cast<int>(std::strlen(name))));
}

ConvertClass * FakeDrawer()
{
	static int place = 0;
	return reinterpret_cast<ConvertClass *>(&place);
}

void TestTeamButtons()
{
	int const saved01 = TabClass::Team01Index;
	int const saved03 = TabClass::Team03Index;
	TabClass::Team01Index = 3;
	TabClass::Team03Index = 8;
	Check("team button: below the first", !TabClass::Is_Team_Button(2));
	Check("team button: the first and the last", TabClass::Is_Team_Button(3) && TabClass::Is_Team_Button(8));
	Check("team button: between", TabClass::Is_Team_Button(5));
	Check("team button: past the last", !TabClass::Is_Team_Button(9));
	Check("team number: from the first, one-based", TabClass::Team_Number(3) == 1 && TabClass::Team_Number(5) == 3);
	Check("team number: unchecked below", TabClass::Team_Number(0) == -2);
	TabClass::Team01Index = saved01;
	TabClass::Team03Index = saved03;
}

void TestShapes()
{
	static int data3 = 3;
	static int data12 = 12;
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	MixFileClass::CacheRoot = nullptr;
	MixFileClass::CacheNode three{nullptr, nullptr, IdOf("BUTTON03.SHP"), &data3};
	MixFileClass::CacheNode twelve{nullptr, nullptr, IdOf("BUTTON12.SHP"), &data12};
	MixFileClass::CacheInsert(&three, &MixFileClass::CacheRoot);
	MixFileClass::CacheInsert(&twelve, &MixFileClass::CacheRoot);
	for (int i = 0; i < 25; ++i) {
		TabClass::CommandButtonShapes[i] = reinterpret_cast<SHPStruct *>(&data3);
		TabClass::CommandButtonShapeOwned[i] = true;
	}
	TabClass::Load_Command_Button_Shapes();
	Check("load: the cached shapes, not owned", TabClass::CommandButtonShapes[3] == reinterpret_cast<SHPStruct *>(&data3)
		&& TabClass::CommandButtonShapes[12] == reinterpret_cast<SHPStruct *>(&data12)
		&& !TabClass::CommandButtonShapeOwned[3] && !TabClass::CommandButtonShapeOwned[12]);
	bool othersEmpty = true;
	for (int i = 0; i < 25; ++i) {
		if (i != 3 && i != 12) {
			othersEmpty = othersEmpty && TabClass::CommandButtonShapes[i] == nullptr && !TabClass::CommandButtonShapeOwned[i];
		}
	}
	Check("load: the missing ones null, not owned", othersEmpty);
	MixFileClass::CacheRoot = savedRoot;

	// Freed: an owned block given back, every pointer forgotten.
	SHPStruct * const own = static_cast<SHPStruct *>(::operator new(8));
	std::memset(static_cast<void *>(own), 0, 8);
	TabClass::CommandButtonShapes[2] = own;
	TabClass::CommandButtonShapeOwned[2] = true;
	TabClass::Free_Command_Button_Shapes();
	bool allEmpty = true;
	for (int i = 0; i < 25; ++i) {
		allEmpty = allEmpty && TabClass::CommandButtonShapes[i] == nullptr && !TabClass::CommandButtonShapeOwned[i];
	}
	Check("free: every shape forgotten, nothing owned", allEmpty);
}

void TestSetUp()
{
	ConvertClass * const savedPal = FileSystem::SIDEBAR_PAL;
	FileSystem::SIDEBAR_PAL = FakeDrawer();
	ShapeButtonClass button;
	button.IsOn = true;
	button.ToggleType = 2;
	button.Flags = 0x40;
	TabClass::Set_Command_Button(&button, 77, 3);
	Check("set button: id, drawer, flags", button.ID == 77 && button.Drawer == FakeDrawer() && button.Flags == 3);
	Check("set button: off, no toggle", !button.IsOn && button.ToggleType == 0);

	RectangleStruct openPlace{600, 10, 20, 30};
	RectangleStruct closedPlace{640, 12, 21, 31};
	RectangleStruct * const savedOpen = TabClass::unknown_B0FC60;
	RectangleStruct * const savedClosed = TabClass::unknown_B0FC64;
	void * const savedShape = TabClass::unknown_B0FA90;
	TabClass::unknown_B0FC60 = &openPlace;
	TabClass::unknown_B0FC64 = &closedPlace;
	SHPStruct shape{0, 17, 13, 1};
	TabClass::unknown_B0FA90 = &shape;
	ShapeButtonClass & open = InitialValues::g_b0ccb0;
	ShapeButtonClass & closed = InitialValues::g_b0cc40;
	open.IsOn = true;
	closed.ToggleType = 1;
	TabClass::Setup_Thumbs();
	Check("thumbs: the open one", open.ID == 0xF0 && open.Drawer == FakeDrawer() && !open.IsOn && open.ToggleType == 0
		&& open.Flags == 5 && open.X == 600 && open.Y == 10 && open.ShapeData == &shape && open.Width == 17
		&& open.Height == 13);
	Check("thumbs: the closed one", closed.ID == 0xF1 && closed.Drawer == FakeDrawer() && !closed.IsOn
		&& closed.ToggleType == 0 && closed.Flags == 5 && closed.X == 640 && closed.Y == 12 && closed.ShapeData == &shape
		&& closed.Width == 17 && closed.Height == 13);
	// The shapes are not the buttons' own: forgotten again by hand, the
	// places kept for the thumb tests below.
	open.ShapeData = nullptr;
	closed.ShapeData = nullptr;
	TabClass::unknown_B0FC60 = savedOpen;
	TabClass::unknown_B0FC64 = savedClosed;
	TabClass::unknown_B0FA90 = savedShape;
	FileSystem::SIDEBAR_PAL = savedPal;
}

void TestClosedThumb()
{
	TabClass & tab = TabClass::Instance;
	ToolTipManager tips{};
	ToolTipManager * const savedTips = ToolTipManager::GameInstance;
	ToolTipManager::GameInstance = &tips;
	GadgetClass * const savedButtons = DisplayClass::Buttons;
	DisplayClass::Buttons = nullptr;
	ShapeButtonClass & closed = InitialValues::g_b0cc40;
	closed.ID = 0xF1;
	closed.X = 640;
	closed.Y = 12;
	closed.Width = 20;
	closed.Height = 10;
	// A tip for the thumb from before: replaced, not doubled.
	AddTip(tips, 0xF1);
	AddTip(tips, 0x77);
	tab.Add_Closed_Thumb();
	Check("add thumb: listed", Listed(&closed) && ListLength() == 1);
	ToolTip tip;
	Check("add thumb: its tip", tips.Find(0xF1, &tip) && tip.Text != nullptr
		&& std::strcmp(tip.Text, "Tip:ThumbClosed") == 0 && tip.Bounds.X == 640 && tip.Bounds.Y == 12
		&& tip.Bounds.Width == 20 && tip.Bounds.Height == 10 && !tip.Unknown_18);
	Check("add thumb: one tip each", tips.GetToolTipCount() == 2 && HasTip(tips, 0x77));
	tab.Remove_Closed_Thumb();
	Check("remove thumb: off the list, its tip gone", !Listed(&closed) && ListLength() == 0 && !HasTip(tips, 0xF1)
		&& HasTip(tips, 0x77));
	DisplayClass::Buttons = savedButtons;
	ToolTipManager::GameInstance = savedTips;
}

void TestLastMouseAndNotices()
{
	// 0x6D0E50 is a lone ret: LastMouse needs no destructor.
	static_assert(std::is_trivially_destructible_v<Point2D>);
	TabClass::LastMouse = Point2D{5, 6};
	Check("last mouse: a plain point", TabClass::LastMouse.X == 5 && TabClass::LastMouse.Y == 6);

	TabClass & tab = TabClass::Instance;
	int const savedIndex = TabClass::PlanningModeIndex;
	int const savedSlot = ShapeButtonClass::ButtonSlots[1];
	TabClass::PlanningModeIndex = 1;
	ShapeButtonClass::ButtonSlots[1] = 4;
	ShapeButtonClass & button = ShapeButtonClass::Buttons[4];
	button.IsOn = false;
	Check("notice: planning started, taken", tab.INoticeSink_Unknown(INoticeSink::PlanningModeStarted, 0));
	Check("notice: the button turned on", button.IsOn);
	Check("notice: started again, still on", tab.INoticeSink_Unknown(INoticeSink::PlanningModeStarted, 9) && button.IsOn);
	Check("notice: planning ended, taken, off", tab.INoticeSink_Unknown(INoticeSink::PlanningModeEnded, 0) && !button.IsOn);
	Check("notice: ended again, still off", tab.INoticeSink_Unknown(INoticeSink::PlanningModeEnded, 0) && !button.IsOn);
	Check("notice: another notice, not taken", !tab.INoticeSink_Unknown(0x11C9, 0) && !button.IsOn);
	// No button for the index (a slot out of range): still taken.
	ShapeButtonClass::ButtonSlots[1] = 30;
	Check("notice: no button, taken", tab.INoticeSink_Unknown(INoticeSink::PlanningModeStarted, 0));
	ShapeButtonClass::ButtonSlots[1] = savedSlot;
	TabClass::PlanningModeIndex = savedIndex;
}

} // namespace

int main()
{
	static World world;
	TestTeamButtons();
	TestShapes();
	TestSetUp();
	TestClosedThumb();
	TestLastMouseAndNotices();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25u_a_tab: all checks passed\n");
	return 0;
}
