// The game's main loop (Game::MainLoop) and its frame wait (Game::
// Frame_Wait), wave 17a network pass: the frame rate taken once a second,
// a stopped frame timer slept out (the ticks passed as milliseconds), a
// network game's frame delay waited out with the callback and the input;
// the loop when the game is not active, the pace of a LAN game, of an
// Internet game over protocol 2 (the frame delay lengthened for players
// running ahead) and of a campaign (speed 2 unless SpeedControl), a pause
// timer run out, the scroll keys (boosted by a force-select key, the map's
// larger side for a force-fire key), the order of the steps and the end of
// the game. Game::CallBack (0x48D080, real since wave 19a) writes to a
// log at its in-game movie question (tests/w19l_callbackprobe.h; its
// audio service 0x406F70 is real since wave 19b); the scroll layer's update that the map's input reaches (0x6922E0)
// is real since wave 18g, held to its mouse tracking's first look at the
// mouse (W18gLayers::Quiet with the mouse not tracked, for the whole run),
// which the fake mouse logs as "input".
// KeyboardProcess's chat handling (Message_Input 0x55E420) is real since
// wave 18a: every case starts with a typed line up and the key Escape
// (0x1B), which the line takes and closes; the input method's context
// let go (Platform::Ime_Associate_Context with none) logs "chat ended".
// The tiberium's growth and spread (0x722C40, 0x7221B0)
// that LogicClass::Update calls first are real since wave 18a: an ore type
// with no queues has its run-out timers restarted, and the tactical view's
// update (which LogicClass::Update calls after them) logs "logic" when it
// finds them restarted, then sets them run out again. Wave 17b: KeyboardProcess 0x55DEE0 and
// LogicClass::Update 0x55AFB0 are real, the test keeps a scenario and
// rules for the latter, whose tactical view update logs "tactical" after
// "logic"; the key Escape is taken by the chat line, so no options event. The
// map's input (DisplayClass::GetInputAndUpdate 0x4F4320) is real and takes
// the key from the input queue, where each case puts one; the scrolls
// (DisplayClass::ScrollMap 0x4A9840, TacticalClass::ScrollBy) are seen in
// the view's second position, the fogged objects' cells (FoggedObjectClass
// ::MarkFoggedCells 0x4D2370) have none to mark, and the planning upkeep
// (Planning::Update 0x637270) is seen in its warning flag, cleared at the
// frame's end;
// AbstractClass::RemoveAllInactive (0x725C70, real since wave 17a) logs
// through a dead object every case leaves in DestroyedObjects (its
// Release answers 0, so it is not deleted); the map's Render runs under the chrono screen
// effect (no tactical passes, no tab layer) and logs through the fake
// mouse, its slot 17 asking a window rectangle nobody has (as in
// tests/w14a_render_test.cpp); Sleep is a recorder. Expected values by
// hand from the pseudocode and the disassembly; a few depend on the
// milliseconds that pass while the test runs and are checked as ranges.
// Wave 18a: Process_Events 0x647260 and the planned packets' step
// (Planning::Queue_Taken_Packets 0x637550) are real. Every case starts
// with one packet in PlanningTokenClass::TakenPackets, put in front of
// DoList by the first step.
// Wave 19a: a campaign's Execute_DoList (0x64C380) is real; the campaign
// case sees it run through a timing window over the packet in front. The
// network game's events (0x6475F0) are real too, on frame 10, a multiple
// of the send rate (5), so that protocol 2 waits as well; DoList's packet
// stays (no house executes it, its frame is ahead).
// Wave 19b: the wait between frames inside them (0x648710) is real. With
// no packet to read it ends well at once (no player behind: no
// connections, or the least frame heard, 0, plus MaxAhead past frame 10),
// before the game's callback; the cases see the packet still in front
// and, with connections, the records' LastTime stamped. Process_Events'
// second step (a packet taken while waiting) is covered in
// tests/w18a_events_test.cpp and tests/w19n_netevents_test.cpp.
// VERIFIES 0x55D360 (Game::MainLoop())
// VERIFIES 0x55E160 (Game::Frame_Wait())
// VERIFIES 0x55F690 (Game::Unpack_Target(TargetClass *, unsigned))
// VERIFIES 0x5D5870 (Game::MillisecondClock::MillisecondClock())
// VERIFIES 0x5D5880 (Game::MillisecondClock::~MillisecondClock())
#include "abstract/abstractclass.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "event/netqueue.h"
#include "game/fpscounter.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "ipx/commbufferclass.h"
#include "ipx/ipxconnclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ipx/ipxmanagerclass.h"
#include "layer/logicclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "planning/planningtokenclass.h"
#include "platform/ime.h"
#include "platform/keyboard.h"
#include "platform/sleep.h"
#include "platform/time.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/systemtimer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "super/chronoscreeneffect.h"
#include "tactical/tacticalclass.h"
#include "target/targetclass.h"
#include "trigger/destroyedobjects.h"
#include "types/tiberiumclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"
#include "w18g_layerupdate.h"
#include "w19l_callbackprobe.h"
#include "w25f_chronosnapshot.h"

