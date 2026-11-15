// TabClass::Activate and the command bar it puts up (wave 13b, upper
// range): the four ways (shown or hidden, thumb open or closed), the
// gadget list, the tips registered with a real tool tip manager and the
// redraw. SidebarClass's Activate (0x6A7D70) is converted since wave 14b
// and runs for real (tests/w14u_sidebaractivate_test.cpp checks it): the
// sidebar's own 16 buttons join and leave the list with the command bar,
// and its layout (InitGUI, also converted in wave 14b) leaves its 15 tips
// in the manager (the command buttons' ids, 300 on, stay clear of
// them); the hiding (Game::StopInGameMovies, 0x5BF450) is counted by the
// movies it deletes. Expected values by hand from the disassembly.
// VERIFIES 0x6D04F0
// VERIFIES 0x6D1200
#include "display/displayclass.h"
#include "game/gameoptionsclass.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "movie/movie.h"
#include "movie/moviehandle.h"
#include "radar/radarclass.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/tooltipmanager.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int hides = 0;

// The hiding stops the radar's movies (Game::StopInGameMovies, 0x5BF450,
// converted): a counted movie waits in the list before each Activate, and
// each one deleted is a hide.
class HideMovie : public MovieHandle
{
public:
	~HideMovie() override { ++hides; }
	bool AdvanceFrame() override { return true; }
	bool Waiting() override { return false; }
	void Pause(int) override {}
	void Stop() override {}
	bool FramesLeft() override { return false; }
	void SetPosition(int, int) override {}
	void SeekToFrame(int) override {}
	void InitSubtitles(SubtitleCallback) override {}
	int Timing() override { return 0; }
	void Blit() override {}
};

template<class Bar>
bool Activated(Bar & bar, int control)
{
	if (Game::InGameMovies.Count == 0) {
		Game::InGameMovies.AddItem(new HideMovie);
	}
	return bar.Activate(control);
}

// The tips SidebarClass::InitGUI adds: the radar's two (0xF2, 0xF3), the
// power bar's (999), the four tabs', the 4 visible cameo slots', the sell
// and repair buttons' and the two scroll buttons'.
int const SidebarTips = 15;

// What SidebarClass::Activate lists with the sidebar: the radar's two
// buttons, 0xB07DF8, the repair toggle, the four tabs, the two scroll
// buttons, the background and radar gadgets and the 4 select buttons the
// strip shows here.
int const SidebarButtons = 16;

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

bool HasTip(ToolTipManager & tips, unsigned id, char const * text)
{
	ToolTip tip;
	return tips.Find(id, &tip) && tip.Text != nullptr && std::strcmp(tip.Text, text) == 0;
}

void Place(GadgetClass & gadget, unsigned id, int x)
{
	static_cast<ControlClass &>(gadget).ID = id;
	gadget.X = x;
	gadget.Y = x + 1;
	gadget.Width = 20;
	gadget.Height = 10;
}

