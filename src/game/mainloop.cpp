// The game's main loop (see game/mainloop.h): the flag of wave 16b, the
// loop and its frame wait wave 17a (network pass).

#include "game/mainloop.h"

#include "abstract/abstractclass.h"
#include "audio/audiocontroller.h"
#include "cell/cellclass.h"
#include "command/commandclass.h"
#include "convert/palettefade.h"
#include "display/displayclass.h"
#include "file/ccfileclass.h"
#include "foggedobject/foggedobjectclass.h"
#include "game/fpscounter.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ipx/ipxmanagerclass.h"
#include "layer/layerclass.h"
#include "layer/logicclass.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "object/objectclass.h"
#include "pending/seams_middle.h"
#include "pending/seams_net.h"
#include "planning/planningtokenclass.h"
#include "platform/sleep.h"
#include "platform/time.h"
#include "platform/wcsicmp.h"
#include "runtime/fpu.h"
#include "runtime/pending.h"
#include "runtime/systemtimer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "super/chronoscreeneffect.h"
#include "tactical/tacticalclass.h"
#include "target/targetclass.h"
#include "techno/technoclass.h"
#include "theme/themeclass.h"
#include "ui/inputmanagerclass.h"

#include <cstring>

int Game::SpecialDialog = 0; // 0xA8EDA0
bool Game::InMainLoop = false; // 0xABCD58

CDTimerClass Game::FrameTimer; // 0x887348
bool Game::SpeedControl = false; // 0xA8EDDC
bool Game::unknown_A8ED72 = false; // 0xA8ED72
bool Game::PlayerWon = false; // 0xA83D49
bool Game::PlayerLost = false; // 0xA8ECD0
bool Game::RestartRequested = false; // 0x8B41C0
bool Game::ExitRequested = false; // 0xA83D48
unsigned Game::ScrollFlags = 0; // 0xABCE14
int Game::ScrollRate = 21; // 0x82A030
float Game::ScrollBoost = 2.5f; // 0x82A034
int Game::RecordedWords[2] = {}; // 0xABCDFC, 0xABCE00
int Game::FrameSlack = 0; // 0xA8E314
unsigned Game::FramesThisSecond = 0; // 0xABCD40

// gamemd 0x55CBF0 Game::IsInMainLoop() (?)
bool Game::IsInMainLoop()
{
	return InMainLoop;
}

// 0x55CC00, not in the ledger (no marker)
void Game::EnterMainLoop()
{
	InMainLoop = true;
}

// 0x55CC10, not in the ledger (no marker)
void Game::LeaveMainLoop()
{
	InMainLoop = false;
}

// gamemd 0x5D5870 Game::MillisecondClock::MillisecondClock() (?)
Game::MillisecondClock::MillisecondClock()
{
	// timeBeginPeriod(1) (the import at 0x7E1538): the host's clock
	// already counts whole milliseconds.
}

// gamemd 0x5D5880 Game::MillisecondClock::~MillisecondClock() (?)
Game::MillisecondClock::~MillisecondClock()
{
	// timeEndPeriod(1) (0x7E152C): nothing to give back on the host.
}