#include <cstdio>
#include <cstring>
#include <functional>
#include <optional>
#include <string>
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

using V = std::vector<std::string>;

V Log;
std::vector<unsigned> Sleeps;
std::function<void()> OnSleep;
std::function<void()> OnCallback;
unsigned InputKey = 0;
bool InLoopAtLogic = false;

// The ore type LogicClass::Update grows and spreads: its timers run out
// (started at -100 for 0 frames) until a step restarts them.
TiberiumClass * Ore = nullptr;

void OreRunOut()
{
	Ore->GrowthLogic.Timer.StartTime = -100;
	Ore->GrowthLogic.Timer.TimeLeft = 0;
	Ore->SpreadLogic.Timer.StartTime = -100;
	Ore->SpreadLogic.Timer.TimeLeft = 0;
}

// Both of the ore's timers restarted (Growth_All, then Spread_All):
// "logic", as the growth seam's handler logged before wave 18a.
void LogicSeen()
{
	if (Ore != nullptr && Ore->GrowthLogic.Timer.StartTime != -100 && Ore->SpreadLogic.Timer.StartTime != -100) {
		InLoopAtLogic = Game::InMainLoop;
		Log.push_back("logic");
		OreRunOut();
	}
}

void Record_Sleep(unsigned milliseconds)
{
	Sleeps.push_back(milliseconds);
	if (OnSleep) {
		OnSleep();
	}
}

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override {}
	void ShowCursor() override {}
	void func_3C(Surface *, bool) override {}
	void func_40(Surface *, bool) override { Log.push_back("render"); }
	// The scroll layer's update (0x6922E0) looks at the mouse first
	// (ScrollClass::TrackMouse 0x692F30, slot 13): the input step.
	void GetCoords(Point2D * buffer) const override
	{
		Log.push_back("input");
		WWMouseClass::GetCoords(buffer);
	}
};

struct Tactical : TacticalClass
{
	void Update() override
	{
		LogicSeen();
		Log.push_back("tactical");
	}
};

// The dead object RemoveAllInactive finds: its Release logs "inactive".
class Corpse : public AbstractClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	bool IsDead() const override { return true; }
	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		Log.push_back("inactive");
		return 0;
	}
};

Mouse mouse;
Tactical view;
InputManagerClass input;
Corpse * TheCorpse = nullptr;
BSurface CompositeSurface(4, 4);

// A planned packet (an empty PlanCommit event of house `house`) as
// Planning::TakePacket allocates it.
EventClass * Packet(int house)
{
	auto * const event = static_cast<EventClass *>(::operator new(sizeof(EventClass)));
	std::memset(static_cast<void *>(event), 0, sizeof(EventClass));
	event->Type = EventType::PlanCommit;
	event->HouseIndex = static_cast<char>(house);
	return event;
}

