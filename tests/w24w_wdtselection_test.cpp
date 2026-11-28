// VERIFIES 0x76C6E0
// VERIFIES 0x76EFE0
// VERIFIES 0x76C970
// VERIFIES 0x76CA60
// VERIFIES 0x76CBF0
// VERIFIES 0x76EBE0
// VERIFIES 0x76E9D0
// VERIFIES 0x76E180
// VERIFIES 0x76EEB0
// VERIFIES 0x76E430
// VERIFIES 0x76D180
// The World Domination Tour selection screen (wave 24w) on a test-made
// screen (its real constructor reads the tour's files and its font): the
// destructor, the three INI readers, the sound lookup, the skip poll, the
// back button's hover, Show and the outcome of a turn. The sound system is
// not started: every MSSfxEntry keeps its empty name and plays nothing.
// Expected values by hand from the disassembly.
#include "bitfont/bitfont.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ini/iniclass.h"
#include "shell/mapselect.h"
#include "shell/msanim.h"
#include "shell/msengine.h"
#include "theme/themeclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"
#include "wol/wdt.h"
#include "wol/wdtvoices.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

// A shape file of no frames (8 bytes: no size, 0 frames) for the stand-in
// overlay animations: the executable reads a missing file's frame count
// through null (FIX MSShapeAnimNoShape); the file is read whole and
// removed again.
static MSOverlayAnim * NoFramesOverlay()
{
	unsigned char const bytes[8] = {};
	if (std::FILE * const file = std::fopen("none.shp", "wb")) {
		std::fwrite(bytes, 1, sizeof bytes, file);
		std::fclose(file);
	}
	MSOverlayAnim * const anim = new MSOverlayAnim(Wstring("none.shp"), 0, 0, nullptr, 0, nullptr, true, 0, false);
	std::remove("none.shp");
	return anim;
}

using WorldDominationTour::Campaign;
using WorldDominationTour::Selection;
using WorldDominationTour::SelectionLayout;

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A surface that records fills and whole copies (no pixels).
struct Recorder : Surface
{
	Recorder(int width, int height) : Surface(width, height) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool Fill(unsigned color) override
	{
		Fills.push_back(color);
		return true;
	}
	bool CopyFromWhole(Surface * source, bool, bool) override
	{
		Wholes.push_back(source);
		return true;
	}
	bool CopyFromPart(RectangleStruct const *, Surface *, RectangleStruct const *, bool, bool) override
	{
		return true;
	}
	std::vector<unsigned> Fills;
	std::vector<Surface *> Wholes;
};

// A mouse that counts its hides and shows (a hide one down, a show one up).
struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override
	{
		++Hides;
		--Count;
	}
	void ShowCursor() override
	{
		++Shows;
		++Count;
	}
	int GetRefCount() const override { return Count; }
	int Hides = 0;
	int Shows = 0;
	int Count = 0;
};

// A tour state of `cells` territories a turn, its rows given.
WDTState * Make_State(int cells, int turns, unsigned char const * rows)
{
	auto * const state = new WDTState;
	state->unknown_20 = cells;
	state->unknown_24 = turns;
	state->Grid = static_cast<unsigned char **>(::operator new(turns * sizeof(unsigned char *)));
	for (int row = 0; row < turns; ++row) {
		state->Grid[row] = static_cast<unsigned char *>(::operator new(cells));
		std::memcpy(state->Grid[row], rows + row * cells, cells);
	}
	return state;
}

std::string Narrow(Wstring const & text)
{
	return text.PeekBuffer() != nullptr ? std::string(text.PeekBuffer()) : std::string("<null>");
}

struct Stage
{
	Recorder Hidden{640, 480};
	Recorder Alternate{640, 480};
	Recorder Primary{640, 480};
	// The surfaces emptied after the map is gone (members go last first):
	// its destructor draws on all three unchecked (FIX WDTMapSurfacesNull).
	struct Unset
	{
		~Unset()
		{
			DSurface::Hidden = nullptr;
			DSurface::Alternate = nullptr;
			DSurface::Primary = nullptr;
		}
	} Surfaces;
	Mouse Pointer;
	BitFont Font;
	InputManagerClass Input;
	SelectionLayout Layout;

