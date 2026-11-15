// SidebarClass::Activate (wave 14b, upper range): showing, hiding and
// flipping the sidebar, the buttons and gadgets it puts on the map's list
// and takes off, the strips' state, the recording quirk; the radar's two
// buttons (ListButtons), the background gadget and the radar gadget as
// their static initializers build them, the background gadget's click and
// both gadgets' destructors. The layout (InitGUI, converted in wave 14b;
// tests/w14u_sidebarlayout_test.cpp checks it) is seen by the byte the
// radar's part sets (+0x14DA); the hiding (Game::StopInGameMovies,
// 0x5BF450) is counted by the movies it deletes. Expected values by hand
// from the disassembly.
// VERIFIES 0x6A7D70
// VERIFIES 0x652E50
// VERIFIES 0x652870
// VERIFIES 0x658780
// VERIFIES 0x6A4C10
// VERIFIES 0x6AC7A0
// VERIFIES 0x6ABA40
#include "display/displayclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "movie/movie.h"
#include "movie/moviehandle.h"
#include "radar/radarclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/tooltipmanager.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int layouts = 0;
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

// Counts a layout (SidebarClass::InitGUI) since the last call: the radar's
// part sets the byte at +0x14DA.
void CountLayout()
{
	if (RadarClass::Instance.unknown_bool_14DA) {
		++layouts;
		RadarClass::Instance.unknown_bool_14DA = false;
	}
}

// Whether `count` layouts were made so far (evaluated after the call to
// its left in a check).
bool Laid(int count)
{
	CountLayout();
	return layouts == count;
}

std::vector<GadgetClass *> List()
{
	std::vector<GadgetClass *> result;
	for (GadgetClass * at = DisplayClass::Buttons; at != nullptr && result.size() < 1000; at = at->GetNext()) {
		result.push_back(at);
	}
	return result;
}

// The 16 gadgets a shown sidebar lists, in their order, when tab 1 (whose
// strip has Index 1) shows four select buttons.
std::vector<GadgetClass *> Expected()
{
	std::vector<GadgetClass *> gadgets{&InitialValues::g_b04978, &InitialValues::g_b04910,
		&InitialValues::g_b07df8, &InitialValues::SidebarClass_ToggleRepairButton};
	for (ShapeButtonClass & button : SidebarClass::TabButtons) {
		gadgets.push_back(&button);
	}
	gadgets.push_back(&InitialValues::g_b0b328);
	gadgets.push_back(&InitialValues::g_b0b408);
	gadgets.push_back(&SBGadgetClass::Instance);
	gadgets.push_back(&RTacticalClass::Instance);
	for (int i = 60; i < 64; ++i) {
		gadgets.push_back(&SelectClass::Buttons[i]);
	}
	return gadgets;
}

void TestInitializers()
{
	SBGadgetClass const & background = SBGadgetClass::Instance;
	Check("background gadget: 0, 0, 1 x 1, LeftUp, not sticky", background.X == 0 && background.Y == 0
		&& background.Width == 1 && background.Height == 1 && background.Flags == 8 && !background.IsSticky
		&& !background.Disabled);
	RTacticalClass const & radar = RTacticalClass::Instance;
	// 0x9F already holds the left press (1) and release (4) a sticky
	// gadget adds.
	Check("radar gadget: 0, 0, 0 x 0, 0x9F, sticky", radar.X == 0 && radar.Y == 0 && radar.Width == 0
		&& radar.Height == 0 && radar.Flags == 0x9F && radar.IsSticky);
}