// Whether the packet of `house` is at DoList's front.
bool FrontIs(int house)
{
	EventQueue<0x4000> const & list = EventClass::DoList;
	return list.Count > 0 && list[list.Head].Type == EventType::PlanCommit && list[list.Head].HouseIndex == house;
}

// The first step's packet put in front of DoList, none left to take, and
// the network game's wait ended well (DoList executed after it, the
// packet kept: see the top).
bool PacketInFront()
{
	return PlanningTokenClass::TakenPackets.Count == 0 && FrontIs(1) && EventClass::DoList.Count == 1;
}

// The state every case starts from: a LAN game over protocol 1 with the
// window focused, nothing pending, no recording, the timers stopped.
void Reset()
{
	DynamicVectorClass<EventClass *> & packets = PlanningTokenClass::TakenPackets;
	for (int i = 0; i < packets.Count; ++i) {
		::operator delete(packets.Items[i]);
	}
	packets.Count = 0;
	packets.AddItem(Packet(1));
	EventClass::DoList.Count = EventClass::DoList.Head = EventClass::DoList.Tail = 0;
	Game::Network::FrameSendRate = 5; // frame 10 is a multiple: the network step waits
	Log.clear();
	Sleeps.clear();
	OnSleep = nullptr;
	OnCallback = nullptr;
	InputKey = 0x1B;
	if (!MessageListClass::Instance.IsEdit) {
		MessageListClass::Instance.AddEdit(0, 0, nullptr); // 0x5D4210
	}
	input = InputManagerClass();
	input.Put(static_cast<unsigned short>(InputKey));
	view.TacticalCoord1 = Point2D{0, 0};
	view.TacticalCoord2 = Point2D{0, 0};
	Planning::WarningShown = true;
	Planning::PendingRefusal = -1;
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 3;
	session.CommProtocol = 1;
	session.MPGameMode = nullptr;
	session.ProcessTicks = 5;
	session.ProcessFrames = 9;
	session.unknown_30D0 = 0;
	Game::IsActive = true;
	Game::InMainLoop = false;
	Game::SpecialDialog = 0;
	Game::SpeedControl = false;
	Game::unknown_A8ED72 = false;
	Game::PlayerWon = false;
	Game::PlayerLost = false;
	Game::RestartRequested = false;
	Game::ExitRequested = false;
	Game::ScrollFlags = 0;
	Game::FrameSlack = 100;
	Game::FrameTimer = CDTimerClass{};
	Game::FrameDelayTimer = CDTimerClass{};
	Game::FrameDelayLeft = 0;
	Game::Network::RequestedFPS = 0;
	Game::Network::MaxAhead = 0;
	DSurface::IsFocused = true;
	Unsorted::TacticalActive = false;
	Unsorted::RecordingFlag = 0;
	Unsorted::CurrentFrame = 10;
	ScenarioClass::InputUnlockFrame = 0;
	GameOptionsClass::Instance.GameSpeed = 4;
	DisplayClass::BandJustEnded = true;
	for (short & state : Platform::Keyboard_AsyncStates) {
		state = 0;
	}
	if (TheCorpse == nullptr) {
		TheCorpse = new Corpse(); // never deleted
	}
	DestroyedObjects.Clear();
	DestroyedObjects.AddItem(TheCorpse);
}

