// VERIFIES 0x6C97E0 (StorageClass::Subtract)
// VERIFIES 0x645C30 (Quaternion::Quaternion)
// VERIFIES 0x6F03B0 (TeamClass::GetStrayDistance)
// VERIFIES 0x7B9930 (WWMouseClass::HideCursor)
// VERIFIES 0x7B9750 (WWMouseClass::ShowCursor)
// VERIFIES 0x7B9C30 (WWMouseClass::ReleaseMouse)
// VERIFIES 0x7B9D70 (WWMouseClass::func_20)
// VERIFIES 0x7B9D80 (WWMouseClass::CallFunc10)
// VERIFIES 0x7B92D0 (WWMouseClass::func_40)
// VERIFIES 0x7B9D90 (WWMouseClass::func_44)
// VERIFIES 0x6938C0 (ScrollClass::CancelBand)
// VERIFIES 0x684240 (ScenarioClass::LockUserInput)
// VERIFIES 0x684290 (ScenarioClass::UnlockUserInput)
// VERIFIES 0x684060 (ScenarioClass::PauseFor)
// VERIFIES 0x684180 (ScenarioClass::EndPause)
// VERIFIES 0x6A5F20 (SidebarClass::OnTechnoDestroyed)
// VERIFIES 0x6CB560 (SuperClass::Grant)
// VERIFIES 0x6CC080 (SuperClass::SetCharged)
// Expected values by hand from the pseudocode and the disassembly. The
// input manager's DoSomething (0x54F720, converted in wave 12b) runs the
// message pump (0x5D4D50, converted in wave 14b) twice each time - each
// run peeks once through the reader 0x53E770 (converted in wave 15a),
// whose PeekMessageA, put in by tests/w15a_peek.h, counts - and leaves the manager's read position at its write position; WWMouseClass::ShowCursor (0x7B9750,
// converted since) and HouseClass::IsAtBuildLimit (0x50B370) are the real
// ones, seen by their effects.
#include "fakes.h"
#include "w15a_peek.h"
#include "w12a_typerules.h"

#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "graphics/quaternion.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ui/inputmanagerclass.h"
#include "platform/mouse.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "runtime/storageclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "tactical/tacticalclass.h"
#include "team/teamclass.h"
#include "unittype/unittypeclass.h"
#include "ui/wwmouseclass.h"

#include <cstdio>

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

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
};

// A surface that records what CopyFromPart (slot 2) was given.
class Recorder : public Surface
{
public:
	Recorder() : Surface(640, 480) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool unknown1,
		bool unknown2) override
	{
		++Copies;
		To = *toRect;
		From = *fromRect;
		Source = source;
		Flag1 = unknown1;
		Flag2 = unknown2;
		return true;
	}
	int Copies = 0;
	RectangleStruct To{};
	RectangleStruct From{};
	Surface * Source = nullptr;
	bool Flag1 = true;
	bool Flag2 = false;
};

bool Same(RectangleStruct const & r, int x, int y, int w, int h)
{
	return r.X == x && r.Y == y && r.Width == w && r.Height == h;
}

void TestStorage()
{
	StorageClass held;
	held.Tiberiums[0] = 5.0f;
	held.Tiberiums[1] = 3.0f;
	held.Tiberiums[2] = 0.0f;
	held.Tiberiums[3] = 1.5f;
	StorageClass lost;
	lost.Tiberiums[0] = 1.0f;
	lost.Tiberiums[1] = 3.0f;
	lost.Tiberiums[2] = 2.0f;
	lost.Tiberiums[3] = 0.5f;
	StorageClass result;
	Check("Subtract: answers the result", held.Subtract(&result, &lost) == &result);
	Check("Subtract: every amount taken off, below zero too", held.Tiberiums[0] == 4.0f && held.Tiberiums[1] == 0.0f
		&& held.Tiberiums[2] == -2.0f && held.Tiberiums[3] == 1.0f);
	Check("Subtract: the copy", result.Tiberiums[0] == 4.0f && result.Tiberiums[1] == 0.0f && result.Tiberiums[2] == -2.0f
		&& result.Tiberiums[3] == 1.0f);
	Check("Subtract: the other untouched", lost.Tiberiums[0] == 1.0f && lost.Tiberiums[2] == 2.0f);

	Quaternion const q(1.0f, 2.0f, 3.0f, 4.0f);
	Check("Quaternion: the four parts in order", q.X == 1.0f && q.Y == 2.0f && q.Z == 3.0f && q.W == 4.0f);
}