// gamemd 0x55DEE0 Game::KeyboardProcess(DWORD &)
void Game::KeyboardProcess(unsigned & input)
{
	Message_Input(input); // 0x55E420
	if (input == 0) {
		return;
	}
	unsigned const pressed = input & ~0x800u;   // the release bit dropped
	unsigned const bare = input & 0xFFFFE0FFu;    // the modifiers (0x100 .. 0x1000) dropped
	// IndexClass::operator[] in line both times (0x55F6C0 for the archive,
	// 0x55F6E0 for the search; the static zero 0xB7883C when absent).
	CommandClass * command = CommandClass::Hotkeys[static_cast<int>(bare)]; // 0x87F680
	if (command == nullptr || !command->PreventCombinationOverride(pressed)) { // slot 5
		command = CommandClass::Hotkeys[static_cast<int>(pressed)];
	}

	if (command != nullptr) {
		// While the input is locked only the debug commands run (_wcsicmp
		// 0x7DD0F8 against "Debug", 0x8278B4). A null category (the base
		// class's) is read unchecked there; here it is not "Debug".
		WideChar const * const category = Unsorted::UserInputLocked ? command->GetUICategory() : nullptr; // slot 3
		bool const allowed = !Unsorted::UserInputLocked // 0xA8ED9C
			|| (category != nullptr && Platform_Wcsicmp(category, u"Debug") == 0);
		if (allowed) {
			if (command->ExtraTriggerCondition(input)) { // slot 6
				command->Execute(input); // slot 8
			}
			if (command->CheckLoop55E020(input)) { // slot 7
				int repeats = 0;
				if ((InputManagerClass::Instance->Check() & 0xFFFFu) == input) { // 0x54F000 on 0x87F770
					for (;;) {
						InputManagerClass::Instance->Get(); // 0x54F050
						unsigned const next = InputManagerClass::Instance->Check() & 0xFFFFu;
						++repeats;
						if (repeats >= 10 || next != input) {
							break;
						}
					}
				}
			}
			return;
		}
	}

	switch (bare) {
	case 0x1B: // Escape
		Seam::EventClass_Queue_Options(); // 0x647040, its answer dropped
		break;
	case 9: // Tab
		Seam::TabClass_Special_Dialog(&MapClass::Instance); // 0x6ABC40 on 0x87F7E8
		break;
	case 0x25: // left
		ScrollFlags = (input & 0x800) != 0 ? ScrollFlags & ~0x100u : ScrollFlags | 0x100u; // 0xABCE14
		break;
	case 0x27: // right
		ScrollFlags = (input & 0x800) != 0 ? ScrollFlags & ~0x1000u : ScrollFlags | 0x1000u;
		break;
	case 0x26: // up
		ScrollFlags = (input & 0x800) != 0 ? ScrollFlags & ~0x1u : ScrollFlags | 0x1u;
		break;
	case 0x28: // down
		ScrollFlags = (input & 0x800) != 0 ? ScrollFlags & ~0x10u : ScrollFlags | 0x10u;
		break;
	default:
		break;
	}
}

// pending 0x55E420 Game::Message_Input(DWORD &) (?)
void Game::Message_Input(unsigned & input)
{
	Pending::Call<void>(0x55E420, &input);
}

// pending 0x647260 Game::Process_Events() (?)
void Game::Process_Events()
{
	Pending::Call<void>(0x647260);
}

// gamemd 0x55F690 Game::Unpack_Target(TargetClass *, unsigned) (?)
void Game::Unpack_Target(TargetClass * target, TargetClass * result, unsigned packed)
{
	target->m_ID = static_cast<int>(packed & 0xFFFFFF);
	target->m_RTTI = static_cast<unsigned char>(packed >> 24);
	result->m_ID = target->m_ID;
	result->m_RTTI = target->m_RTTI;
}