void TestFrameWait()
{
	// The first call takes the frame rate: the once-a-second countdown is
	// made with nothing left.
	Reset();
	SessionClass::Instance.GameMode = 0;
	Game::FramesThisSecond = 30;
	FPSCounter::CurrentFrameRate = 0;
	Game::Frame_Wait();
	Check("Frame_Wait: the frame rate taken", FPSCounter::CurrentFrameRate == 30 && Game::FramesThisSecond == 0);
	Check("Frame_Wait: a stopped timer with nothing left, no wait", Sleeps.empty() && Game::FrameSlack == 100);
	Game::FramesThisSecond = 7;
	Game::Frame_Wait();
	Check("Frame_Wait: not again within the second", FPSCounter::CurrentFrameRate == 30 && Game::FramesThisSecond == 7);

	// A stopped frame timer with 5 ticks left: added to the slack, then
	// slept as 5 milliseconds each time round until it is cleared.
	Reset();
	SessionClass::Instance.GameMode = 5;
	Game::FrameTimer.TimeLeft = 5;
	OnSleep = []() {
		if (Sleeps.size() == 2) {
			Game::FrameTimer.TimeLeft = 0;
		}
	};
	Game::Frame_Wait();
	Check("Frame_Wait: the ticks slept as milliseconds", Sleeps == std::vector<unsigned>{5, 5});
	Check("Frame_Wait: the slack", Game::FrameSlack == 105);
	Check("Frame_Wait: a campaign does not call back", Log.empty());

	// A network game waits out the frame delay: the callback each time
	// round; with a special dialog up no input, Sleep(0) instead.
	Reset();
	Game::FrameDelayTimer.TimeLeft = 20;
	Game::SpecialDialog = 1;
	OnCallback = []() { Game::FrameDelayTimer.TimeLeft -= 10; };
	Game::Frame_Wait();
	Check("Frame_Wait: the delay waited out", Log == V{"callback", "callback"} && Sleeps == std::vector<unsigned>{0, 0});
	Check("Frame_Wait: a stopped frame timer, nothing left", Game::FrameSlack == 100);

	// Focused: the input while more than 10 ms are left (15 after the
	// first callback), Sleep(0) once 0 are (the second).
	Reset();
	Game::FrameDelayTimer.TimeLeft = 30;
	OnCallback = []() { Game::FrameDelayTimer.TimeLeft -= 15; };
	Game::Frame_Wait();
	Check("Frame_Wait: the input with time to spare", Log == V{"callback", "input", "chat ended", "tactical", "render",
		"callback"} && Sleeps == std::vector<unsigned>{0, 0});

	// No time left at all: no callback.
	Reset();
	Game::Frame_Wait();
	Check("Frame_Wait: no delay", Log.empty() && Sleeps.empty());
}

void TestInactive()
{
	Reset();
	Game::IsActive = false;
	Check("MainLoop: not active", Game::MainLoop() && Log.empty() && !Game::InMainLoop && Unsorted::CurrentFrame == 10);
}

