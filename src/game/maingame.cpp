// The game itself (Game::Main_Game 0x48CCC0, Conquer.CPP in the
// executable's paths) and the network statistics it writes (0x48E0B0).
// Wave 23b, lower range.
#include "game/winmain.h"

#include "convert/bytepalette.h"
#include "convert/palettefade.h"
#include "game/fpscounter.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/gametime.h"
#include "game/globals.h"
#include "game/init.h"
#include "game/mainloop.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/nullmodemclass.h"
#include "platform/storage.h"
#include "platform/window.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/specialdialog.h"
#include "ui/titlepicture.h"
#include "ui/tooltipmanager.h"
#include "ui/wwmouseclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdio>

bool Game::SelectGameFlag = true; // 0x81D4E0
int Game::InternetRoundWord = 0;  // 0xB0BDB8

// gamemd 0x48CCC0 Game::Main_Game(int, char * *) (?)
void Game::Main_Game(int argc, char ** argv)
{
	(void)argc; // ECX, never read
	(void)argv; // EDX, never read
	// 0x7CA650: the stack probe for the 0x1C28 bytes of locals (dropped).
	int const init = Init_Game(); // 0x52BA60
	if (init < 0) {
		char text[0x1400];
		char caption[0x800];
		Platform::Wide_To_Multi_Byte(StringTable::LoadString("TXT_INITGAME_FAILED", nullptr,
			"D:\\ra2mdpost\\Conquer.CPP", 0x236), -1, text, sizeof(text)); // 0x81D58C, 0x81D4F8; 0x7E124C
		Platform::Wide_To_Multi_Byte(StringTable::LoadString("TXT_SHORT_TITLE", nullptr,
			"D:\\ra2mdpost\\Conquer.CPP", 0x237), -1, caption, sizeof(caption)); // 0x81D57C
		// What does not fit leaves a full buffer unterminated
		// (WideCharToMultiByte), and the box reads on past it.
		if constexpr (Fixes::Enabled) {
			// FIX MainGameBoxTerminated: the executable hands the box a text or caption that filled its buffer unterminated (the box reads on past it); this ends each buffer at its last byte.
			text[sizeof(text) - 1] = 0;
			caption[sizeof(caption) - 1] = 0;
		}
		Platform::MessageBoxParams params;
		params.Size = 0x28;
		params.Owner = Game::hWnd;         // 0xB73550
		params.Instance = Game::hInstance; // 0xB732F0
		params.Text = text;
		params.Caption = caption;
		params.Style = 0x50010; // MB_ICONERROR | MB_SETFOREGROUND | MB_TOPMOST
		params.LanguageId = 0x400;
		Platform::Message_Box_Indirect(&params); // 0x7E1480
		return;
	}
	if (init > 0) {
		return;
	}

	// The exception handler's return point: the stack (0x8B3A7C), the
	// address 0x48CDA8 (0x8B3A80) and the frame (0x8B3A84) are stored for
	// a crash to resume here, and logged ("ExceptionReturnStack = %08X",
	// "ExceptionReturnAddress = %08X"; 0x4068E0, dropped). The host has no
	// structured exceptions and nothing converted reads them: not
	// modelled.
	// Select_Game gets SelectGameFlag in CL; it never reads it.
	while (Select_Game()) { // 0x52D9A0
		Unsorted::ScenarioInit = 0; // 0xA8E7AC
		SelectGameFlag = true;      // 0x81D4E0
		Fade_Palette_To(FileSystem::TEMPERAT_PAL, 15, nullptr); // 0x4A3C30; 0x885780
		bool input = true; // the executable calls through the manager's pointer unchecked
		if constexpr (Fixes::Enabled) {
			// FIX MainGameNoInputManager: the executable calls InputManagerClass::DoSomething through a null manager (0x87F770) and faults; this skips the call without one.
			input = InputManagerClass::Instance != nullptr;
		}
		if (input) {
			InputManagerClass::Instance->DoSomething(); // 0x54F720; 0x87F770
		}
		if ((Unsorted::RecordingFlag & 2) != 0) { // 0xA8D5F8, a playback
			WWMouseClass::Instance->HideCursor(); // 0x887640, slot 3
			RecordedWords[0] = 0;                 // 0xABCDFC
			RecordedWords[1] = 0;                 // 0xABCE00
		}
		if (SessionClass::Instance.GameMode == 4) { // 0xA8B238, an internet game
			RegisterGameStartTime(); // 0x6C87F0
			StatisticsSent = false;  // 0xA8F900
			InternetRoundWord = 0;   // 0xB0BDB8
			Network::AbnormalEnd = false; // 0xB0BD78
		}
		if (ToolTipManager::GameInstance != nullptr) { // 0x887368
			ToolTipManager::GameInstance->SetState(GameOptionsClass::Instance.Tooltips); // 0x7241A0; +0x20 0xA8EB80
		}
		Unsorted::UserInputLocked = ScenarioClass::Instance->UserInputLocked; // 0xA8ED9C; 0xA8B230 +0x35A2
		SpecialDialog = 0;            // 0xA8EDA0
		SpecialDialogsAllowed = true; // 0x822CFC
		SessionClass::Instance.Resume(); // 0x69BAB0

		for (;;) {
			if (MainLoop() && Handle_End()) { // 0x55D360, 0x55CFD0
				break;
			}
			ShowSpecialDialog(); // 0x48C8B0
			if (Handle_End()) { // 0x55CFD0
				break;
			}
		}

		OwnerDraw::ReloadFrame();           // 0x72DFB0
		SessionClass::Instance.Pause();     // 0x69BB40
		ScenarioStarted = false;            // 0xA8ED5C
		Unsorted::TacticalActive = false;   // 0xA8E378
		// "Game loop finished. Average FPS = %d" (TotalFramesElapsed over
		// TotalTimeElapsed, 0 without time; 0x4068E0, dropped).
		Write_MP_Stats(); // 0x48E0B0
		if (!Switch16) { // 0x8175B0
			Fade_Palette_To(FileSystem::BlackPalette, 30, nullptr); // 0x884E80
		}
		Refresh_Dialog_Frame(true); // 0x532100
		if ((Unsorted::RecordingFlag & 3) != 0) {
			SessionClass::Instance.RecordFile.Close(); // 0x473CE0 on 0xA8D58C
		}

		// The network game's end, unless a playback (RecordingFlag 2),
		// which ends here instead.
		int mode = SessionClass::Instance.GameMode;
		bool playbackEnds = false;
		if (mode == 2 || mode == 1) {
			if ((Unsorted::RecordingFlag & 2) == 0) {
				NullModemClass::Sign_Off(); // 0x5F0070
				mode = SessionClass::Instance.GameMode;
			}
		} else if (mode == 3) {
			if ((Unsorted::RecordingFlag & 2) != 0) {
				playbackEnds = true;
			} else {
				FreeNetworkInterface(); // 0x5DA720
				mode = SessionClass::Instance.GameMode;
			}
		}
		if (!playbackEnds && (mode == 3 || mode == 4 || mode == 2 || mode == 1)) {
			if ((Unsorted::RecordingFlag & 2) != 0) {
				playbackEnds = true;
			} else {
				SessionClass::Instance.Write_Chat_Settings(); // 0x699450
			}
		}
		if (playbackEnds || (Unsorted::RecordingFlag & 2) != 0) {
			// `and al, 0xFD`: only bit 1 of the low byte cleared.
			Unsorted::RecordingFlag &= ~2u;
			SessionClass::Instance.GameMode = 0;
			WWMouseClass::Instance->ShowCursor(); // slot 4
		}
	}
	if (WWMouseClass::Instance != nullptr) {
		WWMouseClass::Instance->ReleaseMouse(); // slot 5
	}
}