void TestStray()
{
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	rules.Stray = 512;
	rules.RelaxedStray = 1024;
	static ScriptTypeClass type;
	static ScriptClass script;
	static TeamClass team;
	script.Type = &type;
	team.CurrentScript = &script;
	type.ScriptActions[0] = ScriptActionNode{0x35, 0};
	type.ScriptActions[1] = ScriptActionNode{0x36, 7};
	type.ScriptActions[2] = ScriptActionNode{0x34, 0};
	type.ScriptActions[3] = ScriptActionNode{0x37, 0};
	script.CurrentMission = 0;
	Check("stray: action 53 is relaxed", team.GetStrayDistance() == 1024);
	script.CurrentMission = 1;
	Check("stray: action 54 is relaxed", team.GetStrayDistance() == 1024);
	script.CurrentMission = 2;
	Check("stray: action 52 is not", team.GetStrayDistance() == 512);
	script.CurrentMission = 3;
	Check("stray: action 55 is not", team.GetStrayDistance() == 512);
	script.CurrentMission = -1;
	Check("stray: no action is not", team.GetStrayDistance() == 512);
	team.CurrentScript = nullptr;
	RulesClass::Instance = savedRules;
}

void TestMouse()
{
	Mouse mouse;
	Recorder screen;
	Recorder saved;
	Recorder other;
	Recorder buffer58;
	Recorder buffer6C;

	// func_44.
	mouse.ConfiningRect = RectangleStruct{10, 20, 100, 50};
	int x = 5;
	int y = 5;
	mouse.func_44(&x, &y);
	Check("func_44: below the corner is held at 0", x == 0 && y == 0);
	x = 200;
	y = 100;
	mouse.func_44(&x, &y);
	Check("func_44: beyond the size is held at size - 1", x == 99 && y == 49);
	x = 60;
	y = 45;
	mouse.func_44(&x, &y);
	Check("func_44: inside is made relative", x == 50 && y == 25);
	WWMouseClass::unknown_B78160 = true;
	x = 5;
	y = 5;
	mouse.func_44(&x, &y);
	Check("func_44: a negative y passes while the byte is set", x == 0 && y == -15);
	WWMouseClass::unknown_B78160 = false;

	// HideCursor, system cursor.
	Platform::Mouse_CursorDisplayCount = 2;
	Platform::Mouse_LockDepth = 0;
	mouse.RefCount = 0;
	mouse.Captured = false;
	mouse.HideCursor();
	Check("hide: the system cursor hidden until below zero", Platform::Mouse_CursorDisplayCount == -1);
	Check("hide: the count goes down, the mutex is given back", mouse.RefCount == -1 && Platform::Mouse_LockDepth == 0);
	mouse.HideCursor();
	Check("hide again: only the count", Platform::Mouse_CursorDisplayCount == -1 && mouse.RefCount == -2);

	// HideCursor, software cursor.
	mouse.RefCount = 0;
	mouse.Captured = true;
	mouse.DrawSurface = &screen;
	mouse.SavedBackground = &saved;
	mouse.ConfiningRect = RectangleStruct{100, 200, 400, 300};
	mouse.SavedRect = RectangleStruct{3, 4, 10, 12};
	mouse.HideCursor();
	Check("hide captured: the picture under the cursor is put back", screen.Copies == 1 && Same(screen.To, 103, 204, 10, 12)
		&& Same(screen.From, 0, 0, 10, 12) && screen.Source == &saved && !screen.Flag1 && screen.Flag2);
	Check("hide captured: the system cursor is left alone", Platform::Mouse_CursorDisplayCount == -1 && mouse.RefCount == -1
		&& Platform::Mouse_LockDepth == 0);
	mouse.RefCount = 0;
	mouse.SavedRect.Width = 0;
	mouse.HideCursor();
	Check("hide captured: nothing saved, nothing copied", screen.Copies == 1);
	mouse.SavedRect.Width = 10;
	mouse.RefCount = 0;
	mouse.SavedBackground = nullptr;
	mouse.HideCursor();
	Check("hide captured: no saved picture, nothing copied", screen.Copies == 1 && mouse.RefCount == -1);
	mouse.SavedBackground = &saved;

	// func_20 is HideCursor.
	mouse.RefCount = 5;
	mouse.func_20(RectangleStruct{1, 2, 3, 4});
	Check("func_20: one more hide", mouse.RefCount == 4 && screen.Copies == 1);

	// CallFunc10 is ShowCursor (converted): one hide undone; the count at
	// 0 and the mouse not captured, the system cursor is shown until its
	// own count is 0.
	{
		bool const wasCaptured = mouse.Captured;
		mouse.Captured = false;
		mouse.RefCount = -1;
		Platform::Mouse_CursorDisplayCount = -2;
		mouse.CallFunc10();
		Check("CallFunc10: ShowCursor", mouse.RefCount == 0 && Platform::Mouse_CursorDisplayCount == 0
			&& Platform::Mouse_LockDepth == 0 && screen.Copies == 1);
		mouse.Captured = wasCaptured;
	}

	// ReleaseMouse.
	mouse.Captured = false;
	mouse.RefCount = 0;
	Platform::Mouse_CursorDisplayCount = -3;
	mouse.ReleaseMouse();
	Check("release: nothing unless captured", Platform::Mouse_CursorDisplayCount == -3 && screen.Copies == 1);
	mouse.Captured = true;
	mouse.ReleaseMouse();
	Check("release: no longer captured, the cursor erased", !mouse.Captured && screen.Copies == 2
		&& Same(screen.To, 103, 204, 10, 12));
	Check("release: the system cursor shown until its count is 0", Platform::Mouse_CursorDisplayCount == 0
		&& Platform::Mouse_LockDepth == 0 && mouse.RefCount == 0);
	mouse.Captured = true;
	mouse.RefCount = -1;
	Platform::Mouse_CursorDisplayCount = -3;
	mouse.ReleaseMouse();
	Check("release while hidden: only the flag", !mouse.Captured && screen.Copies == 2 && Platform::Mouse_CursorDisplayCount == -3);

	// func_40.
	mouse.Captured = true;
	mouse.RefCount = 0;
	mouse.Buffer58 = &buffer58;
	mouse.Buffer6C = &buffer6C;
	mouse.Rect2 = RectangleStruct{7, 8, 20, 30};
	mouse.Rect3 = RectangleStruct{70, 80, 21, 31};
	mouse.func_40(&other, false);
	Check("func_40: Rect2 from the first buffer", other.Copies == 1 && Same(other.To, 7, 8, 20, 30) && Same(other.From, 0, 0, 20, 30)
		&& other.Source == &buffer58 && !other.Flag1 && other.Flag2);
	mouse.func_40(&other, true);
	Check("func_40: Rect3 from the second", other.Copies == 2 && Same(other.To, 70, 80, 21, 31) && Same(other.From, 0, 0, 21, 31)
		&& other.Source == &buffer6C);
	mouse.func_40(&screen, false);
	Check("func_40: not onto the mouse's own surface", screen.Copies == 2);
	mouse.func_40(nullptr, false);
	mouse.RefCount = -1;
	mouse.func_40(&other, false);
	Check("func_40: not while hidden", other.Copies == 2);
	mouse.RefCount = 0;
	mouse.Captured = false;
	mouse.func_40(&other, false);
	Check("func_40: not unless captured", other.Copies == 2);
	mouse.Captured = true;
	mouse.Buffer6C = nullptr;
	mouse.func_40(&other, false);
	Check("func_40: both buffers are needed", other.Copies == 2 && Platform::Mouse_LockDepth == 0);
	// The kept pictures are the test's own: cleared before the real
	// destructor (0x7B88D0) deletes them.
	mouse.SavedBackground = nullptr;
	mouse.Buffer58 = nullptr;
}