void TestLan()
{
	// Unfocused: one pump after 10 ms, then no input. A force-select key
	// held: the scroll step 21 x 2.5 cut to 52, for directions 6 and 0
	// (the step shared; TacticalClass::ScrollBy moves the view's second
	// position by it).
	Reset();
	DSurface::IsFocused = false;
	SessionClass::Instance.unknown_30D0 = 1;
	Game::ScrollFlags = 0x101;
	GameOptionsClass::Instance.KeyForceSelect1 = 0x11;
	Platform::Keyboard_AsyncStates[0x11] = static_cast<short>(0x8000);
	bool const done = Game::MainLoop();
	Check("MainLoop: LAN, the steps in order", Log == V{"logic", "tactical", "callback", "inactive"});
	Check("MainLoop: LAN, the packet in front", PacketInFront());
	Check("MainLoop: LAN, scrolled 52 left and 52 up", view.TacticalCoord2.X == -52 && view.TacticalCoord2.Y == -52);
	Check("MainLoop: LAN, the planning upkeep", !Planning::WarningShown);
	Check("MainLoop: LAN, the game goes on", !done && !Game::InMainLoop && InLoopAtLogic);
	Check("MainLoop: unfocused, 10 ms", Sleeps == std::vector<unsigned>{10});
	Check("MainLoop: the frame counted", Unsorted::CurrentFrame == 11 && SessionClass::Instance.ProcessFrames == 10
		&& SessionClass::Instance.ProcessTicks >= 5 && SessionClass::Instance.ProcessTicks <= 1005);
	Check("MainLoop: the options' speed", Game::FrameTimer.TimeLeft == 4 && Game::FrameTimer.StartTime != -1
		&& GameOptionsClass::Instance.GameSpeed == 4);
	Check("MainLoop: the slack", Game::FrameSlack >= 100 && Game::FrameSlack <= 104);
	Check("MainLoop: the flags", Game::unknown_A8ED72 && !DisplayClass::BandJustEnded);
	Check("MainLoop: no frame delay", Game::FrameDelayTimer.StartTime == -1 && Game::FrameDelayLeft == 0);

	// A force-fire key: the map's larger side x 256, the step shared by
	// the scrolls. Directions 2 and 4. The game is won: no frame counted,
	// no wait, no planning upkeep, true.
	Reset();
	DSurface::IsFocused = false;
	GameOptionsClass::Instance.KeyForceFire2 = 0x12;
	Platform::Keyboard_AsyncStates[0x12] = static_cast<short>(0x8000);
	RectangleStruct const savedRect = MapClass::Instance.MapRect;
	MapClass::Instance.MapRect.Width = 50;
	MapClass::Instance.MapRect.Height = 80;
	Game::ScrollFlags = 0x1010;
	Game::PlayerWon = true;
	Check("MainLoop: won", Game::MainLoop() && !Game::InMainLoop);
	Check("MainLoop: won, the steps", Log == V{"logic", "tactical", "callback"} && PacketInFront());
	Check("MainLoop: won, scrolled 20480 right and down", view.TacticalCoord2.X == 20480 && view.TacticalCoord2.Y == 20480);
	Check("MainLoop: won, no planning upkeep", Planning::WarningShown);
	Check("MainLoop: won, no frame counted", Unsorted::CurrentFrame == 10 && Game::FrameSlack == 100);
	MapClass::Instance.MapRect = savedRect;
	GameOptionsClass::Instance.KeyForceFire2 = 0;
	GameOptionsClass::Instance.KeyForceSelect1 = 0;
}

void TestInternet()
{
	// Over protocol 2 at 20 frames a second: the frame timer 3 ticks, the
	// frame delay 50 ms; the players' furthest frame (25) reaches a quarter
	// and a half of MaxAhead 40, not three quarters: 10 ms twice more.
	Reset();
	DSurface::IsFocused = false;
	SessionClass::Instance.GameMode = 4;
	SessionClass::Instance.CommProtocol = 2;
	Game::Network::RequestedFPS = 20;
	Game::Network::MaxAhead = 40;
	Game::Network::PlayerFrames[0] = 12;
	Game::Network::PlayerFrames[1] = 25;
	Game::Network::PlayerFrames[2] = 39; // past the connections' count
	// Two connections with queues (the network step asks their response
	// times).
	static IPXConnClass players[2];
	static CommBufferClass queues[2];
	for (int i = 0; i < 2; ++i) {
		players[i].Queue = &queues[i];
		IPXManagerClass::Instance.Connection[i] = &players[i];
	}
	IPXManagerClass::Instance.NumConnections = 2;
	int delay = -1;
	OnCallback = [&delay]() {
		if (delay == -1) {
			delay = Game::FrameDelayTimer.TimeLeft;
			Game::FrameDelayTimer.TimeLeft = 0;
		}
	};
	// The wait stamps the records of the two connections (LastTime,
	// timeGetTime read once), not the third.
	for (NetQueue::PlayerTiming & timing : NetQueue::Timings) {
		timing.LastTime = 0;
	}
	unsigned const before = Platform_TimeGetTime();
	Check("MainLoop: Internet", !Game::MainLoop());
	unsigned const after = Platform_TimeGetTime();
	Check("MainLoop: Internet, the records stamped", NetQueue::Timings[0].LastTime - before <= after - before
		&& NetQueue::Timings[1].LastTime == NetQueue::Timings[0].LastTime && NetQueue::Timings[2].LastTime == 0);
	Check("MainLoop: Internet, the frame timer", Game::FrameTimer.TimeLeft == 3);
	Check("MainLoop: Internet, the delay with 20 ms more", delay >= 61 && delay <= 70);
	Check("MainLoop: Internet, the delay left", Game::FrameDelayLeft >= 41 && Game::FrameDelayLeft <= 50);
	Check("MainLoop: Internet, the steps", Log == V{"logic", "tactical", "callback", "inactive"} && PacketInFront());

	// No frame rate asked: 2 ticks, 33 ms; MaxAhead 30 adds nothing.
	Reset();
	DSurface::IsFocused = false;
	SessionClass::Instance.GameMode = 4;
	SessionClass::Instance.CommProtocol = 2;
	Game::Network::MaxAhead = 30;
	delay = -1;
	OnCallback = [&delay]() {
		if (delay == -1) {
			delay = Game::FrameDelayTimer.TimeLeft;
			Game::FrameDelayTimer.TimeLeft = 0;
		}
	};
	Game::MainLoop();
	Check("MainLoop: no frame rate", Game::FrameTimer.TimeLeft == 2 && delay == 33
		&& Game::FrameDelayLeft >= 24 && Game::FrameDelayLeft <= 33);

	// A LAN game over protocol 2 is paced the same; MaxAhead is the
	// Internet's only.
	Reset();
	DSurface::IsFocused = false;
	SessionClass::Instance.CommProtocol = 2;
	Game::Network::RequestedFPS = 10;
	Game::Network::MaxAhead = 40;
	delay = -1;
	OnCallback = [&delay]() {
		if (delay == -1) {
			delay = Game::FrameDelayTimer.TimeLeft;
			Game::FrameDelayTimer.TimeLeft = 0;
		}
	};
	Game::MainLoop();
	Check("MainLoop: LAN over protocol 2", Game::FrameTimer.TimeLeft == 6 && delay == 100);

	IPXManagerClass::Instance.NumConnections = 0;
	for (int i = 0; i < 2; ++i) {
		IPXManagerClass::Instance.Connection[i] = nullptr;
		players[i].Queue = nullptr; // the queues are the test's own
	}
	for (int & frames : Game::Network::PlayerFrames) {
		frames = 0;
	}
	Game::Network::MaxAhead = 0;
	Game::Network::RequestedFPS = 0;
}