	Stage()
	{
		DSurface::Hidden = &Hidden;
		DSurface::Alternate = &Alternate;
		DSurface::Primary = &Primary;
		DSurface::IsFocused = true;
		WWMouseClass::Instance = &Pointer;
		BitFont::Instance = &Font;
		InputManagerClass::Instance = &Input;
		Layout.RefCount = 1; // the test's: the screens' references never delete it
		// A back button: the executable writes its frame through the
		// pointer (Set_Pressed, Set_Hover), so the screens never run
		// without one.
		Layout.BackButton = NoFramesOverlay();
		Layout.NormalFrame = 3;
		Layout.DepressedFrame = 4;
	}

	~Stage()
	{
		MSOverlayAnim * const button = Layout.BackButton;
		Layout.BackButton = nullptr;
		delete button;
		// The map dies after this body, the surfaces after it (Unset).
		WWMouseClass::Instance = nullptr;
		BitFont::Instance = nullptr;
		InputManagerClass::Instance = nullptr;
	}
};

void TestLoaders(Stage & stage)
{
	Selection screen;
	screen.MapPointer.Assign(&stage.Layout);
	auto * const campaign = new Campaign;
	campaign->unknown_44 = 3;
	screen.CampaignRef.Assign(campaign);

	INIClass ini;
	ini.WriteString("VoiceOvers", "SOVStartup", "11");
	ini.WriteString("VoiceOvers", "WinningThreshold", "3");
	ini.WriteString("VoiceOvers", "MegaWinningThreshold", "4");
	ini.WriteString("VoiceOvers", "LosingThreshold", "1");
	ini.WriteString("SOUNDS", "Click", "click.wav");
	ini.WriteString("SOUNDS", "Hover", "hover.wav");
	ini.WriteString("SOUNDS", "Theme", "wdt");
	ini.WriteString("SOUNDS", "After", "after.wav");
	ini.WriteString("LAYOUTS", "SOVZoomingTarget", "zoom.shp,1,2");
	ini.WriteString("LAYOUTS", "SOVTarget", "target.shp");
	ini.WriteString("LAYOUTS", "SOVTargetDividingFrame", "12");
	ini.WriteString("Bare", "Nothing", "0");

	Check("made: the defaults", screen.WinningThreshold == 0 && screen.MegaLosingThreshold == 0 && !screen.Skip
		&& screen.HoverState == -1 && screen.Hovered == -1 && screen.TargetDividingFrame == 0x20
		&& screen.LastMouse.X == -1 && screen.LastMouse.Y == -1);

	screen.Announcer.Side = 3;
	Wstring voices("VoiceOvers");
	screen.Load_Voices(ini, voices); // 0x76C970
	Check("voices: the announcer's lists", screen.Announcer.Startup.Count == 1 && screen.Announcer.Startup.Items[0] == 11);
	Check("voices: the thresholds (the missing one kept)", screen.WinningThreshold == 3
		&& screen.MegaWinningThreshold == 4 && screen.LosingThreshold == 1 && screen.MegaLosingThreshold == 0);

	Wstring sounds("SOUNDS");
	screen.Load_Sounds(ini, sounds); // 0x76CA60
	Check("sounds: two before the theme (no device: empty names)", screen.Sounds.Count == 2
		&& Narrow(screen.Sounds.Items[0]->Name) == "" && Narrow(screen.Sounds.Items[1]->Name) == "");
	Check("sounds: the theme, the keys after it not read", Narrow(screen.Theme) == "wdt");

	Wstring layouts("LAYOUTS");
	screen.Load_Layout(ini, layouts); // 0x76CBF0
	Check("layout: the zooming target", screen.ZoomingTarget != nullptr && Narrow(screen.ZoomingTarget->Name) == "zoom.shp"
		&& screen.ZoomingTarget->Field04 == 1 && screen.ZoomingTarget->Field08 == 2);
	Check("layout: the target, no palette file", screen.Target != nullptr && Narrow(screen.Target->Name) == "target.shp"
		&& screen.TargetPalette == nullptr);
	Check("layout: the dividing frame", screen.TargetDividingFrame == 12);

	Selection bare;
	bare.MapPointer.Assign(&stage.Layout);
	bare.CampaignRef.Assign(campaign);
	Wstring none("Bare");
	bare.Load_Layout(ini, none);
	Check("layout: no keys, no zooming target, an empty target", bare.ZoomingTarget == nullptr
		&& bare.Target != nullptr && Narrow(bare.Target->Name) == "" && bare.TargetDividingFrame == 0x20);
	bare.Load_Sounds(ini, none);
	Check("sounds: a value of 0", bare.Sounds.Count == 1 && bare.Theme == nullptr);

	// The lookup plays the first entry whose name differs (quirk kept);
	// with no device nothing is heard.
	screen.Play_Sound(Wstring("MouseCancel")); // 0x76EBE0
	screen.Play_Sound(Wstring(static_cast<char const *>(nullptr)));
	bare.Play_Sound(Wstring(""));
	Check("play: the entries kept", screen.Sounds.Count == 2 && bare.Sounds.Count == 1);
}