void TestGadgets()
{
	// The background gadget's click: the default cursor (0, not the
	// minimap form) is shown; true whatever the event.
	DisplayClass & display = DisplayClass::Instance;
	bool const savedShown = DisplayClass::CursorShown;
	int const savedIndex = display.MouseCursorIndex;
	DisplayClass::CursorShown = false;
	display.MouseCursorIndex = 7;
	display.MouseCursorIsMini = true;
	unsigned key = 0x1234;
	Check("background click: true", SBGadgetClass::Instance.Action(0, &key, KeyModifier::None));
	Check("background click: the default cursor", DisplayClass::CursorShown && display.MouseCursorIndex == 0
		&& !display.MouseCursorIsMini && key == 0x1234);
	DisplayClass::CursorShown = savedShown;
	display.MouseCursorIndex = savedIndex;

	// The destructors are GadgetClass's: a gadget leaves its list and the
	// focus.
	GadgetClass head(0, 0, 1, 1, 0, false);
	SBGadgetClass * const background = new SBGadgetClass;
	background->AddTail(head);
	GadgetClass::Focused = background;
	delete background;
	Check("background destructor: off the list, no focus", head.GetNext() == nullptr && GadgetClass::Focused == nullptr);
	RTacticalClass * const radar = new RTacticalClass;
	radar->AddTail(head);
	GadgetClass::StuckOn = radar;
	delete radar;
	Check("radar destructor: off the list, not stuck", head.GetNext() == nullptr && GadgetClass::StuckOn == nullptr);

	// The radar's buttons alone.
	GadgetClass * const savedButtons = DisplayClass::Buttons;
	DisplayClass::Buttons = nullptr;
	RadarClass::Instance.ListButtons(true);
	std::vector<GadgetClass *> const two{&InitialValues::g_b04978, &InitialValues::g_b04910};
	Check("radar buttons listed, in order", List() == two);
	RadarClass::Instance.ListButtons(true);
	Check("radar buttons listed once", List() == two);
	RadarClass::Instance.ListButtons(false);
	Check("radar buttons gone", DisplayClass::Buttons == nullptr);
	DisplayClass::Buttons = savedButtons;
}