void TestFocused()
{
	// Focused: the map's input (the key taken from the queue), the key
	// acted on, the fogged cells marked (none) and the map drawn before
	// the logic.
	Reset();
	Check("MainLoop: focused", !Game::MainLoop());
	Check("MainLoop: focused, the steps", Log == V{"input", "chat ended", "render", "logic", "tactical", "callback",
		"inactive"} && Sleeps.empty() && PacketInFront());
	Check("MainLoop: focused, the key taken", input.Check() == 0);

	// A special dialog up: no input.
	Reset();
	Game::SpecialDialog = 2;
	Game::MainLoop();
	Check("MainLoop: a special dialog", Log == V{"logic", "tactical", "callback", "inactive"} && PacketInFront()
		&& input.Check() == 0x1B && MessageListClass::Instance.IsEdit);
}

void TestCampaign()
{
	static ScenarioClass scenario;
	scenario.TiberiumGrowthEnabled = true; // the ore's steps run: "logic"
	ScenarioClass * const saved = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	bool const wasSaved = ScenarioClass::WasGameSaved;
	ScenarioClass::WasGameSaved = true;

	// Speed 2 for a campaign, the options' speed set too; a pause whose
	// timer ran out ends (EndPause: no pause outstanding, nothing more).
	// The frame timer is waited out (cut short by the sleep recorder).
	Reset();
	SessionClass::Instance.GameMode = 0;
	scenario.IsGamePaused = true;
	scenario.PauseTimer = CDTimerClass{};
	OnSleep = []() { Game::FrameTimer.TimeLeft = 0; };
	// Execute_DoList is real (wave 19a): a timing window over the packet
	// put in front shows it ran (the packet moved to the window's end and
	// kept, no house listed to execute it).
	EventClass::TimingFrame = 0;
	EventClass::TimingDeferFrame = 1000;
	Check("MainLoop: campaign", !Game::MainLoop());
	Check("MainLoop: campaign, speed 2", GameOptionsClass::Instance.GameSpeed == 2 && Unsorted::CurrentFrame == 11);
	Check("MainLoop: campaign, the frame timer slept on", Sleeps.size() <= 1);
	Check("MainLoop: campaign, the pause over", !scenario.IsGamePaused);
	Check("MainLoop: campaign, the steps", Log == V{"input", "chat ended", "render", "logic", "tactical", "callback",
		"inactive"});
	Check("MainLoop: campaign, the events executed", FrontIs(1) && EventClass::DoList.Count == 1
		&& EventClass::DoList[EventClass::DoList.Head].Frame == 1000);
	EventClass::TimingFrame = 0;
	EventClass::TimingDeferFrame = 0;

	// SpeedControl keeps the options' speed (0: no wait); a pause with
	// time left goes on.
	Reset();
	SessionClass::Instance.GameMode = 0;
	Game::SpeedControl = true;
	GameOptionsClass::Instance.GameSpeed = 0;
	scenario.IsGamePaused = true;
	scenario.PauseTimer.StartTime = static_cast<int>(SystemTimer::GetTime());
	scenario.PauseTimer.TimeLeft = 600;
	Game::MainLoop();
	Check("MainLoop: SpeedControl", GameOptionsClass::Instance.GameSpeed == 0 && Game::FrameTimer.TimeLeft == 0
		&& Sleeps.empty());
	Check("MainLoop: the pause goes on", scenario.IsGamePaused);

	// LIBRARY Delta 4: RA2MD.INI [Phobos] CampaignDefaultGameSpeed=6 holds
	// a campaign at GameSpeed 0 (no wait) instead of 2.
	Reset();
	SessionClass::Instance.GameMode = 0;
	scenario.IsGamePaused = false;
	CCINIClass::INI_RA2MD.WriteInteger("Phobos", "CampaignDefaultGameSpeed", 6, false);
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Library::Delta4::Read_Speed_Options();
	Game::MainLoop();
	Check("MainLoop: Delta 4 CampaignDefaultGameSpeed=6", GameOptionsClass::Instance.GameSpeed == 0
		&& Game::FrameTimer.TimeLeft == 0 && Sleeps.empty());
	Library::Clear();
	CCINIClass::INI_RA2MD.Clear("Phobos", "CampaignDefaultGameSpeed");

	// A skirmish: the options' speed.
	Reset();
	SessionClass::Instance.GameMode = 5;
	scenario.IsGamePaused = false;
	GameOptionsClass::Instance.GameSpeed = 0;
	Game::MainLoop();
	Check("MainLoop: skirmish", GameOptionsClass::Instance.GameSpeed == 0 && Game::FrameTimer.TimeLeft == 0);

	ScenarioClass::WasGameSaved = wasSaved;
	ScenarioClass::Instance = saved;
}