namespace {

// What is left of FrameDelayTimer (on timeGetTime), as the loop computes
// it in line: TimeLeft less the milliseconds since StartTime, 0 once they
// reach it; TimeLeft for a stopped timer.
int Frame_Delay_Remaining()
{
	int left = Game::FrameDelayTimer.TimeLeft; // 0x887330
	if (Game::FrameDelayTimer.StartTime != -1) { // 0x887328
		int const elapsed = static_cast<int>(Platform_TimeGetTime() - static_cast<unsigned>(Game::FrameDelayTimer.StartTime));
		left = elapsed < left ? left - elapsed : 0;
	}
	return left;
}

// FrameDelayTimer started anew with `duration` ms: the clock read, the
// clock object made for the store and gone after it.
void Start_Frame_Delay(int duration)
{
	unsigned const start = Platform_TimeGetTime(); // 0x5D5890
	Game::MillisecondClock clock;                   // 0x5D5870
	Game::FrameDelayTimer.TimeLeft = duration;      // 0x887330
	Game::FrameDelayTimer.StartTime = static_cast<int>(start); // 0x887328
	// The Clock word (0x88732C) gets the stack word the clock object
	// lives in; left as it is here. The clock's destructor (0x5D5880)
	// runs at the end of the scope.
}

// FrameTimer started with `ticks` (the Clock word left as it is).
void Start_Frame_Timer(int ticks)
{
	Game::FrameTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x887348
	Game::FrameTimer.TimeLeft = ticks; // 0x887350
}

// A recorded selection entry: the TargetClass kind in the top byte and
// the id's low 24 bits; -1 for the null kind.
unsigned Pack_Target(ObjectClass * object)
{
	TargetClass const target(object); // 0x6E6AB0
	if (target.m_RTTI == 0) {
		return 0xFFFFFFFFu;
	}
	return (static_cast<unsigned>(target.m_RTTI) << 24) | (static_cast<unsigned>(target.m_ID) & 0xFFFFFF);
}

// The checksum of the selection: its packed entries summed.
int Selection_Sum()
{
	unsigned sum = 0;
	for (int i = 0; i < ObjectClass::CurrentObjects.Count; ++i) { // 0xA8ECC8
		sum += Pack_Target(ObjectClass::CurrentObjects.Items[i]); // 0xA8ECBC
	}
	return static_cast<int>(sum);
}

// The view and the selection into the recording (RecordingFlag 1).
void Record_Frame()
{
	CCFileClass & file = SessionClass::Instance.RecordFile; // 0xA8D58C
	Point2D view{};
	TacticalClass::Instance->GetTacticalCoord1(&view); // 0x6D6170
	file.WriteBytes(&view, 8); // 0x473AE0
	int count = ObjectClass::CurrentObjects.Count;
	file.WriteBytes(&count, 4);
	int sum = Selection_Sum();
	file.WriteBytes(&sum, 4);
	for (int i = 0; i < count; ++i) {
		unsigned packed = Pack_Target(ObjectClass::CurrentObjects.Items[i]);
		file.WriteBytes(&packed, 4);
	}
	file.WriteBytes(&Game::RecordedWords[0], 4); // 0xABCDFC
	file.WriteBytes(&Game::RecordedWords[1], 4); // 0xABCE00
	Game::RecordedWords[0] = 0;
	Game::RecordedWords[1] = 0;
}

// The view and the selection read back (RecordingFlag 2).
void Play_Frame()
{
	CCFileClass & file = SessionClass::Instance.RecordFile;
	Point2D view{};
	if (file.ReadBytes(&view, 8) == 8) { // 0x473B10
		TacticalClass::Instance->SetTacticalCoord(&view); // 0x6D6000
	}
	int count = 0;
	if (file.ReadBytes(&count, 4) == 4) {
		int const sum = Selection_Sum(); // over the selection as it is now
		int recorded = 0;
		file.ReadBytes(&recorded, 4); // the answer not looked at
		if (recorded != sum) {
			MapClass::UnselectAll(); // 0x48DC90
		}
		TechnoClass::MoveFeedback = true; // 0x822CF2
		for (int i = 0; i < count; ++i) {
			unsigned packed = 0;
			if (file.ReadBytes(&packed, 4) == 4) {
				TargetClass target(static_cast<AbstractClass *>(nullptr));
				TargetClass copy(static_cast<AbstractClass *>(nullptr));
				target.m_RTTI = 0;
				Game::Unpack_Target(&target, &copy, packed); // 0x55F690
				ObjectClass * const object = target.As_Object(); // 0x6E6FF0
				if (object != nullptr && recorded != sum) {
					object->Select(); // slot 83 (+0x14C)
					TechnoClass::MoveFeedback = false;
				}
			}
		}
		TechnoClass::MoveFeedback = true;
	}
	file.ReadBytes(&Game::RecordedWords[0], 4);
	file.ReadBytes(&Game::RecordedWords[1], 4);
	MapClass::Instance.RedrawSidebar(0); // 0x4F42F0
	MapClass::Instance.Render();         // 0x4F4480
}

// A campaign's first save: the scenario's file name with ".sav" for its
// extension, described as "[%s]" (0x82A05C) of the loaded UI name.
void Save_First_Frame()
{
	ScenarioClass const * const scenario = ScenarioClass::Instance;
	// The executable copies the name unbounded into 0x108 bytes and cuts
	// it at 260 characters; bounded here (room for ".sav" after it).
	char name[0x10C] = {};
	std::strncpy(name, scenario->FileName, 0x104); // +0x125C, char[0x104]
	name[0x104] = '\0';
	char * const dot = std::strrchr(name, '.'); // 0x7C8DF0
	if (dot != nullptr) {
		*dot = '\0';
	}
	std::strcat(name, ".sav"); // 0x82A068
	// swprintf (0x7CA564) of L"[%s]": the name between brackets (45
	// characters at most, the field's size).
	WideChar description[0x30] = {};
	WideChar const * const ui = scenario->UINameLoaded; // +0x13DA
	int at = 0;
	description[at++] = u'[';
	for (int i = 0; i < 0x2D && ui[i] != 0; ++i) {
		description[at++] = ui[i];
	}
	description[at++] = u']';
	description[at] = 0;
	ScenarioClass::SaveGame(name, description, false); // 0x67CEF0
}

} // namespace