// gamemd 0x48E0B0 Game::Write_MP_Stats() (?)
void Game::Write_MP_Stats()
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode != 4) {
		return;
	}
	std::FILE * const file = std::fopen("mpstats.txt", "wt"); // 0x7CA845; 0x81D97C, 0x81D988
	if (file == nullptr) {
		return;
	}
	std::fprintf(file, "Frames: %d\n", Unsorted::CurrentFrame); // 0x7CA7D8; 0xA8ED84
	unsigned const average = FPSCounter::TotalTimeElapsed == 0 ? 0u // 0xABCD4C
		: FPSCounter::TotalFramesElapsed / FPSCounter::TotalTimeElapsed; // 0xABCD48, unsigned
	std::fprintf(file, "Average FPS: %d\n", static_cast<int>(average));
	std::fprintf(file, "Max MaxAhead: %d\n", session.MaxMaxAhead); // +0x330 0xA8B568
	std::fprintf(file, "Latency setting: %d\n", Network::LatencyFudge); // 0xA8DB9C
	std::fprintf(file, "Game speed setting: %d\n", GameOptionsClass::Instance.GameSpeed); // 0xA8EB60
	if (WinsockInterfaceClass * const net = WinsockInterfaceClass::Instance; net != nullptr) { // 0x887628
		for (int i = 0; i < net->Slot_18(); ++i) { // slot 18 (+0x48), asked again each round
			unsigned char const * const address = net->Slot_19(i); // slot 19 (+0x4C)
			if (address != nullptr) {
				std::fprintf(file, "Local address: %d.%d.%d.%d\n", address[0], address[1], address[2], address[3]);
			}
		}
	}
	for (SessionClass::MPStatsType const & stats : session.MPStats) { // +0x33C 0xA8B574, 0x68 each
		if (stats.Name[0] == 0) {
			continue;
		}
		std::fprintf(file, "\nName: %s\n", stats.Name);
		std::fprintf(file, "Address: %s\n", stats.Address.AsString(nullptr)); // 0x53F0E0
		std::fprintf(file, "Max avg round trip: %d\n", stats.MaxAvgRoundTrip);
		std::fprintf(file, "Max round trip: %d\n", stats.MaxRoundTrip);
		std::fprintf(file, "Resends: %d\n", stats.Resends);
		std::fprintf(file, "Frame sync stalls: %d\n", stats.FrameSyncStalls);
		std::fprintf(file, "Command cound stalls: %d\n", stats.CommandCoundStalls); // sic
		std::fprintf(file, "Lost: %d\n", stats.Lost);
		std::fprintf(file, "Percent lost: %d\n", stats.PercentLost);
	}
	std::fclose(file); // 0x7CA75B
}
