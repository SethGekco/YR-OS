// The World Domination Tour's screens (wol/wdtscreen.h), wave 24w.

#include "wol/wdtscreen.h"

#include "file/ccfileclass.h"
#include "game/gameoptionsclass.h"
#include "game/videomode.h"
#include "graphicmenu/graphicmenu.h"
#include "graphics/surface.h"
#include "lobby/lobby.h"
#include "mapseed/mapseedclass.h"
#include "mix/mixfileclass.h"
#include "movie/movie.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "runtime/debuglog.h"
#include "runtime/wstring.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stringtable.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "wol/buddygames.h"
#include "wol/channellist.h"
#include "wol/channelusers.h"
#include "wol/eventsinks.h"
#include "wol/gamestart.h"
#include "wol/quickmatchscreen.h"
#include "wol/wdt.h"
#include "wol/wdtfaction.h"

#include <cstdio>
#include <new>

int WOL::TourFaction = 0; // 0xB77F94
int WOL::TourTheater = 0; // 0xB77F98

namespace {

// NetShare's box (kind 0, the online pump's thunk as its service) with
// TXT_WDT_NET_ERR at wonline.cpp's `line`.
void Net_Error(int line)
{
	NetShare::Message_Box(WOL::Wonline_Text("TXT_WDT_NET_ERR", line), 0, &WOL::Service_Pump, false); // 0x84B420; 0x5E2CD0; 0x77D710
}

// The waiting dialog closed (AwaitedAnswers cleared) and the top dialog's
// field focused (inline at each way out).
void Close_Waiting()
{
	if (void * const waiting = UI::FindDialog(0xC4)) { // 0x775940
		WOL::AwaitedAnswers = 0; // 0xB77DC8
		UI::CloseDialog(waiting, 0); // 0x7757E0
	}
	if (void * const field = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x540)) { // 0x775B10; 0x7E14A8
		Platform::Set_Focus(field); // 0x7E13CC
	}
}

// The wait's answer reset (ResetEvent of the answer's handle).
// Modelling: an answer past the eighteen events (WAIT_FAILED, or 18)
// would read the word before or after the table; nothing is reset for it
// here.
void Reset_Answer(unsigned answer)
{
	if (answer < 18) {
		WOL::Reset_Event(WOL::Events[answer]); // 0x7E1178
	}
}

// An archive opened when its file exists (CCFileClass's Exists, slot
// +0x14 with false), else null.
MixFileClass * Open_Archive(char const * name)
{
	bool there = false;
	{
		CCFileClass file(name); // 0x4739F0
		there = file.Exists(false);
	} // ~Buffer 0x43AE50, ~BufferIOFileClass 0x431B80
	if (!there) {
		return nullptr;
	}
	return new (std::nothrow) MixFileClass(name, &MixFileClass::ArchiveKey); // 0x7C8E17 (0x28 bytes); 0x5B3C20; 0x886980
}

} // namespace

// gamemd 0x797800 WOL::Request_WDT_Cycle() (?)
bool WOL::Request_WDT_Cycle()
{
	// The executable first tests the address of a global (0xB76A2C), never
	// null: its other way (TXT_WDT_NET_ERR at line 0x5F73) is not reached.
	for (void * const event : Events) { // 0xB73684 .. 0xB736CC
		Reset_Event(event); // 0x7E1178
	}
	long const asked = NetUtil->RequestWDTState(WDTHost, WDTPort, 3); // 0xAC1170, slot +0x2C; 0xB73B34, 0xB76B0C
	Debug::Log("WDTHost is %s, port is %d\n", WDTHost, WDTPort); // 0x84CC90
	Debug::Log("Requesting current WDT cycle\n"); // 0x84CC70
	if (asked != 0) {
		Net_Error(0x5F83);
		return false;
	}
	{
		WideWstring const text(Wonline_Text("TXT_FETCHING_WDT", 0x5F87)); // 0x84CC5C; 0x7B66D0
		Show_Wait_Message(0x10, text, false); // 0x792BE0
	} // 0x7B6760
	for (;;) {
		int left = 30000;
		bool timedOut = false;
		unsigned result = Wait_Events(Events, 18, 100); // 0x7E113C
		while (result == 0x102) { // WAIT_TIMEOUT
			left -= 100;
			if (left <= 0) {
				timedOut = true;
				break;
			}
			Pump(); // 0x77F900
			result = Wait_Events(Events, 18, 100);
		}
		if (!timedOut) {
			Reset_Answer(result);
			if (result == EventAbort) {
				Close_Waiting();
				return false;
			}
			if (result == EventError) {
				Net_Error(0x5F9A);
				Close_Waiting();
				return false;
			}
			if (result == 11) {
				break;
			}
			if (result != 18) {
				continue;
			}
		}
		Net_Error(0x5FA0);
		Close_Waiting();
		return false;
	}

	long const previous = NetUtil->RequestWDTState(WDTHost, WDTPort, 5); // slot +0x2C
	Debug::Log("Requesting Previous Cycle\n"); // 0x84CC40
	if (previous != 0) {
		Close_Waiting();
		return false;
	}
	for (;;) {
		unsigned result = Wait_Events(Events, 18, 100);
		while (result == 0x102) {
			Pump();
			result = Wait_Events(Events, 18, 100);
		}
		Reset_Answer(result);
		if (result == EventAbort) {
			Close_Waiting();
			return false;
		}
		if (result == EventError) {
			Net_Error(0x5FBB);
			Close_Waiting();
			return false;
		}
		if (result == 11) {
			Close_Waiting();
			return true;
		}
	}
}