void TestInput()
{
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	Mouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	int const savedMode = SessionClass::Instance.GameMode;
	void * const savedWindow = Game::hWnd;
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = nullptr;
	AudioEventTag::List.InitHead();
	VocClass::TrackedList.InitHead();
	AudioDeviceTag * const savedDevice = Audio::Device;
	Audio::Device = nullptr;
	AudioStream * const savedSecond = AudioStream::Instance;
	AudioStream * const savedStream = VoxClass::Stream;
	AudioStream::Instance = nullptr;
	VoxClass::Stream = nullptr;
	VoxClass::PauseCount = 0;

	// Each DoSomething pumps twice (0x5D4D50, converted in wave 14b); with
	// the window below each run peeks once (Peek_Message 0x53E770, converted in wave 15a: its
	// PeekMessageA through tests/w15a_peek.h, answered: no
	// message): `told` counts the pumps (a removing read would count 100).
	int told = 0;
	W15aPeek::Queue input([&told](Platform::Message *, void *, unsigned, unsigned, unsigned remove) {
		told += remove == 0 ? 1 : 100;
		return 0;
	});
	static InputManagerClass inputManager;
	InputManagerClass * const manager = &inputManager;
	manager->field_318 = 5;
	InputManagerClass::Instance = manager;

	// CancelBand: the display's part, the byte, the capture.
	DisplayClass::Instance.DraggingRectangle = true;
	DisplayClass::BandJustEnded = false;
	ScrollClass::Instance.unknown_byte_555A = true;
	int window = 0;
	Game::hWnd = &window;
	Platform::Mouse_CaptureWindow = &window;
	Platform::Mouse_CaptureReleases = 0;
	ScrollClass::Instance.CancelBand();
	Check("CancelBand: the display's band is cancelled", !DisplayClass::Instance.DraggingRectangle && DisplayClass::BandJustEnded);
	Check("CancelBand: the byte and the capture", !ScrollClass::Instance.unknown_byte_555A && Platform::Mouse_CaptureReleases == 1
		&& Platform::Mouse_CaptureWindow == nullptr);
	int elsewhere = 0;
	Platform::Mouse_CaptureWindow = &elsewhere;
	ScrollClass::Instance.CancelBand();
	Check("CancelBand: another window's capture stays", Platform::Mouse_CaptureReleases == 1
		&& Platform::Mouse_CaptureWindow == &elsewhere);

	// LockUserInput.
	Platform::Mouse_CursorDisplayCount = 0;
	mouse.RefCount = 0;
	mouse.Captured = false;
	scenario.UserInputLocked = false;
	Unsorted::UserInputLocked = false;
	ScenarioClass::InputUnlockFrame = 77;
	DisplayClass::BandJustEnded = false;
	ScenarioClass::LockUserInput();
	Check("lock: the band cancelled, the cursor hidden once", DisplayClass::BandJustEnded && mouse.RefCount == -1
		&& Platform::Mouse_CursorDisplayCount == -1);
	Check("lock: both flags, the input manager, the frame", scenario.UserInputLocked && Unsorted::UserInputLocked && told == 2
		&& manager->field_314 == 5 && ScenarioClass::InputUnlockFrame == 0);
	ScenarioClass::LockUserInput();
	Check("lock again: a hidden cursor is not hidden once more", mouse.RefCount == -1 && told == 4);

	// UnlockUserInput: the cursor is shown until its count is 0.
	mouse.RefCount = -3;
	ScenarioClass::InputUnlockFrame = 9;
	ScenarioClass::UnlockUserInput();
	// ShowCursor (converted) three times; at 0 the system cursor, hidden
	// once by the lock, is shown again.
	Check("unlock: the cursor shown back to 0", mouse.RefCount == 0 && Platform::Mouse_CursorDisplayCount == 0);
	Check("unlock: flags cleared", !scenario.UserInputLocked && !Unsorted::UserInputLocked && told == 6
		&& ScenarioClass::InputUnlockFrame == 0);
	mouse.RefCount = -2;
	ScenarioClass::UnlockUserInput();
	Check("unlock when not locked: the cursor is left alone", mouse.RefCount == -2 && Platform::Mouse_CursorDisplayCount == 0
		&& told == 8);
	mouse.RefCount = 0;

	// PauseFor / EndPause.
	told = 0;
	SessionClass::Instance.GameMode = 0;
	scenario.PauseCount = 0;
	scenario.IsGamePaused = false;
	scenario.ElapsedTimer.StartTime = -1;
	scenario.ElapsedTimer.TimeLeft = 40;
	scenario.PauseTimer = CDTimerClass{};
	ScenarioClass::PauseFor(0);
	Check("pause(0): counted, the sound paused, the input locked", scenario.PauseCount == 1 && VoxClass::PauseCount == 1
		&& scenario.UserInputLocked && Unsorted::UserInputLocked && told == 2 && !ScenarioClass::InputWasLockedBeforePause);
	Check("pause(0): no pause timer, not marked paused", !scenario.IsGamePaused && scenario.PauseTimer.TimeLeft == 0
		&& scenario.ElapsedTimer.StartTime == -1 && scenario.ElapsedTimer.TimeLeft == 40);
	ScenarioClass::PauseFor(0);
	Check("pause again: only counted", scenario.PauseCount == 2 && VoxClass::PauseCount == 1 && told == 2);
	ScenarioClass::EndPause();
	Check("end one of two: only counted", scenario.PauseCount == 1 && VoxClass::PauseCount == 1 && scenario.UserInputLocked);
	ScenarioClass::EndPause();
	Check("end the last: unlocked, the sound resumed, the elapsed timer started", scenario.PauseCount == 0
		&& VoxClass::PauseCount == 0 && !scenario.UserInputLocked && !Unsorted::UserInputLocked && told == 4
		&& scenario.ElapsedTimer.StartTime != -1);
	ScenarioClass::EndPause();
	Check("end with none outstanding: nothing", scenario.PauseCount == 0 && VoxClass::PauseCount == 0 && told == 4);

	// With seconds: the pause timer; a running elapsed timer is stopped.
	scenario.ElapsedTimer.StartTime = 10;
	scenario.ElapsedTimer.TimeLeft = 40;
	ScenarioClass::PauseFor(3);
	Check("pause(3): the pause timer runs 180 ticks, marked paused", scenario.IsGamePaused && scenario.PauseTimer.TimeLeft == 180
		&& scenario.PauseTimer.StartTime != -1 && scenario.PauseCount == 1);
	Check("pause(3): the elapsed timer stopped with its ticks added", scenario.ElapsedTimer.StartTime == -1
		&& scenario.ElapsedTimer.TimeLeft == 40 + (scenario.PauseTimer.StartTime - 10));
	scenario.PauseTimer.TimeLeft = 0;
	ScenarioClass::PauseFor(5);
	Check("pause(5) while paused: the timer set again, nothing more", scenario.PauseTimer.TimeLeft == 300
		&& scenario.PauseCount == 1 && VoxClass::PauseCount == 1);
	ScenarioClass::EndPause();

	// A multiplayer game keeps its elapsed timer; input locked before the
	// pause stays locked after it.
	SessionClass::Instance.GameMode = 3;
	scenario.IsGamePaused = false;
	scenario.ElapsedTimer.StartTime = 10;
	scenario.UserInputLocked = true;
	told = 0;
	ScenarioClass::PauseFor(0);
	Check("pause in multiplayer: the elapsed timer runs on", scenario.ElapsedTimer.StartTime == 10);
	Check("pause with the input locked already: remembered, not locked again", ScenarioClass::InputWasLockedBeforePause && told == 0);
	ScenarioClass::EndPause();
	Check("end: the input stays locked", scenario.UserInputLocked && told == 0 && VoxClass::PauseCount == 0);
	scenario.UserInputLocked = false;

	InputManagerClass::Instance = nullptr;
	SessionClass::Instance.GameMode = savedMode;
	Game::hWnd = savedWindow;
	TacticalClass::Instance = savedTactical;
	Audio::Device = savedDevice;
	AudioStream::Instance = savedSecond;
	VoxClass::Stream = savedStream;
	WWMouseClass::Instance = savedMouse;
	ScenarioClass::Instance = savedScenario;
	Platform::Mouse_CaptureWindow = nullptr;
}