void TestSmall()
{
	TargetClass target(static_cast<AbstractClass *>(nullptr));
	TargetClass copy(static_cast<AbstractClass *>(nullptr));
	Game::Unpack_Target(&target, &copy, 0x1A123456u);
	Check("Unpack_Target", target.m_ID == 0x123456 && target.m_RTTI == 0x1A && copy.m_ID == 0x123456
		&& copy.m_RTTI == 0x1A);
	Game::Unpack_Target(&target, &copy, 0xFFFFFFFFu);
	Check("Unpack_Target: -1", target.m_ID == 0xFFFFFF && target.m_RTTI == 0xFF && copy.m_ID == 0xFFFFFF);

	// The clock asks Windows for a timer resolution and gives it back:
	// nothing on the host.
	{
		Game::MillisecondClock clock;
	}
	Check("MillisecondClock", true);
}

} // namespace

int main()
{
	Platform::SleepHandler = Record_Sleep;
	WWMouseClass::Instance = &mouse;
	InputManagerClass * const savedInput = InputManagerClass::Instance;
	InputManagerClass::Instance = &input;
	TacticalClass::Instance = &view;
	DSurface::Composite = &CompositeSurface;
	ChronoScreenEffect::Status = 1; // the map drawn without the tactical passes
	// The effect's snapshot, which the game always has while it runs (the
	// twist reads it unchecked: FIX ChronoTwistNoSnapshot).
	W25fChronoSnapshot snapshot;
	Platform::ClientRectHandler = [](void *, LTRBStruct *) { return 0; };

	// Game::CallBack (real since wave 19a) also services the global channel
	// in GameMode 3 and 4 (Game::Service_Global_Channel, 0x48D1E0, real
	// since wave 19a; with the IPX manager idle it only pumps).
	CallBackProbe::Probe callback{[]() {
		Log.push_back("callback");
		if (OnCallback) {
			OnCallback();
		}
	}};
	// The mouse layer's update (0x5BDDC0) is real since wave 17b: with the
	// cursor at rest it hands the key and the mouse on to the scroll
	// layer's (0x6922E0, real since wave 18g), whose look at the mouse
	// logs (Mouse::GetCoords; the key and the mouse handed on are checked
	// in tests/w17l_displayinput_test.cpp and w17m_mouselayer_test.cpp).
	Platform::ImeAssociateHandler = [](void *, void * context) -> void * {
		if (context == nullptr) {
			Log.push_back("chat ended");
		}
		return nullptr;
	};
	static ScenarioClass logicScenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &logicScenario;
	logicScenario.TiberiumGrowthEnabled = true;
	// Left alive (wave 18b): its destructor would announce it to the
	// rules gone by then.
	static TiberiumClass & ore = *new TiberiumClass;
	ore.Growth = 10;
	ore.Spread = 10;
	Ore = &ore;
	OreRunOut();
	int const tiberiums = TiberiumClass::Array.Count;
	TiberiumClass::Array.AddItem(&ore);
	static RulesClass logicRules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &logicRules;
	// Wave 19a: the network game's events (Game::Process_Network_Events,
	// 0x6475F0) and the packets' compressed events (0x64B660; OutList is
	// empty, they add none) are real; since wave 19b the wait between
	// frames inside them (0x648710) too (see the top).
	// The player's house and country, for a campaign's events (left
	// alive: their destructors would announce them to the rules gone by
	// then).
	auto * const country = new HouseTypeClass;
	country->ArrayIndex = 7;
	auto * const player = new HouseClass;
	player->Type = country;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = player;

	std::optional<W18gLayers::Quiet> layers;
	layers.emplace(true);

	TestFrameWait();
	TestInactive();
	TestLan();
	TestInternet();
	TestFocused();
	TestCampaign();
	TestSmall();

	Reset();
	layers.reset();
	Game::IsActive = false;
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.CommProtocol = 0;
	GameOptionsClass::Instance.GameSpeed = 0;
	Unsorted::CurrentFrame = 0;
	ScenarioClass::Instance = savedScenario;
	TiberiumClass::Array.Count = tiberiums;
	Ore = nullptr;
	RulesClass::Instance = savedRules;
	Platform::ClientRectHandler = nullptr;
	ChronoScreenEffect::Status = 0;
	DSurface::Composite = nullptr;
	DSurface::Temp = nullptr;
	TacticalClass::Instance = nullptr;
	WWMouseClass::Instance = nullptr;
	InputManagerClass::Instance = savedInput;
	Platform::SleepHandler = nullptr;
	MessageListClass::Instance.RemoveEdit();
	Platform::ImeAssociateHandler = nullptr;
	HouseClass::CurrentPlayer = savedPlayer;
	for (int i = 0; i < PlanningTokenClass::TakenPackets.Count; ++i) {
		::operator delete(PlanningTokenClass::TakenPackets.Items[i]);
	}
	PlanningTokenClass::TakenPackets.Count = 0;
	EventClass::DoList.Count = EventClass::DoList.Head = EventClass::DoList.Tail = 0;
	Game::Network::FrameSendRate = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