// gamemd 0x55D360 Game::MainLoop()
bool Game::MainLoop()
{
	if (!Game::IsActive) { // 0xA8E9A0
		return true; // AL 1, the rest of EAX as it was
	}
	InMainLoop = true; // 0xABCD58
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	while (!DSurface::IsFocused) { // 0xA8ED80
		if (session.GameMode != 0 && session.GameMode != 5) {
			Platform::Sleep_For(10); // Sleep, 0x7E11F0
			Message_Pump();          // 0x5D4D50
			break;
		}
		Platform::Sleep_For(500);
		Message_Pump();
	}
	// An empty SessionClass function (0x69A300, dropped) is called once
	// the frame reaches the session's unknown_30AC.
	session.ProcessTimer = Platform_TimeGetTime(); // +0x324; timeGetTime 0x7E1530
	if (session.unknown_30D0 != 0) { // +0x30D0
		unknown_A8ED72 = true;
	}
	if (Unsorted::TacticalActive && Audio::HasDevice()) { // 0xA8E378 compared with 1; 0x407000
		int theme = ThemeClass::Instance.LastTheme; // 0xA83D14
		if (theme == -1) {
			theme = ThemeClass::Instance.QueuedTheme; // 0xA83D18
		}
		if (!GameOptionsClass::Instance.InGameMusic) { // 0xA8EBA5
			if (theme != -3) {
				ThemeClass::Instance.Stop(true); // 0x720EA0
				ThemeClass::Instance.Queue(-3);  // 0x720B20
			}
		} else if (theme == -1) {
			ThemeClass::Instance.Queue(-2);
		}
	}

	int const speed = GameOptionsClass::Instance.GameSpeed; // 0xA8EB60
	if (session.GameMode == 0) {
		if (!SpeedControl) { // 0xA8EDDC
			GameOptionsClass::Instance.GameSpeed = 2;
			Start_Frame_Timer(2);
		} else {
			Start_Frame_Timer(speed);
		}
	} else if (session.GameMode == 5 || session.CommProtocol != 2) { // +0x14
		Start_Frame_Timer(speed);
	} else if ((Unsorted::RecordingFlag & 2) != 0) { // 0xA8D5F8
		Start_Frame_Timer(0);
	} else {
		int delay = 33;
		int const fps = Game::Network::RequestedFPS; // 0xA8B558
		if (fps == 0) {
			Start_Frame_Timer(2);
		} else {
			Start_Frame_Timer(60 / fps);
			delay = 1000 / fps;
		}
		Start_Frame_Delay(delay);
		FrameDelayLeft = Frame_Delay_Remaining(); // 0xABCE04
		if (session.GameMode == 4) {
			int const maxAhead = Game::Network::MaxAhead; // 0xA8B550
			if (maxAhead > 30) {
				// The largest PlayerFrames entry of the connections (the
				// count asked again each time round; no more than the
				// array's eight entries here).
				int most = 0;
				for (int i = 0; i < IPXManagerClass::Instance.Num_Connections() && i < 8; ++i) { // 0x540F90
					if (most <= Game::Network::PlayerFrames[i]) { // 0xA8DB7C
						most = Game::Network::PlayerFrames[i];
					}
				}
				if (most != 0) {
					if (maxAhead / 4 <= most) {
						Start_Frame_Delay(Frame_Delay_Remaining() + 10);
					}
					if (maxAhead / 2 <= most) {
						Start_Frame_Delay(Frame_Delay_Remaining() + 10);
					}
					if (maxAhead * 3 / 4 <= most) {
						Start_Frame_Delay(Frame_Delay_Remaining() + 10);
					}
				}
			}
		}
	}

	if (session.GameMode == 0 || session.GameMode == 5) {
		ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230
		if (scenario->IsGamePaused) { // +0x630
			int left = scenario->PauseTimer.TimeLeft; // +0x628
			bool over = false;
			if (scenario->PauseTimer.StartTime == -1) { // +0x620
				over = left <= 0;
			} else {
				int const elapsed = static_cast<int>(SystemTimer::GetTime()) - scenario->PauseTimer.StartTime;
				if (elapsed < left) {
					left -= elapsed;
					over = left <= 0;
				} else {
					over = true;
				}
			}
			if (over) {
				scenario->IsGamePaused = false;
				ScenarioClass::EndPause(); // 0x684180
			}
		}
		if (scenario->PauseCount != 0) { // +0x62C
			Message_Pump();
			Game::CallBack(); // 0x48D080
			ChronoScreenEffect::Update(); // 0x53B560
			TacticalClass::Instance->Update(); // slot 23 (+0x5C)
			MapClass::Instance.Render(); // 0x4F4480
			Frame_Wait(); // 0x55E160
			InMainLoop = false;
			return !Game::IsActive;
		}
	}

	if ((Unsorted::RecordingFlag & 2) == 0 && SpecialDialog == 0 && DSurface::IsFocused) {
		unsigned key = 0;
		int x = 0;
		int y = 0;
		DisplayClass::Instance.GetInputAndUpdate(key, x, y); // 0x4F4320 on the map object
		KeyboardProcess(key); // 0x55DEE0
		if (Unsorted::EnableMPDebug) { // 0xA8B8B4
			Unsorted::DrawMPDebugInfo(); // 0x55F1E0 (CL 0 passed, not read)
		}
		if ((Unsorted::CurrentFrame & 7) == 7 && session.GameMode == 4) {
			IPXManagerClass::Instance.Update_Stats(); // 0x542520
		}
		FoggedObjectClass::MarkFoggedCells(); // 0x4D2370
		MapClass::Instance.Render();
	}
	DisplayClass::BandJustEnded = false; // 0xA8ED9D
	if ((Unsorted::RecordingFlag & 1) != 0 || (Unsorted::RecordingFlag & 2) != 0) {
		if ((Unsorted::RecordingFlag & 1) != 0) {
			Record_Frame();
		}
		if ((Unsorted::RecordingFlag & 2) != 0) {
			Play_Frame();
		}
	}
	LayerArray[2].Sort(); // 0x551A30 on 0x8A0390
	if (session.GameMode == 0 && !ScenarioClass::WasGameSaved) { // 0xABCE08
		ScenarioClass::WasGameSaved = true;
		Save_First_Frame();
	}
	LogicClass::Instance.Update(); // 0x55AFB0

	int scroll = ScrollRate; // 0x82A030
	if (InputManagerClass::IsKeyPressed(GameOptionsClass::Instance.KeyForceSelect1) // 0x54F5C0
		|| InputManagerClass::IsKeyPressed(GameOptionsClass::Instance.KeyForceSelect2)) {
		// fild, fmul DWORD (2.5), _ftol (0x7C5F00).
		scroll = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(scroll), static_cast<double>(ScrollBoost)));
	} else if (InputManagerClass::IsKeyPressed(GameOptionsClass::Instance.KeyForceFire1)
		|| InputManagerClass::IsKeyPressed(GameOptionsClass::Instance.KeyForceFire2)) {
		RectangleStruct const & rect = MapClass::Instance.MapRect; // 0x87F8DC, 0x87F8E0
		scroll = (rect.Width > rect.Height ? rect.Width : rect.Height) << 8;
	}
	DisplayClass * const display = &DisplayClass::Instance;
	if ((ScrollFlags & 0x100) != 0) { // 0xABCE14
		display->ScrollMap(6, &scroll, true); // 0x4A9840
	}
	if ((ScrollFlags & 0x1000) != 0) {
		display->ScrollMap(2, &scroll, true);
	}
	if ((ScrollFlags & 0x1) != 0) {
		display->ScrollMap(0, &scroll, true);
	}
	if ((ScrollFlags & 0x10) != 0) {
		display->ScrollMap(4, &scroll, true);
	}
	Seam::Planning_Unknown637550(); // 0x637550
	MessageListClass::Instance.Manage(); // 0x5D4430 on 0xA8BC60

	if ((session.GameMode == 3 || session.GameMode == 4) && session.MPGameMode != nullptr // +0x04
		&& !session.MPGameMode->vt_entry_04()) { // slot 1
		// The cell at (7, MapRect.Width + 5). Deliberate guard: an index
		// past the cell vector's capacity counts as no cell (the original
		// reads on).
		MapClass & map = MapClass::Instance;
		int const index = map.MapRect.Width * 512 + 0xA07; // shl 0xB, +0x281C bytes
		CellClass * const cell = index >= 0 && index < map.Cells.Capacity ? map.Cells.Items[index] : nullptr; // 0x87F924
		if (cell != nullptr && (cell->ShroudCounter != 1 || (cell->AltFlags & 0x18) != 0)) { // +0x130, +0x12C
			ScenarioClass::Instance->Random.RandomRanged(0, 2); // 0x65C7E0 on +0x218; the answer dropped
		}
	}

	int elapsed = static_cast<int>(Platform_TimeGetTime() - session.ProcessTimer);
	if (elapsed > 1000) {
		elapsed = 1000;
	}
	session.ProcessTicks += elapsed; // +0x328
	++session.ProcessFrames;         // +0x32C
	Process_Events();                // 0x647260
	Seam::Planning_Unknown637550();
	Game::CallBack();

	if (!PlayerWon && !PlayerLost && !RestartRequested && !ExitRequested) {
		++Unsorted::CurrentFrame; // 0xA8ED84
		if (ScenarioClass::InputUnlockFrame != 0 && ScenarioClass::InputUnlockFrame < Unsorted::CurrentFrame) { // 0xB07784
			ScenarioClass::UnlockUserInput(); // 0x684290
			ScenarioClass::InputUnlockFrame = 0;
		}
		Frame_Wait();                            // 0x55E160
		AbstractClass::RemoveAllInactive();      // 0x725C70
		Planning::Update();                      // 0x637270
		InMainLoop = false;
		return !Game::IsActive;
	}
	InMainLoop = false;
	return true;
}