void TestSidebar()
{
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	static HouseClass player;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 500;
	static SidebarClass sidebar;
	static UnitTypeClass unitType;
	static BuildingTypeClass padType;
	static BuildingTypeClass * buildingTypes[1] = {&padType};
	BuildingTypeClass ** const savedItems = BuildingTypeClass::Array.Items;
	int const savedCount = BuildingTypeClass::Array.Count;
	BuildingTypeClass::Array.Items = buildingTypes;
	BuildingTypeClass::Array.Count = 1;

	// HouseClass::IsAtBuildLimit (0x50B370) decides: a BuildLimit of 0 is
	// reached at once, one of 5 is not while the house owns none.
	unitType.ArrayIndex = 0;
	padType.ArrayIndex = 0;
	auto AtLimit = [&](bool atLimit) {
		unitType.BuildLimit = atLimit ? 0 : 5;
		padType.BuildLimit = atLimit ? 0 : 5;
	};
	AtLimit(true);

	{
		FakeUnit unit;
		unit.Type = &unitType;
		auto Clear = [&]() {
			sidebar.SidebarNeedsRedraw = false;
			for (StripClass & tab : sidebar.Tabs) {
				tab.NeedsRedraw = false;
			}
			sidebar.unknown_53A0 = 0;
		};
		auto Flagged = [&](int tab) { return sidebar.SidebarNeedsRedraw && sidebar.Tabs[tab].NeedsRedraw; };

		HouseClass::CurrentPlayer = &player;
		sidebar.ActiveTabIndex = 3;
		sidebar.IsSidebarActive = false;
		Clear();
		sidebar.OnTechnoDestroyed(&unit);
		Check("destroyed: nothing while the sidebar is not active", !sidebar.SidebarNeedsRedraw);
		sidebar.IsSidebarActive = true;
		sidebar.OnTechnoDestroyed(nullptr);
		Check("destroyed: nothing for no techno", !sidebar.SidebarNeedsRedraw);
		HouseClass::CurrentPlayer = nullptr;
		sidebar.OnTechnoDestroyed(&unit);
		Check("destroyed: nothing without a player", !sidebar.SidebarNeedsRedraw);
		HouseClass::CurrentPlayer = &player;

		sidebar.OnTechnoDestroyed(&unit);
		Check("destroyed: at the limit the tab is flagged and the frame moved on", Flagged(3) && sidebar.unknown_53A0 == 502);
		Clear();
		sidebar.unknown_53A0 = 900;
		sidebar.OnTechnoDestroyed(&unit);
		Check("destroyed: a later frame is kept", Flagged(3) && sidebar.unknown_53A0 == 900);
		Clear();
		AtLimit(false);
		sidebar.OnTechnoDestroyed(&unit);
		Check("destroyed: below the limit nothing is flagged", !sidebar.SidebarNeedsRedraw && sidebar.unknown_53A0 == 0);
		AtLimit(true);
		Clear();
		sidebar.ActiveTabIndex = 2;
		sidebar.OnTechnoDestroyed(&unit);
		Check("destroyed: another tab showing: nothing", !sidebar.SidebarNeedsRedraw);
	}
	{
		FakeBuilding pad;
		pad.Type = &padType;
		padType.Helipad = true;
		padType.BuildCat = 0;
		sidebar.SidebarNeedsRedraw = false;
		sidebar.Tabs[3].NeedsRedraw = false;
		sidebar.unknown_53A0 = 0;
		sidebar.ActiveTabIndex = 3;
		AtLimit(false);
		sidebar.OnTechnoDestroyed(&pad);
		Check("destroyed: a helipad flags the vehicle tab while it shows, whatever the limit",
			sidebar.SidebarNeedsRedraw && sidebar.Tabs[3].NeedsRedraw && sidebar.unknown_53A0 == 502);
		sidebar.SidebarNeedsRedraw = false;
		sidebar.Tabs[3].NeedsRedraw = false;
		padType.Helipad = false;
		sidebar.OnTechnoDestroyed(&pad);
		Check("destroyed: any other building does not", !sidebar.SidebarNeedsRedraw);
		padType.Helipad = true;
		sidebar.ActiveTabIndex = 0;
		sidebar.Tabs[0].NeedsRedraw = false;
		sidebar.SidebarNeedsRedraw = false;
		sidebar.OnTechnoDestroyed(&pad);
		Check("destroyed: a building on the showing building tab, below the limit", !sidebar.SidebarNeedsRedraw
			&& !sidebar.Tabs[0].NeedsRedraw);
		AtLimit(true);
		sidebar.OnTechnoDestroyed(&pad);
		Check("destroyed: and at the limit", sidebar.SidebarNeedsRedraw && sidebar.Tabs[0].NeedsRedraw);
	}

	BuildingTypeClass::Array.Items = savedItems;
	BuildingTypeClass::Array.Count = savedCount;
	Unsorted::CurrentFrame = savedFrame;
	HouseClass::CurrentPlayer = savedPlayer;
	RulesClass::Instance = savedRules;
}

