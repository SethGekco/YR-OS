#pragma once
// Not a test: what the tests of the map's input need now that the scroll
// layer's update (ScrollClass::Update, 0x6922E0) is real (wave 18g). The
// map's update (MouseClass::Update, 0x5BDDC0) hands the key and the mouse
// to it, and from there the whole chain of the layers runs: the scroll's
// mouse tracking (TrackMouse), the tab's update (the command bar's keys,
// the bottom strip under the mouse), the sidebar's (its activation and the
// strips' upkeep unless in Armageddon mode, its buttons while it is
// shown), the power bar's (while the sidebar is shown), the radar's (the
// diplomacy and options buttons: the key 0x80F3 asks for the options
// dialog, Game::SpecialDialog 1) and the display's (GScreenClass::Update).
//
// Quiet holds that chain to the parts that show what it was given, for the
// object's life: Armageddon mode (Unsorted::ArmageddonMode, which skips
// the sidebar's activation and its strips), the sidebar not shown (no
// sidebar or power bar upkeep), and the bottom strip
// (DisplayClass::BottomStripRect, read unchecked by the tab's update) at
// Strip, out of the way unless the test moves it (a mouse in it updates
// the cursor: DisplayClass::UpdateCursor(0, false), which shows it,
// DisplayClass::CursorShown). With Untracked set the mouse tracking takes
// its early way out (a button held over the battlefield, ScrollClass's
// +0x555A, with neither mouse button down) instead of looking at the map
// under the mouse. A scenario is lent while there is none (the tab data's
// upkeep reads it). Game::SpecialDialog is put back.
#include "display/displayclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"

namespace W18gLayers {

// The key the radar layer answers with the options dialog.
inline constexpr int OptionsKey = 0x80F3;

struct Quiet
{
	explicit Quiet(bool untracked = false)
		: SavedStrip(DisplayClass::BottomStripRect), SavedArmageddon(Unsorted::ArmageddonMode),
		  SavedActive(ScrollClass::Instance.IsSidebarActive), SavedHeld(ScrollClass::Instance.unknown_byte_555A),
		  SavedScenario(ScenarioClass::Instance), SavedDialog(Game::SpecialDialog)
	{
		DisplayClass::BottomStripRect = &Strip;
		Unsorted::ArmageddonMode = true;
		ScrollClass::Instance.IsSidebarActive = false;
		if (untracked) {
			ScrollClass::Instance.unknown_byte_555A = true;
		}
		if (ScenarioClass::Instance == nullptr) {
			ScenarioClass::Instance = &LentScenario();
		}
	}

	~Quiet()
	{
		DisplayClass::BottomStripRect = SavedStrip;
		Unsorted::ArmageddonMode = SavedArmageddon;
		ScrollClass::Instance.IsSidebarActive = SavedActive;
		ScrollClass::Instance.unknown_byte_555A = SavedHeld;
		ScenarioClass::Instance = SavedScenario;
		Game::SpecialDialog = SavedDialog;
	}

	Quiet(Quiet const &) = delete;
	Quiet & operator=(Quiet const &) = delete;

	static ScenarioClass & LentScenario()
	{
		static ScenarioClass scenario;
		return scenario;
	}

	RectangleStruct Strip{0, -100000, 0, 0};
	RectangleStruct * SavedStrip;
	bool SavedArmageddon;
	bool SavedActive;
	bool SavedHeld;
	ScenarioClass * SavedScenario;
	int SavedDialog;
};

} // namespace W18gLayers