// gamemd 0x55E160 Game::Frame_Wait() (?)
void Game::Frame_Wait()
{
	int left = FrameTimer.TimeLeft; // 0x887350
	if (FrameTimer.StartTime != -1) { // 0x887348
		int const elapsed = static_cast<int>(SystemTimer::GetTime()) - FrameTimer.StartTime;
		left = elapsed < left ? left - elapsed : 0;
	}
	int ticks = FrameTimer.TimeLeft;
	FrameSlack += left; // 0xA8E314
	SessionClass const & session = SessionClass::Instance;
	if (session.GameMode != 0 && session.GameMode != 5) {
		for (;;) {
			if (Frame_Delay_Remaining() == 0) {
				break;
			}
			Game::CallBack(); // 0x48D080
			if (SpecialDialog == 0 && DSurface::IsFocused) { // 0xA8EDA0; 0xA8ED80 compared with 1
				unsigned key = 0;
				// The input runs while more than 10 ms are left.
				if (Frame_Delay_Remaining() >= 11) {
					int x = 0;
					int y = 0;
					DisplayClass::Instance.GetInputAndUpdate(key, x, y); // 0x4F4320 on the map object
					KeyboardProcess(key); // 0x55DEE0
					TacticalClass::Instance->Update(); // slot 23 (+0x5C)
					MapClass::Instance.Render();       // 0x4F4480
				} else {
					Platform::Sleep_For(0);
				}
				if (Frame_Delay_Remaining() == 0) {
					break;
				}
			}
			Platform::Sleep_For(0);
		}
	} else {
		bool wait = false;
		if (FrameTimer.StartTime == -1) {
			wait = ticks != 0;
		} else {
			int const elapsed = static_cast<int>(SystemTimer::GetTime()) - FrameTimer.StartTime;
			if (elapsed < ticks) {
				ticks -= elapsed;
				wait = ticks != 0;
			}
		}
		if (wait) {
			Wait_Blit(); // 0x4A4830
			for (;;) {
				left = FrameTimer.TimeLeft;
				if (FrameTimer.StartTime != -1) {
					int const elapsed = static_cast<int>(SystemTimer::GetTime()) - FrameTimer.StartTime;
					if (left <= elapsed) {
						break;
					}
					left -= elapsed;
				}
				if (left == 0) {
					break;
				}
				// The ticks (16 ms each) are slept as milliseconds.
				int sleep = FrameTimer.TimeLeft;
				if (FrameTimer.StartTime != -1) {
					int const elapsed = static_cast<int>(SystemTimer::GetTime()) - FrameTimer.StartTime;
					sleep = sleep <= elapsed ? 0 : sleep - elapsed;
				}
				Platform::Sleep_For(static_cast<unsigned>(sleep));
			}
		}
	}

	// The frame rate, once a second: a function-local countdown (guard bit
	// 1 of 0xABCD94; StartTime 0xABCD88, TimeLeft 0xABCD90, made started
	// with nothing left; its destructor 0x55E410 to atexit).
	static CDTimerClass second{static_cast<int>(SystemTimer::GetTime()), 0, 0};
	int secondLeft = second.TimeLeft;
	if (second.StartTime != -1) {
		int const elapsed = static_cast<int>(SystemTimer::GetTime()) - second.StartTime;
		if (secondLeft <= elapsed) {
			secondLeft = 0;
		} else {
			secondLeft -= elapsed;
		}
	}
	if (secondLeft != 0) {
		return;
	}
	unsigned & frames = FPSCounter::TotalFramesElapsed;  // 0xABCD48
	unsigned & seconds = FPSCounter::TotalTimeElapsed; // 0xABCD4C
	frames += FramesThisSecond; // 0xABCD48 += 0xABCD40
	++seconds;                  // 0xABCD4C
	FPSCounter::CurrentFrameRate = FramesThisSecond; // 0xABCD44
	FramesThisSecond = 0;
	if (frames > 0x7FFFFFFFu) {
		frames = 0;
		seconds = 0;
	}
	second.StartTime = static_cast<int>(SystemTimer::GetTime());
	second.TimeLeft = 60;
	// The Clock word (0xABCD8C) gets a stack word; left as it is here.
}