void TestActivate()
{
	// What the layout reads: a tool tip manager (the radar's part does not
	// check for one) and the sidebar surface.
	ToolTipManager tips{};
	ToolTipManager * const savedTips = ToolTipManager::GameInstance;
	ToolTipManager::GameInstance = &tips;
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
	// Not the observer: the showing strip's 5 cameos are more than the 4
	// slots, so the scroll buttons are enabled.
	static HouseClass player;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;
	GadgetClass * const savedButtons = DisplayClass::Buttons;
	DisplayClass::Buttons = nullptr;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	unsigned const savedRecording = Unsorted::RecordingFlag;
	Unsorted::RecordingFlag = 0;

	SidebarClass & sidebar = TabClass::Instance;
	MapClass & map = MapClass::Instance;
	sidebar.IsSidebarActive = false;
	sidebar.SidebarNeedsRedraw = false;
	sidebar.ActiveTabIndex = 1;
	for (int i = 0; i < 4; ++i) {
		sidebar.Tabs[i].Index = i;
		sidebar.Tabs[i].TopRowIndex = 3;
		sidebar.Tabs[i].AllowedToDraw = false;
		sidebar.Tabs[i].CameoCount = 0;
		SidebarClass::TabButtons[i].Disabled = true;
		SidebarClass::TabButtons[i].IsPressed = true;
		SidebarClass::TabButtons[i].IsOn = false;
	}
	sidebar.Tabs[1].CameoCount = 5;
	sidebar.Tabs[3].CameoCount = 1;
	InitialValues::g_b0b328.Disabled = true;
	InitialValues::g_b0b408.Disabled = true;
	SidebarClass::CameosChanged = false;
	// One button is in another list first: Zap takes it out.
	GadgetClass other(0, 0, 1, 1, 0, false);
	InitialValues::g_b07df8.AddTail(other);

	// Shown.
	map.RedrawBitfield = 0;
	unsigned char const redraws = map.Redraws;
	Check("shown: the answer", Activated(sidebar, 1) && sidebar.IsSidebarActive && Laid(1) && hides == 0);
	Check("shown: the 16 gadgets in order", List() == Expected());
	Check("shown: the other list left behind", InitialValues::g_b07df8.GetPrev() == &InitialValues::g_b04910
		&& InitialValues::g_b07df8.HeadOfList() == DisplayClass::Buttons);
	other.LinkClass::Zap(); // its link to the button is stale
	Check("shown: flagged", sidebar.SidebarNeedsRedraw && SidebarClass::CameosChanged);
	bool tops = true;
	for (StripClass const & strip : sidebar.Tabs) {
		tops = tops && strip.TopRowIndex == 0;
	}
	Check("shown: every strip at its top row", tops);
	Check("shown: tab buttons of strips with cameos enabled", !SidebarClass::TabButtons[1].Disabled
		&& !SidebarClass::TabButtons[3].Disabled && SidebarClass::TabButtons[0].Disabled
		&& SidebarClass::TabButtons[2].Disabled);
	Check("shown: tab buttons released", !SidebarClass::TabButtons[0].IsPressed && !SidebarClass::TabButtons[1].IsPressed
		&& !SidebarClass::TabButtons[2].IsPressed && !SidebarClass::TabButtons[3].IsPressed);
	Check("shown: the showing tab on and drawn", SidebarClass::TabButtons[1].IsOn && !SidebarClass::TabButtons[0].IsOn
		&& sidebar.Tabs[1].AllowedToDraw && !sidebar.Tabs[0].AllowedToDraw);
	Check("shown: scroll buttons enabled", !InitialValues::g_b0b328.Disabled && !InitialValues::g_b0b408.Disabled);
	Check("shown: redrawn", map.RedrawBitfield == 2 && map.Redraws == static_cast<unsigned char>(redraws + 1));

	// Shown again: nothing changed, nothing done.
	Check("shown again: the answer", !Activated(sidebar, 1) && Laid(1) && List() == Expected()
		&& map.Redraws == static_cast<unsigned char>(redraws + 1));

	// Flipped: hidden, every gadget off the list.
	Check("flipped: the answer", Activated(sidebar, -1) && !sidebar.IsSidebarActive && hides == 1);
	Check("flipped: the list empty", DisplayClass::Buttons == nullptr);
	Check("flipped: redrawn", map.Redraws == static_cast<unsigned char>(redraws + 2));
	// Hidden again: nothing.
	Check("hidden again: the answer", !Activated(sidebar, 0) && hides == 1);

	// Flipped back, then any control but 1 and -1 hides.
	Check("flipped back: shown", Activated(sidebar, -1) && sidebar.IsSidebarActive && Laid(2)
		&& List() == Expected());
	Check("control 2: hidden", Activated(sidebar, 2) && !sidebar.IsSidebarActive && hides == 2
		&& DisplayClass::Buttons == nullptr);

	// A recording playing back in a session other than the campaign and
	// mode 5: the old state is the answer, nothing is done.
	Unsorted::RecordingFlag = 2;
	SessionClass::Instance.GameMode = 3;
	Check("recording, hidden: answers false", !Activated(sidebar, 1) && !sidebar.IsSidebarActive && Laid(2));
	sidebar.IsSidebarActive = true;
	Check("recording, shown: answers true", Activated(sidebar, 0) && sidebar.IsSidebarActive && hides == 2
		&& DisplayClass::Buttons == nullptr);
	// Mode 5 and the campaign are not held back.
	SessionClass::Instance.GameMode = 5;
	Check("recording, mode 5: hidden", Activated(sidebar, 0) && !sidebar.IsSidebarActive && hides == 3);
	SessionClass::Instance.GameMode = 0;
	Check("recording, campaign: shown", Activated(sidebar, 1) && sidebar.IsSidebarActive && Laid(3));
	Unsorted::RecordingFlag = 1; // recording, not playing back
	SessionClass::Instance.GameMode = 3;
	Check("recording only: hidden", Activated(sidebar, 0) && !sidebar.IsSidebarActive && hides == 4
		&& DisplayClass::Buttons == nullptr);

	Unsorted::RecordingFlag = savedRecording;
	SessionClass::Instance.GameMode = savedMode;
	DSurface::Sidebar = savedSurface;
	ToolTipManager::GameInstance = savedTips;
	DisplayClass::Buttons = savedButtons;
	HouseClass::CurrentPlayer = savedPlayer;
	SidebarClass::StripTop = savedTop;
	DSurface::SidebarBounds = savedBounds;
	ScenarioClass::Instance = savedScenario;
	sidebar.ActiveTabIndex = 0;
	for (StripClass & strip : sidebar.Tabs) {
		strip.CameoCount = 0;
		strip.AllowedToDraw = false;
	}
}

} // namespace

int main()
{
	// The layout here was worked out with the sidebar on the left; the
	// GameOptionsClass constructor (0x5FA350) puts it on the right.
	GameOptionsClass::Instance.SidebarMode = false;
	TestInitializers();
	TestGadgets();
	TestActivate();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