void TestPoll(Stage & stage)
{
	Selection screen;
	screen.MapPointer.Assign(&stage.Layout);
	stage.Input.Put(0x41);
	screen.Poll_Skip(); // 0x76E9D0
	Check("poll: another key, no skip, taken", !screen.Skip && stage.Input.Check() == 0);
	stage.Input.Put(0x41);
	stage.Input.Put(0x1B);
	stage.Input.Put(0x42);
	screen.Poll_Skip();
	Check("poll: escape skips, all taken", screen.Skip && stage.Input.Check() == 0);
}

void TestHoverAndShow(Stage & stage)
{
	auto * const screen = new Selection;
	screen->MapPointer.Assign(&stage.Layout);
	Check("map held", stage.Layout.RefCount == 2);
	stage.Layout.Hover = false;
	screen->Hover_Back(); // 0x76E180
	Check("hover: the back button hovered, the hint shown", stage.Layout.Hover && screen->HintText != nullptr
		&& screen->Anims.Count == 1 && stage.Layout.BackButton->Frame == 3);
	MSBitPrintAnim * const hint = screen->HintText;
	screen->Hover_Back();
	Check("hover again: nothing", screen->HintText == hint && screen->Anims.Count == 1);
	stage.Layout.Hover = false;

	Unsorted::UserInputLocked = true;
	bool const repeat = ThemeClass::Instance.IsScoreRepeat;
	ThemeClass::Instance.IsScoreRepeat = false;
	stage.Input.Put(0x41);
	stage.Pointer.Hides = 0;
	stage.Pointer.Shows = 0;
	stage.Hidden.Fills.clear();
	stage.Alternate.Fills.clear();
	stage.Primary.Wholes.clear();
	screen->Show(); // 0x76EEB0
	Check("show: input unlocked", !Unsorted::UserInputLocked);
	Check("show: no theme, the repeat flag left", !ThemeClass::Instance.IsScoreRepeat);
	Check("show: the mouse hidden, then shown again", stage.Pointer.Hides == 1 && stage.Pointer.Shows == 1
		&& stage.Pointer.Count == 0);
	Check("show: the screens cleared, the hidden one shown",
		stage.Alternate.Fills == std::vector<unsigned>{0} && stage.Hidden.Fills == std::vector<unsigned>{0}
			&& stage.Primary.Wholes == std::vector<Surface *>{&stage.Hidden});
	Check("show: the input dropped", stage.Input.Check() == 0);

	screen->Theme = Wstring("none");
	screen->Show();
	Check("show: a theme repeats", ThemeClass::Instance.IsScoreRepeat);
	ThemeClass::Instance.IsScoreRepeat = repeat;

	stage.Pointer.Hides = 0;
	stage.Pointer.Shows = 0;
	stage.Pointer.Count = -1;
	stage.Hidden.Fills.clear();
	stage.Alternate.Fills.clear();
	screen->OldColor = 0x1234;
	stage.Font.SetColor(7);
	delete screen; // 0x76EFE0 around 0x76C6E0
	Check("gone: the mouse hidden, then shown to 0", stage.Pointer.Hides == 1 && stage.Pointer.Shows == 2
		&& stage.Pointer.Count == 0);
	Check("gone: the screens cleared", stage.Alternate.Fills == std::vector<unsigned>{0}
		&& stage.Hidden.Fills == std::vector<unsigned>{0});
	Check("gone: the font's colour back", stage.Font.SetColor(0) == 0x1234);
	Check("gone: the map released", stage.Layout.RefCount == 1);
}

