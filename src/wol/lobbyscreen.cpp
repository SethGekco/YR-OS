// The chat lobby screen's tables (wol/lobbyscreen.h), wave 24w (WOL pass,
// fork L1).

#include "wol/lobbyscreen.h"

#include "game/globals.h"
#include "game/initialvalues.h"
#include "lobby/lobby.h"
#include "platform/postmessage.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/wstring.h"
#include "session/netsharechat.h"
#include "session/netsharesetup.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stricmp.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "wol/channellist.h"
#include "wol/channelusers.h"
#include "wol/dictionaries.h"
#include "wol/eventsinks.h"
#include "wol/flowcommon.h"
#include "wol/flowinit.h"
#include "wol/gamestart.h"
#include "wol/ladders.h"
#include "wol/login.h"
#include "wol/sinkjoin.h"

#include <cstdint>
#include <cstring>
#include <ctime>
#include <initializer_list>
#include <new>

// gamemd 0x77C5E0 WOL::BattlesB73BD8 initializer (?)
// gamemd 0x77C600 WOL::BattlesB73BD8 exit routine (?)
WOL::GlobalList<Wstring> WOL::BattlesB73BD8; // 0xB73BD8
// gamemd 0x77C640 WOL::BattlesB736F8 initializer (?)
// gamemd 0x77C660 WOL::BattlesB736F8 exit routine (?)
WOL::GlobalList<Wstring> WOL::BattlesB736F8; // 0xB736F8
// gamemd 0x77C6A0 WOL::BattlesB76B00 initializer (?)
// gamemd 0x77C6C0 WOL::BattlesB76B00 exit routine (?)
WOL::GlobalList<Wstring> WOL::BattlesB76B00; // 0xB76B00
// gamemd 0x77C700 WOL::BattlesB76510 initializer (?)
// gamemd 0x77C720 WOL::BattlesB76510 exit routine (?)
WOL::GlobalList<Wstring> WOL::BattlesB76510; // 0xB76510
// gamemd 0x77C760 WOL::BattlesB73AE8 initializer (?)
// gamemd 0x77C780 WOL::BattlesB73AE8 exit routine (?)
WOL::GlobalList<Wstring> WOL::BattlesB73AE8; // 0xB73AE8
// gamemd 0x77C7C0 WOL::BattlesB77820 initializer (?)
// gamemd 0x77C7E0 WOL::BattlesB77820 exit routine (?)
WOL::GlobalList<Wstring> WOL::BattlesB77820; // 0xB77820
// gamemd 0x77C820 WOL::BattlesB73708 initializer (?)
// gamemd 0x77C840 WOL::BattlesB73708 exit routine (?)
WOL::GlobalList<Wstring> WOL::BattlesB73708; // 0xB73708
// gamemd 0x77C880 WOL::BattlesB76188 initializer (?)
// gamemd 0x77C8A0 WOL::BattlesB76188 exit routine (?)
WOL::GlobalList<Wstring> WOL::BattlesB76188; // 0xB76188

bool WOL::BattlesFilled = false; // 0xB77E10

// gamemd 0x797C20 WOL::Fill_Battle_Lists() (?)
void WOL::Fill_Battle_Lists()
{
	if (BattlesFilled) { // 0xB77E10
		return;
	}
	// The executable's function-local statics (0xB76914 to 0xB76950, made
	// with 0x7B4620 under bit 0 of 0xB76954). Their exit routine destroys
	// the sixteen from the last (~Wstring 0x7B46F0), as C++ destroys the
	// array.
	// gamemd 0x798120 WOL::Fill_Battle_Lists names exit routine (?)
	static Wstring names[16];
	names[0].Set("01-W024.V01");  // 0x7B5A40; 0x84CD60
	names[1].Set("01-W026.V01");  // 0x84CD54
	names[2].Set("01-W028.V01");  // 0x84CD48
	names[3].Set("01-W018.V01");  // 0x84CD3C
	names[4].Set("01-W020.V01");  // 0x84CD30
	names[5].Set("01-W022.V01");  // 0x84CD24
	names[6].Set("00-W022.V00");  // 0x84CD18
	names[7].Set("00-W024.V00");  // 0x84CD0C
	names[8].Set("00-W026.V00");  // 0x84CD00
	names[9].Set("00-W017.V00");  // 0x84CCF4
	names[10].Set("00-W018.V00"); // 0x84CCE8
	names[11].Set("00-W020.V00"); // 0x84CCDC
	names[12].Set("01-W032.V01"); // 0x84CCD0
	names[13].Set("01-W030.V01"); // 0x84CCC4
	names[14].Set("00-W031.V00"); // 0x84CCB8
	names[15].Set("00-W029.V00"); // 0x84CCAC
	// Each emptied inline: every name destroyed (Destroy_Name 0x7AD330
	// with 0), Count 0.
	BattlesB73BD8.Clear();
	BattlesB736F8.Clear();
	BattlesB76B00.Clear();
	BattlesB76510.Clear();
	BattlesB73AE8.Clear();
	BattlesB77820.Clear();
	BattlesB73708.Clear();
	BattlesB76188.Clear();
	BattlesB73BD8.Insert(names[0], 0); // 0x7AE5D0
	BattlesB73BD8.Insert(names[1], 0);
	BattlesB73BD8.Insert(names[2], 0);
	BattlesB76B00.Insert(names[3], 0);
	BattlesB76B00.Insert(names[4], 0);
	BattlesB76B00.Insert(names[5], 0);
	BattlesB736F8.Insert(names[6], 0);
	BattlesB736F8.Insert(names[7], 0);
	BattlesB736F8.Insert(names[8], 0);
	BattlesB76510.Insert(names[9], 0);
	BattlesB76510.Insert(names[10], 0);
	BattlesB76510.Insert(names[11], 0);
	BattlesB73AE8.Insert(names[12], 0);
	BattlesB73708.Insert(names[13], 0); // inline (0x7AF000 to grow, 0x7CA090, 0x7B4690)
	BattlesB77820.Insert(names[14], 0); // inline
	BattlesB76188.Insert(names[15], 0); // inline
	BattlesFilled = true;
}