void Test()
{
	// The layout here was worked out with the sidebar on the left; the
	// GameOptionsClass constructor (0x5FA350) puts it on the right.
	GameOptionsClass::Instance.SidebarMode = false;
	BSurface sidebarSurface(168, 400);
	Surface * const savedSurface = DSurface::Sidebar;
	DSurface::Sidebar = &sidebarSurface;
	RadarClass::Instance.unknown_bool_14DA = false;
	// Four cameo slots show: (125 - 0 - 0x12 - 7 + 0) / 50 * 2.
	static ScenarioClass scenario;
	scenario.PlayerSideIndex = 1;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	RectangleStruct const savedBounds = DSurface::SidebarBounds;
	DSurface::SidebarBounds = RectangleStruct{0, 0, 168, 125};
	int const savedTop = SidebarClass::StripTop;
	SidebarClass::StripTop = 0;
	ToolTipManager tips{};
	ToolTipManager * const savedTips = ToolTipManager::GameInstance;
	ToolTipManager::GameInstance = &tips;
	GadgetClass * const savedButtons = DisplayClass::Buttons;
	DisplayClass::Buttons = nullptr;
	TabClass & tab = TabClass::Instance;
	MapClass & map = MapClass::Instance;

	Place(InitialValues::g_b0cc40, 0xF1, 600);
	Place(InitialValues::g_b0ccb0, 0xF0, 620);
	for (int i = 0; i < 25; ++i) {
		Place(ShapeButtonClass::Buttons[i], 300 + i, 10 * i);
	}
	// The command buttons' slots: Cheer names slot 30 (no button) and
	// PlanningMode slot -1; the rest name slots 0 to 8.
	int const slotOf[11] = {3, -1, 4, 5, 2, 0, 1, 6, 7, 8, 30};
	for (int i = 0; i < 11; ++i) {
		ShapeButtonClass::ButtonSlots[i] = slotOf[i];
	}
	for (int i = 11; i < 25; ++i) {
		ShapeButtonClass::ButtonSlots[i] = -1;
	}
	ShapeButtonClass::ButtonSlots[20] = 24; // a slot past the names: its tip goes too
	TabClass::GuardIndex = 0;
	TabClass::PlanningModeIndex = 1;
	TabClass::StopIndex = 2;
	TabClass::Team01Index = 3;
	TabClass::DeployIndex = 4;
	TabClass::AttackMoveIndex = 5;
	TabClass::BeaconIndex = 6;
	TabClass::Team02Index = 7;
	TabClass::Team03Index = 8;
	TabClass::TypeSelectIndex = 9;
	TabClass::CheerIndex = 10;

	// Nothing changed (shown already): nothing else.
	tab.IsSidebarActive = true;
	map.RedrawBitfield = 0;
	unsigned char const redraws = map.Redraws;
	Check("unchanged: the answer", !Activated(tab, 1) && !RadarClass::Instance.unknown_bool_14DA && tab.IsSidebarActive);
	Check("unchanged: nothing done", DisplayClass::Buttons == nullptr && tips.GetToolTipCount() == 0
		&& map.RedrawBitfield == 0 && map.Redraws == redraws);

	// Shown, thumb closed: the closed thumb and its tip after the
	// sidebar's buttons.
	tab.IsSidebarActive = false;
	tab.ThumbActive = false;
	Check("shown, closed: the answer", Activated(tab, 1) && RadarClass::Instance.unknown_bool_14DA && tab.IsSidebarActive);
	Check("shown, closed: the thumb listed", Listed(&InitialValues::g_b0cc40)
		&& ListLength() == SidebarButtons + 1 && DisplayClass::Buttons == &InitialValues::g_b04978);
	ToolTip tip;
	Check("shown, closed: its tip", HasTip(tips, 0xF1, "Tip:ThumbClosed") && tips.Find(0xF1, &tip)
		&& tip.Bounds.X == 600 && tip.Bounds.Y == 601 && tip.Bounds.Width == 20 && tip.Bounds.Height == 10
		&& !tip.Unknown_18 && tips.GetToolTipCount() == SidebarTips + 1);
	// Both layers ask for the redraw (mode 2).
	Check("shown, closed: redrawn", map.RedrawBitfield == 2 && map.Redraws == static_cast<unsigned char>(redraws + 2));

	// Hidden, thumb closed: the thumb and the tip of id 0xF1 go.
	Check("hidden, closed: the answer", Activated(tab, 0) && hides == 1 && !tab.IsSidebarActive);
	Check("hidden, closed: the thumb gone", DisplayClass::Buttons == nullptr && tips.GetToolTipCount() == SidebarTips
		&& !tips.Find(0xF1, nullptr));
	Check("hidden, closed: redrawn", map.Redraws == static_cast<unsigned char>(redraws + 4));

	// Shown, thumb open: the command bar. One button is in another list
	// first: Zap takes it out.
	ShapeButtonClass stray;
	ShapeButtonClass::Buttons[0].AddTail(stray);
	tab.ThumbActive = true;
	Check("shown, open: the answer", Activated(tab, 1) && hides == 1);
	bool all = true;
	for (ShapeButtonClass & button : ShapeButtonClass::Buttons) {
		all = all && Listed(&button);
	}
	Check("shown, open: 25 buttons and the open thumb", all && Listed(&InitialValues::g_b0ccb0) && !Listed(&InitialValues::g_b0cc40)
		&& !Listed(&stray) && ListLength() == SidebarButtons + 26 && DisplayClass::Buttons == &InitialValues::g_b04978);
	Check("shown, open: the buttons' tips", HasTip(tips, 300, "Tip:AttackMove") && HasTip(tips, 301, "Tip:Beacon")
		&& HasTip(tips, 302, "Tip:Deploy") && HasTip(tips, 303, "Tip:Guard") && HasTip(tips, 304, "Tip:Stop")
		&& HasTip(tips, 305, "Tip:Team01") && HasTip(tips, 306, "Tip:Team02") && HasTip(tips, 307, "Tip:Team03")
		&& HasTip(tips, 308, "Tip:TypeSelect") && HasTip(tips, 0xF0, "Tip:ThumbOpen"));
	Check("shown, open: no Cheer or PlanningMode button, no tip", tips.GetToolTipCount() == SidebarTips + 10);
	Check("shown, open: a tip's rectangle", tips.Find(304, &tip) && tip.Bounds.X == 40 && tip.Bounds.Y == 41
		&& tip.Bounds.Width == 20);

	// Hidden, thumb open: everything off the list, the tips of the slots'
	// buttons and of id 0xF0 gone. Button 24's slot (index 20) removes a
	// tip it never had; a tip of another id stays.
	ToolTip other;
	other.GadgetID = 0x500;
	tips.Add(other);
	Check("hidden, open: the answer", Activated(tab, 0) && hides == 2);
	Check("hidden, open: the list empty", DisplayClass::Buttons == nullptr);
	Check("hidden, open: the tips gone", tips.GetToolTipCount() == SidebarTips + 1 && tips.Find(0x500, nullptr));
	tips.Remove(0x500);

	// AddCommandButtons by itself: the same list and tips.
	tab.AddCommandButtons();
	Check("add: 26 listed, 10 tips", ListLength() == 26 && tips.GetToolTipCount() == SidebarTips + 10);
	for (ShapeButtonClass & button : ShapeButtonClass::Buttons) {
		DisplayClass::Instance.RemoveButton(&button);
	}
	DisplayClass::Instance.RemoveButton(&InitialValues::g_b0ccb0);
	for (unsigned id : {300u, 301u, 302u, 303u, 304u, 305u, 306u, 307u, 308u, 0xF0u}) {
		tips.Remove(id);
	}

	tab.IsSidebarActive = false;
	tab.ThumbActive = false;
	DisplayClass::Buttons = savedButtons;
	ToolTipManager::GameInstance = savedTips;
	SidebarClass::StripTop = savedTop;
	DSurface::SidebarBounds = savedBounds;
	ScenarioClass::Instance = savedScenario;
	DSurface::Sidebar = savedSurface;
}

} // namespace

int main()
{
	Test();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