// Click on the back button (the territories' path needs the map's click
// picture): pressed, hovered with its hint once; `chosen` not written.
void TestClick(Stage & stage)
{
	Selection screen;
	screen.MapPointer.Assign(&stage.Layout);
	stage.Layout.BackButtonRect = RectangleStruct(10, 20, 30, 40);
	stage.Layout.Pressed = false;
	stage.Layout.Hover = false;
	Point2D const point{12, 22};
	bool chosen = true;
	screen.Click(&point, &chosen); // 0x76D180
	Check("click back: pressed and hovered, the hint shown", stage.Layout.Pressed && stage.Layout.Hover
		&& screen.HintText != nullptr && screen.Anims.Count == 1 && chosen);
	Check("click back: the button depressed", stage.Layout.BackButton->Frame == 4);
	MSBitPrintAnim * const hint = screen.HintText;
	stage.Layout.Pressed = false;
	chosen = false;
	screen.Click(&point, &chosen);
	Check("click back again: pressed, the hint kept", stage.Layout.Pressed && screen.HintText == hint && !chosen);
	stage.Layout.Pressed = false;
	stage.Layout.Hover = false;
}

void TestOutcome(Stage & stage)
{
	// Four territories, three turns; the Soviet side (3) counts the 2s.
	unsigned char const rows[12] = {1, 1, 1, 1, 2, 2, 0, 1, 2, 2, 2, 2};
	rc_ptr<WDTState> state;
	state.Assign(Make_State(4, 3, rows));
	auto * const campaign = new Campaign;
	WorldDominationTour::History::Make(&campaign->Past, state);
	campaign->unknown_44 = 3;

	Selection screen;
	screen.MapPointer.Assign(&stage.Layout);
	screen.CampaignRef.Assign(campaign);
	screen.WinningThreshold = 3;
	screen.MegaWinningThreshold = 4;
	screen.LosingThreshold = 1;
	screen.MegaLosingThreshold = 0;
	bool mega = false;
	Check("turn 0: none held, a mega loss", screen.Outcome(0, &mega) == 1 && mega); // 0x76E430
	Check("turn 1: two held, neither", screen.Outcome(1, &mega) == 2 && !mega);
	Check("turn 2: four held, a mega win", screen.Outcome(2, &mega) == 0 && mega);
	screen.MegaWinningThreshold = 5;
	Check("turn 2: a plain win", screen.Outcome(2, &mega) == 0 && !mega);
	screen.MegaLosingThreshold = -1;
	Check("turn 0: a plain loss", screen.Outcome(0, &mega) == 1 && !mega);
	Check("past the turns: no row, none held", screen.Outcome(9, &mega) == 1 && !mega);
	campaign->unknown_44 = 2;
	Check("the allied side counts the 1s", screen.Outcome(0, &mega) == 0 && !mega);
}

} // namespace

int main()
{
	::mkdir("w24w_wdtselection.d", 0755);
	if (::chdir("w24w_wdtselection.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	{
		Stage stage;
		TestLoaders(stage);
		TestPoll(stage);
		TestHoverAndShow(stage);
		TestClick(stage);
		TestOutcome(stage);
		Check("all released", stage.Layout.RefCount == 1);
	}
	if (failures == 0) {
		std::printf("w24w_wdtselection: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