// The executable's out-of-line empty of the battle lists (no caller):
// each list's names destroyed (~Wstring 0x7B46F0) and its Count 0, in
// the order below, then BattlesFilled cleared.
// gamemd 0x798140 WOL::Clear_Battle_Lists() (?)
void WOL::Clear_Battle_Lists()
{
	for (List<Wstring> * const list : {&BattlesB73BD8, &BattlesB736F8, &BattlesB76B00, &BattlesB76510, &BattlesB73AE8,
			 &BattlesB77820, &BattlesB73708, &BattlesB76188}) {
		for (int i = 0; i < list->Count; ++i) { // read each pass
			list->Items[i].~Wstring();
		}
		list->Count = 0;
	}
	BattlesFilled = false; // 0xB77E10
}

// gamemd 0x7982A0 WOL::Free_Name_List(int, int, Wstring *) (?)
void WOL::Free_Name_List(int count, int capacity, Wstring * items)
{
	(void)capacity; // the list's middle word, not read
	for (int i = 0; i < count; ++i) {
		items[i].~Wstring(); // 0x7B46F0
	}
	::operator delete(static_cast<void *>(items)); // 0x7C8B3D
}

namespace {

char const WonlineFile[] = "D:\\ra2mdpost\\wonline.cpp"; // 0x84A430

WideChar const * Wonline(char const * label, int line)
{
	return StringTable::LoadString(label, nullptr, WonlineFile, line); // 0x734E60
}

char const * Dialog(unsigned id)
{
	return reinterpret_cast<char const *>(static_cast<std::uintptr_t>(id));
}

// The colour of the chat output's lines (the word at 0x7EEF28).
int const ChatColor = -1;

void Reset_All_Events()
{
	for (void * const event : WOL::Events) { // 0xB73684 to 0xB736CC
		WOL::Reset_Event(event); // 0x7E1178
	}
}

// The waiting dialog (0xC4) closed with every awaited answer dropped and
// the top dialog's input field (0x540) focused when it has one (inline in
// the executable at each way out).
void Close_Waiting()
{
	if (void * const waiting = UI::FindDialog(0xC4)) { // 0x775940
		WOL::AwaitedAnswers = 0;     // 0xB77DC8
		UI::CloseDialog(waiting, 0); // 0x7757E0
	}
	void * const field = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x540); // 0x775B10; 0x7E14A8
	if (field != nullptr) {
		Platform::Set_Focus(field); // 0x7E13CC
	}
}

// `text` on the waiting dialog's status line (0x5B2, message 0x4B2) when
// that dialog is up.
void Show_Status(WideChar const * text)
{
	if (void * const waiting = UI::FindDialog(0xC4)) {
		Platform::Send_Dialog_Item_Message(waiting, 0x5B2, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text)); // 0x7E1490
	}
}

// Modelling: the executable hands a copy of `list` by value to
// Free_Name_List (0x7982A0), which only releases it (the copy made with
// List<Wstring>::Get or the same test inline, appended with Insert):
// nothing is left of it.
void Pass_Copy(WOL::List<Wstring> const & list)
{
	WOL::List<Wstring> copy;
	Wstring name; // 0x7B4620
	for (int i = 0; i < list.Count; ++i) {
		list.Get(&name, i);           // 0x7ACE30
		copy.Insert(name, copy.Count); // 0x7AE5D0
	}
	WOL::Free_Name_List(copy.Count, copy.Capacity, copy.Items);
} // 0x7B46F0