void TestSuper()
{
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 1000;
	static HouseTypeClass country;
	static HouseClass house;
	house.Type = &country;
	static SuperWeaponTypeClass type;
	static WideChar const name[] = u"Storm";
	type.UIName = name;
	type.RechargeTime = 300;
	static SuperClass super;
	super.Type = &type;
	super.Owner = &house;
	AudioStream * const savedStream = VoxClass::Stream;

	auto Fresh = [&]() {
		super.IsPresent = false;
		super.IsOneTime = false;
		super.IsReady = false;
		super.IsSuspended = false;
		super.CanHold = false;
		super.BlinkState = true;
		super.UIName = nullptr;
		super.CustomChargeTime = -1;
		super.RechargeTimer = CDTimerClass{};
		super.CameoChargeState = 5;
		super.ChargeDrainState = 2;
		super.ReadyFrame = 0;
		super.Animation = nullptr;
		super.AnimationGotInvalid = false;
		type.ManualControl = false;
		type.ShowTimer = false;
		type.UseChargeDrain = false;
		type.PreClick = false;
		country.MultiplayPassive = false;
		SuperClass::ShowTimers.Count = 0;
	};

	Fresh();
	super.IsPresent = true;
	Check("Grant: a weapon the house has is refused", !super.Grant(false, false, false) && super.BlinkState);

	Fresh();
	Check("Grant: the recharge is restarted", super.Grant(false, false, false));
	Check("Grant: present, lasting, the name taken, no blink", super.IsPresent && !super.IsOneTime && super.UIName == name
		&& !super.BlinkState);
	Check("Grant: the timer runs the type's time from now", super.RechargeTimer.StartTime == 1000 && super.RechargeTimer.TimeLeft == 300
		&& super.CameoChargeState == -1 && !super.IsReady);
	Check("Grant: no timer shown for a type without ShowTimer, drain state kept", SuperClass::ShowTimers.Count == 0
		&& super.ChargeDrainState == 2);

	Fresh();
	type.ShowTimer = true;
	type.UseChargeDrain = true;
	super.CustomChargeTime = 40;
	Check("Grant: custom time", super.Grant(false, false, false) && super.RechargeTimer.TimeLeft == 40);
	Check("Grant: a ShowTimer type joins the list, a charge-drain weapon goes to state 0", SuperClass::ShowTimers.Count == 1
		&& SuperClass::ShowTimers.Items[0] == &super && super.ChargeDrainState == 0);
	Fresh();
	type.ShowTimer = true;
	country.MultiplayPassive = true;
	super.Grant(false, false, false);
	Check("Grant: not for a passive country", SuperClass::ShowTimers.Count == 0);

	// On hold.
	Fresh();
	super.CanHold = true;
	Check("Grant on hold: still answers the restart", super.Grant(false, false, true));
	Check("Grant on hold: suspended, the timer stopped with its time", super.IsSuspended && super.RechargeTimer.StartTime == -1
		&& super.RechargeTimer.TimeLeft == 300);
	Fresh();
	super.Grant(false, false, true);
	Check("Grant on hold: not for a weapon that cannot be held", !super.IsSuspended && super.RechargeTimer.StartTime == 1000);

	// A suspended weapon that can be held leaves the hold first.
	Fresh();
	super.IsSuspended = true;
	super.CanHold = true;
	Check("Grant of a suspended weapon: restarted", super.Grant(false, false, false) && !super.IsSuspended
		&& super.RechargeTimer.StartTime == 1000);

	// ManualControl: the timer set and stopped, the answer false.
	Fresh();
	type.ManualControl = true;
	Check("Grant of a manual weapon: answers false", !super.Grant(false, false, false));
	Check("Grant of a manual weapon: the timer holds the full time, stopped", super.RechargeTimer.StartTime == -1
		&& super.RechargeTimer.TimeLeft == 300 && super.CameoChargeState == -1 && super.IsPresent);

	// One time: charged at once.
	{
		int said = 0;
		VoxClass::Stream = nullptr;
		Fresh();
		type.Type = 4; // no line for kind 4: nothing reaches the announcer
		type.UseChargeDrain = true;
		Check("Grant one time: restarted first", super.Grant(true, true, true));
		Check("Grant one time: ready now, nothing left on the timer", super.IsOneTime && super.IsReady && !super.IsSuspended
			&& super.RechargeTimer.StartTime == 1000 && super.RechargeTimer.TimeLeft == 0 && super.ReadyFrame == 1000);
		Check("Grant one time: a charge-drain weapon is ready to switch on", super.ChargeDrainState == 1);
		(void)said;
	}

	// SetCharged alone.
	Fresh();
	super.SetCharged(false);
	Check("SetCharged: nothing for a weapon the house lacks", !super.IsReady && super.ReadyFrame == 0);
	super.IsPresent = true;
	super.CustomChargeTime = 90;
	super.RechargeTimer.StartTime = -1;
	super.RechargeTimer.TimeLeft = 55;
	super.SetCharged(false);
	Check("SetCharged: ready, the timer restarted empty", super.IsReady && super.RechargeTimer.StartTime == 1000
		&& super.RechargeTimer.TimeLeft == 0 && super.ReadyFrame == 1000 && super.ChargeDrainState == 2);

	VoxClass::Stream = savedStream;
	Unsorted::CurrentFrame = savedFrame;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	TestStorage();
	TestStray();
	TestMouse();
	TestInput();
	TestSidebar();
	TestSuper();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