// gamemd 0x7AFAD0 WOL::Theater_Choice(int) (?)
int WOL::Theater_Choice(int faction)
{
	char name[0x80];
	std::snprintf(name, sizeof name, "TheaterChoice%sMenu", WDT_Side_Code(faction).PeekBuffer()); // 0x7AF2A0; 0x84D874; 0x7C8EF4
	GraphicMenu * menu = nullptr;
	{
		Wstring section(name);               // 0x7B4630
		Wstring const file("WDTChoiceMD.ini"); // 0x84D864
		menu = GraphicMenu::Load(file, section); // 0x4F1B80
	} // 0x7B46F0 twice
	if (menu == nullptr) {
		return 0;
	}
	int const choice = menu->Run(); // 0x4F2300
	delete menu; // slot 0 with 1
	switch (choice) {
	case 1:
		return 1;
	case 2:
		return 2;
	case 3:
		return 3;
	default:
		return 0;
	}
}

// gamemd 0x7AFB90 WOL::WDT_Screen(bool) (?)
bool WOL::WDT_Screen(bool resumed)
{
	if (Drawing::RenderWidth > 640) { // 0x8A00A4
		WideWstring const question(StringTable::LoadString("WOL:WDTResolutionQuery", nullptr, "D:\\ra2mdpost\\WorldDom.cpp",
			0x181)); // 0x84D8B4, 0x84D818; 0x734E60; 0x7B66D0
		if (NetShare::Message_Box(question.PeekBuffer(), 4, &Pump, true) != 6) { // 0x7B7100; 0x77F900; 0x5E2CD0
			return false;
		}
		if (!Game::Test_Display_Mode(640, 480)) { // 0x561180
			return false;
		}
		GameOptionsClass::Instance.ScreenWidth = 640;  // 0xA8EB84
		GameOptionsClass::Instance.ScreenHeight = 480; // 0xA8EB88
		GameOptionsClass::Instance.Save_Settings();    // 0x5FAD10
	} // 0x7B6760

	MixFileClass * const tour = Open_Archive("WDT.MIX");     // 0x84B63C
	MixFileClass * const voices = Open_Archive("WDTVOX.MIX"); // 0x84D8A8
	MixFileClass * const local = Open_Archive("Local.MIX");  // 0x84D89C
	if (tour == nullptr || local == nullptr) {
		delete tour; // slot 0 with 1, when not null
		delete local;
		delete voices;
		return false;
	}

	SessionClass & session = SessionClass::Instance;
	int step = resumed ? 4 : 1;
	while (step != 0 && step != 6) {
		switch (step) {
		case 1: {
			Draw_Dialog_Frame(nullptr, true); // 0x52FEC0
			int faction = 0;
			{
				WorldDominationTour::FactionSelectDialogControl control; // 0x7B0490
				UI::RunDialog(reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0x125)),
					&WorldDominationTour::Faction_Select_Proc, &control); // 0x6241F0; 0x7AF6C0
				faction = control.unknown_0C; // +0x0C
			} // 0x7AF500
			TourFaction = faction; // 0xB77F94
			step = faction != 0 ? 4 : 0;
			break;
		}

		case 2: { // not reached: no step leads here
			char name[0x80];
			// The format has no conversion the C runtime takes ("%02." then
			// 'V'): its sprintf drops the "%02." and writes the V, so the
			// name is "WDTTheaterVQA" and TourFaction is not read.
			std::snprintf(name, sizeof name, "WDTTheaterVQA"); // 0x84D888 "WDTTheater%02.VQA"; 0x7C8EF4
			bool there = false;
			{
				CCFileClass file(name); // 0x4739F0
				there = file.Exists(false); // slot +0x14
			}
			if (there) {
				Game::PlayMovie(name, -1, 0, 1, 0, 0); // 0x5BED40
			}
			step = 3;
			break;
		}

		case 3: { // not reached: only step 2 leads here
			int const theater = Theater_Choice(TourFaction); // 0x7AFAD0
			TourTheater = theater; // 0xB77F98
			step = theater != 0 ? 4 : 1;
			break;
		}

		case 4: {
			if (!Request_WDT_Cycle()) { // 0x797800
				step = 0;
				break;
			}
			rc_ptr<WorldDominationTour::Campaign> current(CurrentCampaign); // 0x65D430; vtable 0x7F6F24; 0x65D480 of 0xB77F6C
			auto * const campaign = static_cast<WorldDominationTour::Campaign *>(current.Pointer);
			if (campaign == nullptr) {
				// The archives are left open on this way out (as the
				// executable).
				return false;
			}
			campaign->Set_Player_Faction(TourFaction); // 0x765410
			if (campaign->Is_Out_Of_Date()) { // 0x764FA0
				rc_ptr<WorldDominationTour::Campaign> previous(PreviousCampaign); // 0xB77F7C
				auto * const before = static_cast<WorldDominationTour::Campaign *>(previous.Pointer);
				if (before != nullptr && !before->Is_Out_Of_Date()) {
					WorldDominationTour::Selection::Review(previous, TourTheater); // 0x76ECD0
				}
			} // 0x65D460
			session.idxSide = TourFaction == 3 ? 1 : 0; // 0xA8B3AC
			if (WorldDominationTour::Selection::Choose(current, TourTheater)) { // 0x76ED10
				GameMaxPlayers = 0; // 0xB77DC4
				MapSeedClass::Instance.Apply_Ladder_Rules(); // 0x597430
				step = 5;
			} else {
				step = 1;
			}
			break;
		} // 0x65D460

		case 5:
			step = Quick_Match_Screen() == 1 ? 6 : 4; // 0x79FC40
			break;

		default:
			break;
		}
	}

	delete tour;  // slot 0 with 1
	delete local;
	delete voices;
	return step == 6;
}