// WaitForMultipleObjects on the eighteen events, `milliseconds` at a time
// with the pump between, as long as it takes; the event answered is
// reset. Modelling: an answer past the events (WAIT_FAILED) resets the
// word the executable reads around the array, never one of the events
// (null here: nothing).
unsigned Wait_For_Event(unsigned milliseconds, void * dialog, bool lobby)
{
	unsigned result = WOL::Wait_Events(WOL::Events, 18, milliseconds); // 0x7E113C
	while (result == 0x102) {
		WOL::Pump(); // 0x77F900
		if (lobby && WOL::JoinLobbyNow != 0) { // 0xB77DD8: another lobby asked for
			for (int const id : {0x53D, 0x6EE, 0x62D, 0x62B, 0x689, 0x688, 0x7A3, 0x7A6, 0x61F, 0x5C2, 0x686}) {
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, id), 0); // 0x7E14A8; 0x7E14A0
			}
			if (WOL::Join_Best_Lobby(false) == -1) { // 0x788A30 (CL zeroed)
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x686), 1);
				Platform::Set_Event(WOL::Events[WOL::EventError]); // 0x7E1234; 0xB73698
			} else {
				Platform::Post_Message(dialog, 0x593, 0, 0); // 0x7E14AC
			}
			WOL::JoinLobbyNow = 0;
		}
		result = WOL::Wait_Events(WOL::Events, 18, milliseconds);
	}
	WOL::Reset_Event(result < 18 ? WOL::Events[result] : nullptr); // 0x7E1178
	return result;
}

} // namespace

