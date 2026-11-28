#include "event/exitwait.h"

#include "display/displayclass.h"
#include "event/netqueue.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/nullmodemclass.h"
#include "map/mapclass.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "ui/inputmanagerclass.h"

namespace {

// A countdown on the system clock as the wait keeps it, its construction
// and assignment inlined (0x6C8C40 for the time): started now with
// `ticks` to run.
void Start_Countdown(CDTimerClass & timer, int ticks)
{
	timer.StartTime = static_cast<int>(SystemTimer::GetTime());
	timer.TimeLeft = ticks;
}

// The inlined test of such a countdown: its time is up.
bool Countdown_Up(CDTimerClass const & timer)
{
	return timer.GetSystemTimeLeft() == 0;
}

// InputManagerClass::Check (0x54F000) on the object at 0x87F770, read
// unchecked (see FIX ExitWaitNoInputManager in Wait_To_Exit_Game).
void Check_Input()
{
	if constexpr (Fixes::Enabled) {
		if (InputManagerClass::Instance == nullptr) {
			return;
		}
	}
	InputManagerClass::Instance->Check();
}

} // namespace

// gamemd 0x648350 NetQueue::Wait_To_Exit_Game() (?)
//
// The log lines ("Waiting to exit game", "Entering wait loop", "Resending
// framesync", "Timed out waiting for end game!", "Dolist is full!",
// "Waiting for player %d on frame %d", "their_oldest_frame = %d", "All
// players have finished - ready to proceed to score screen") go to the
// compiled-out log (0x4068E0).
void NetQueue::Wait_To_Exit_Game()
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	// FIX ExitWaitNoInputManager: the executable checks the input through
	// InputManagerClass::Instance unchecked (a fault without one; the game
	// always has it); this checks nothing without one (Check_Input).
	void * manager = nullptr;
	char * buffer = nullptr;
	int maxlen = 0;
	if (session.GameMode >= 3 && session.GameMode <= 4) {
		maxlen = session.PacketBufferLength;  // +0x2808  0xA8DA40
		buffer = session.PacketBuffer;        // +0x25DA  0xA8D812
		manager = &IPXManagerClass::Instance; // 0xA8E9C0
	} else {
		maxlen = NullModemClass::Instance.MaxPacketLen - 14; // 0xA8EA78
		buffer = NullModemClass::Instance.unknown_04;       // 0xA8EA74
		manager = &NullModemClass::Instance;                // 0xA8EA70
	}
	MySent += static_cast<unsigned short>(Send_Packets(manager, buffer, maxlen, Game::Network::MaxAhead, MySent)); // 0x649CA0; 0xAFA400, a word

	CDTimerClass resend;    // esp+0x34
	CDTimerClass wait;      // esp+0x40
	CDTimerClass roundTrip; // esp+0x2C, StartTime only
	Start_Countdown(resend, 15);
	Start_Countdown(wait, 600);
	roundTrip.StartTime = static_cast<int>(SystemTimer::GetTime());
	// Modelling: the executable leaves the input's key and position unset
	// before the first GetInputAndUpdate, which sets all three before it
	// reads them; 0 here (never seen).
	unsigned key = 0; // esp+0x20
	int x = 0;        // esp+0x28
	int y = 0;        // esp+0x24

	for (;;) {
		Check_Input();
		if (Countdown_Up(resend)) {
			Start_Countdown(resend, 15);
			Send_FrameSync(manager, MySent); // 0x64A000
		}
		Manager_Service(manager); // slot 1
		if (Countdown_Up(wait)) {
			return; // timed out
		}

		for (int read = 1; read <= 64; ++read) {
			int length = 0; // esp+0x18
			int id = 0;     // esp+0x1C
			if (Manager_Get_Private_Message(manager, buffer, &length, &id) == 0) { // slot 3
				break;
			}
			Check_Input();
			if (session.GameMode == 1 || session.GameMode == 2) {
				int const serial = Process_Serial(buffer, 0); // 0x64A630
				if (serial == 4) {
					Manager_Service(manager);
					Start_Countdown(resend, 15);
					Start_Countdown(wait, 600);
				} else if (serial != 0) {
					return;
				}
			} else if (Process_Receive_Packet(manager, buffer, id, length, Timings, &roundTrip) == 3) { // 0x64A0C0; 0xAFA358
				return; // DoList full
			}
			Manager_Service(manager);
		}

		Game::CallBack(); // 0x48D080
		if (Game::SpecialDialog == 0) { // 0xA8EDA0
			DisplayClass::Instance.GetInputAndUpdate(key, x, y); // 0x4F4320 on the map object (0x87F7E8)
			Game::KeyboardProcess(key);                          // 0x55DEE0
			TacticalClass::Instance->Update();                   // slot 23; 0x887324
			MapClass::Instance.Render();                         // 0x4F4480
		}

		int oldest = Unsorted::CurrentFrame + 1000; // 0xA8ED84
		for (int i = 0; i < Manager_Num_Connections(manager); ++i) { // slot 4, asked each time round
			if (Timings[i].unknown_00 < oldest) {
				oldest = Timings[i].unknown_00;
			}
		}
		if (Game::Network::FrameSendRate + oldest >= Unsorted::CurrentFrame) { // 0xA8B554
			for (int i = 0; i < 4; ++i) {
				Send_FrameSync(manager, MySent);
			}
			return;
		}
		// "Waiting for player %d on frame %d": the first player with the
		// least frame. The executable reads Timings[-1] for the log when
		// no player is below the frame plus 1000; the log is compiled out,
		// so nothing is read here.
	}
}