// gamemd 0x787770 WOL::Chat_Lobby_Screen(HWND, bool) (?)
int WOL::Chat_Lobby_Screen(void * dialog, bool resumed)
{
	int answer = 0; // [esp+0x14]
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	// Back from a tour game (game kind 3 at mode 4): the battle list of the
	// player's side, by whether the surviving line of the score table is
	// the player's, handed on (and released).
	if (ChatMuted && session.GameMode == 4 && session.unknown_0C == 3 && session.ScoreSurvivor != -1
		&& session.ScoreSurvivor < 8) { // 0xB77DC1; 0xA8B244; 0xA8D584
		Wstring survivor;
		survivor.FromWide(WideWstring(session.Scores[session.ScoreSurvivor].Name)); // 0xA8D1FC, 0x70 a line; 0x7B66D0, 0x7B7F90
		bool const won = Game_strnicmp(static_cast<Wstring const &>(survivor).PeekBuffer(), session.Handle, 0x14) == 0; // 0x7B5400; 0x7CD680; +0x148
		if (won) {
			if (session.idxSide == 0) { // 0xA8B3AC
				Pass_Copy(BattlesB736F8);
			} else if (session.idxSide == 1) {
				Pass_Copy(BattlesB73BD8);
			}
		} else if (session.idxSide == 0) {
			Pass_Copy(BattlesB76510);
		}
	}
	ChatMuted = false;
	GamePhase = 0; // 0xB77E28
	if (session.GameMode == 4 && session.unknown_0C == 3) {
		Chat->RequestSetTeam(session.idxSide); // 0xAC116C +0xB4
		if (!BattlesFilled) { // 0xB77E10
			Fill_Battle_Lists(); // 0x797C20
		}
	}
	NetShare::Init_Network(); // 0x52F3F0
	if (PumpHeld) { // 0xB77DC2: not logged in
		int const logged = Log_In(); // 0x787010
		if (logged != 1) {
			return logged;
		}
	}
	Reset_All_Events();
	if (dialog == nullptr) {
		Draw_Dialog_Frame(nullptr, true);         // 0x52FEC0
		OwnerDraw::LoadCustomMatchLobbyArt();     // 0x72CD60
		dialog = UI::BeginDialog(Dialog(0x113), &Lobby_Proc, 0); // 0x622650; 0x78AC10
		Wstring & motd = InitialValues::g_b73ae0; // 0xB73AE0: the message of the day
		if (motd.Length() > 0) {                  // 0x7B54B0
			// The executable's null test of the block has nothing to catch
			// here (operator new throws).
			auto * const copy = static_cast<char *>(::operator new(motd.Length() + 1)); // 0x7C8E17
			std::strcpy(copy, static_cast<Wstring const &>(motd).PeekBuffer()); // 0x7B5400
			for (char * line = std::strtok(copy, "\n"); line != nullptr; line = std::strtok(nullptr, "\n")) { // 0x7C9CC2; 0x83F328
				Wstring const narrow(line); // 0x7B4630
				WideWstring wide;
				wide.FromNarrow(narrow);    // 0x7B7ED0
				// Quirk kept: the line is the format.
				NetShare::Print_To_Chat_Output(ChatColor, wide.PeekBuffer()); // 0x5E2700; 0x7B7100
			}
			NetShare::Print_To_Chat_Output(ChatColor, u"\n"); // 0x830174
			motd.ReleaseBuffer();     // 0x7B5340
			::operator delete(copy);  // 0x7C8B3D
		}
		Show_Wait_Message(0x10, WideWstring(Wonline("GUI:LoginComplete", 0x2894)), false); // 0x84B5F4; 0x792BE0
	}
	++SquadRequests;       // 0xB77DDC
	ResetWordB77DE0 = 1;   // 0xB77DE0
	Chat->RequestSquadInfo(0); // +0xB0
	Buddies.Clear();          // 0xB73AA8 (inline)
	BuddyFinds.Clear();       // 0xB76980 (inline)
	Clear_Table(BuddyStates);   // 0x7ACE60; 0xB76990
	Clear_Table(BuddyChannels); // 0x7ACF70; 0xB76608
	Chat->RequestBuddyList();   // +0xDC
	if (session.unknown_0C != 3 && session.unknown_0C != 1 && session.unknown_0C != 2) {
		Find_Next_Buddy(); // 0x79CE70
	}
	Queue_Buddy_Ladders(); // 0x79D2F0
	ResetWord84A1BC = 0x29; // 0x84A1BC
	Show_Status(Wonline("TXT_REQ_CHANLIST", 0x28A8)); // 0x84A5D0
	bool leave = false;
	// Request_Channel_List(0, false, true), inline in the executable.
	if (Request_Channel_List(0, false, true)) { // 0x77F320's body
		Show_Status(Wonline("TXT_JOINLOB", 0x28AF)); // 0x84B5E8
		// The executable leaves CL as this flag for Join_Best_Lobby, which
		// passes it on to Choose_Best_Lobby (`full`).
		bool const full = (unknown_84A210 & 0xFF) != 0 && !resumed; // 0x84A210, its low byte
		int const place = Join_Best_Lobby(full); // 0x788A30
		// Modelling: the executable writes the word's low byte.
		unknown_84A210 = (unknown_84A210 & ~0xFF) | 1;
		if (place != -1) {
			unsigned result = Wait_For_Event(100, dialog, false);
			if (result == EventAbort || result == EventError) {
				leave = true;
			} else {
				JoinLobbyNow = 0; // 0xB77DD8
				Platform::Post_Message(dialog, 0x593, 0, 0);
				Close_Waiting();
				Platform::Set_Focus(Game::hWnd); // 0xB73550
				Platform::Show_Window(dialog, 1); // 0x7E1498: SW_SHOWNORMAL
				Platform::Set_Focus(dialog);
				Platform::Set_Focus(Platform::Get_Dialog_Item(dialog, 0x540));
				ResetWordB77DBC = 0; // 0xB77DBC
				ResetWordB77DB8 = static_cast<int>(std::time(nullptr)); // 0xB77DB8; 0x7CA67F, a 32-bit time_t
				for (;;) {
					result = Wait_For_Event(20, dialog, true);
					if (result == EventAbort || result == EventError) {
						break;
					}
					if (result == 6 || result == 15) { // the lobby left; 15: the screen ended for good
						if (result == 15) {
							answer = 2;
						}
						ErrorText[0] = 0; // 0xB77AD0
						leave = true;
						break;
					}
					if (result == 7) { // a game started
						Chat->RequestChannelLeave(); // +0x24
						answer = 1;
						GameStartSent = false; // 0xB77DEC
						ErrorText[0] = 0;
						break;
					}
				}
			}
		}
	}
	if (leave) {
		UI::CloseDialog(dialog, 0); // 0x7757E0
		Pump();
		dialog = nullptr;
		if (Chat != nullptr) {
			Chat->RequestChannelLeave();
		}
	}
	Close_Waiting();
	NetShare::Message_Box(ErrorText, 0, &Service_Pump, false); // 0x5E2CD0; 0x77D710
	if (dialog != nullptr) {
		UI::CloseDialog(dialog, 0);
	}
	while (UI::CloseDialog(nullptr, 0)) { // every dialog left closed, the top first
	}
	OwnerDraw::UnloadCustomMatchLobbyArt(); // 0x72CDB0
	if (answer == 1) {
		ChatMuted = true;
	}
	if (session.GameMode == 4 && session.unknown_0C == 3) {
		Clear_Table(Teams); // 0xB76680; Clear_Table's body inline (KeepSize looked at once: nothing changes it)
	}
	return answer;
}

// WOL::Lobby_Proc (0x78AC10) is defined in wol/lobbyproc.cpp.
