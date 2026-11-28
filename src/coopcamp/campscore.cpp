// The co-operative campaign's score screens (wave 19a, network pass): the
// constructors, destructors and time formats of CampScor.cpp, and the two
// screens themselves (slot 1).
#include "coopcamp/campscore.h"

#include "coopcamp/coopcampdialog.h"
#include "game/globals.h"
#include "ipx/ipxmanagerclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "pending/seams_net.h"
#include "session/netsharechat.h"
#include "session/netsharequery.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/qsort.h"
#include "scenario/scenarioclass.h"
#include "session/framecrc.h"
#include "session/globalpackettype.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
#include "ui/inputmanagerclass.h"
#include "ui/netshare.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"

#include <cstdarg>
#include <cstring>

int CampaignScoreClass::unknown_89E050 = 0;     // 0x89E050
int CampaignScoreClass::unknown_81B1E8 = -1;    // 0x81B1E8 (-1 in the executable's data)
CampaignScoreType * CampaignScoreClass::Lines[8] = {}; // 0x89DF80
int CampaignScoreClass::ListCount = 0;          // 0x89E054
WideChar CampaignScoreClass::Text[32] = {};     // 0x89E060
int CampaignScoreClass::unknown_89E058 = 0;     // 0x89E058
bool CampaignScoreClass::unknown_89E05C = false; // 0x89E05C
bool CampaignScoreClass::unknown_89E05D = false; // 0x89E05D
bool CampaignScoreClass::unknown_89E04C = false; // 0x89E04C
int CampaignEndScoreClass::unknown_89E008 = 0;  // 0x89E008
int CampaignEndScoreClass::ListCount = 0;       // 0x89E020
int CampaignEndScoreClass::unknown_89DFD4 = 0;  // 0x89DFD4
int CampaignEndScoreClass::unknown_89DFC0 = 0;  // 0x89DFC0
CampaignScoreType * CampaignEndScoreClass::Lines[8] = {}; // 0x89DFE0
WideChar CampaignEndScoreClass::Text[34] = {};  // 0x89E0A4

namespace {

// The file name the string table lookups pass (0x81B304).
char const CampScorSource[] = "D:\\ra2mdpost\\CampScor.cpp";

// swprintf (0x7CA564) into the caller's buffer; unbounded there, 64
// characters with the terminator here.
void Format(WideChar * out, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, 64, format, args);
	va_end(args);
}

// The two formatters' shared body: hours, minutes and seconds (signed
// divisions), at most 99:59:59.
void Format_Hours(WideChar * buffer, int seconds, int line)
{
	if (buffer == nullptr) {
		return;
	}
	if (seconds / 3600 > 99) {
		seconds = 359999; // 0x57E3F
	}
	int const hours = seconds / 3600;
	int const rest = seconds - hours * 3600;
	int const minutes = rest / 60;
	WideChar const * const format = StringTable::LoadString("TXT_TIME_FORMAT_HOURS", nullptr, CampScorSource, line); // 0x81B2EC
	Format(buffer, format, hours, minutes, rest - minutes * 60);
}

// The score lines' order (0x46DC90, qsort's callback; not in the ledger):
// by their first score word (+0x60), the larger first; 0 when equal.
int Compare_Score_Lines(void const * left, void const * right)
{
	int const a = (*static_cast<CampaignScoreType * const *>(left))->Score[0];
	int const b = (*static_cast<CampaignScoreType * const *>(right))->Score[0];
	if (a == b) {
		return 0;
	}
	return a <= b ? 1 : -1;
}

// The dialog template `id` as UI::BeginDialog takes it (an integer
// resource name).
char const * Template(int id)
{
	return reinterpret_cast<char const *>(static_cast<std::uintptr_t>(id));
}

// wcscpy (0x7CA489) into `out` of `room` characters: unbounded there, at
// most `room` less one characters and the terminator here. A null text
// (read in the original) gives an empty one.
void Copy_Text(WideChar * out, WideChar const * text, int room)
{
	int i = 0;
	for (; text != nullptr && i < room - 1 && text[i] != 0; ++i) {
		out[i] = text[i];
	}
	out[i] = 0;
}

// The line `count` blocks of `list` copied into `lines` (the executable
// copies them all; `room` here) and the count kept.
int Copy_Lines(CampaignScoreType ** lines, int room, DynamicVectorClass<CampaignScoreType *> const & list, int count)
{
	int const copied = count < room ? count : room;
	for (int i = 0; i < copied; ++i) {
		lines[i] = list.Items[i];
	}
	return copied;
}

// The first control of each score line (the table at 0x81B200, six words
// a line; only the first is read here, 0 past the second line).
int const ScoreLineControls[8] = {0x70A, 0x70B, 0, 0, 0, 0, 0, 0};

// Whether every player row has accepted (0x46D460, not in the ledger; in
// line here).
bool All_Accepted()
{
	for (bool const accepted : CoopCampaignDialog::Accepted) { // 0x89E000
		if (!accepted) {
			return false;
		}
	}
	return true;
}

// The player rows' accept marks cleared (0x46D430, not in the ledger; in
// line here): the rows whose node is a player's.
void Clear_Player_Accepts()
{
	SessionClass const & session = SessionClass::Instance;
	for (int row = 0; row < 8; ++row) {
		if (NetShare::IsPlayerNode(session.PlayerRowNodes[row])) { // 0x5E93F0; 0xA8DA90
			CoopCampaignDialog::Accepted[row] = false;
		}
	}
}

// A packet of `command` from this computer: 0x1C7 bytes zeroed, the
// command, and the first node's name (NodeNameType::Array's, read
// unchecked; narrowed by WideToCharRing 0x7350C0, then strcpy in line,
// unbounded: a name of more than 42 characters runs on into the packet's
// next fields, inside its 0x1C7 bytes). The executable builds it in line
// at each send of CampaignScoreClass::Show (0x46FC00).
GlobalPacketType Packet_Of(int command)
{
	GlobalPacketType packet{};
	packet.Command = command;
	if constexpr (Fixes::Enabled) {
		// FIX CoopScorePacketName: the executable reads the first node of
		// NodeNameType::Array unchecked (past an empty list) and strcpy's
		// its narrowed name unbounded into the packet (in line in
		// 0x46FC00); this leaves the name empty without a node and copies
		// at most 42 characters and the terminator.
		if (NodeNameType::Array.Count > 0) { // 0xA8DA84
			char const * const name = WideToCharRing(NodeNameType::Array.Items[0]->Name); // 0xA8DA78
			int i = 0;
			for (; name != nullptr && i < static_cast<int>(sizeof(packet.Name)) - 1 && name[i] != 0; ++i) {
				packet.Name[i] = name[i];
			}
			packet.Name[i] = 0;
		}
		return packet;
	}
	char const * const name = WideToCharRing(NodeNameType::Array.Items[0]->Name); // 0xA8DA78, unchecked
	std::strcpy(reinterpret_cast<char *>(&packet) + 4, name); // +0x04, unbounded within the packet
	return packet;
}

// `packet`'s first 0x2F bytes to every node but the first, acknowledged
// (IPXManagerClass::Send_Named_Message 0x541260 by the node's name, its
// first field), the manager serviced after each (0x541820); the count read
// each time.
void Send_To_Others(GlobalPacketType & packet)
{
	IPXManagerClass & ipx = IPXManagerClass::Instance; // 0xA8E9C0
	for (int i = 1; i < NodeNameType::Array.Count; ++i) {
		ipx.Send_Named_Message(&packet, 0x2F, 1, NodeNameType::Array.Items[i]->Name);
		ipx.Service();
	}
}

void Send_Command(int command)
{
	GlobalPacketType packet = Packet_Of(command);
	Send_To_Others(packet);
}

// The rows of the setup dialog `dialog` shown again: the names, sides and
// colours, each row's start position (GDlgSupp column C, RowStart), the
// accept pictures and the accept button.
void Refresh_Rows(void * dialog)
{
	CoopCampaignDialog::FillNameCombos(dialog); // 0x46F600
	CoopCampaignDialog::SelectSides(dialog);    // 0x46F6D0
	CoopCampaignDialog::SelectColors(dialog);   // 0x46F8F0
	for (int row = 0; row < 8; ++row) {
		int const id = GDlgSupp::ControlCId(row);                                // 0x4E4E60
		GDlgSupp::SelectStart(dialog, id, CoopCampaignDialog::RowStart(row));   // 0x4E5480; 0x46F880
	}
	CoopCampaignDialog::ShowAcceptPictures(dialog); // 0x46FA20
	CoopCampaignDialog::Enable_Accept(dialog);      // 0x46FB50
}

// The score line whose name (narrowed) is the packet's sender's: the
// first, -1 for none. The lines are the session's (ScoreCount, read each
// time, unbounded: the executable keeps 8 lines and reads past them for a
// larger count). In line in CampaignScoreClass::Show (0x46FC00).
int Find_Score_Line(GlobalPacketType const & packet)
{
	SessionClass const & session = SessionClass::Instance;
	for (int i = 0; i < session.ScoreCount; ++i) { // 0xA8D580
		if constexpr (Fixes::Enabled) {
			// FIX CoopScoreLineBound: the executable reads the score lines
			// up to ScoreCount (past the 8 kept at 0x89DF80 for a larger
			// count) and compares a null line's name (a fault); this stops
			// at 8 and passes a null name over.
			if (i >= 8) {
				break;
			}
			char const * const name = WideToCharRing(CampaignScoreClass::Lines[i]->Name); // 0x89DF80
			if (name != nullptr && std::strcmp(packet.Name, name) == 0) {
				return i;
			}
			continue;
		}
		char const * const name = WideToCharRing(CampaignScoreClass::Lines[i]->Name); // 0x89DF80, unchecked
		if (std::strcmp(packet.Name, name) == 0) { // in line
			return i;
		}
	}
	return -1;
}

// The player row whose node's name (narrowed) is the packet's sender's:
// the first, -1 for none. An empty row's name is read through null (its
// Name is the node's first field), as in the executable. In line in
// CampaignScoreClass::Show (0x46FC00).
int Find_Row(GlobalPacketType const & packet)
{
	SessionClass const & session = SessionClass::Instance;
	for (int row = 0; row < 8; ++row) {
		NodeNameType const * const node = session.PlayerRowNodes[row]; // 0xA8DA90
		if constexpr (Fixes::Enabled) {
			// FIX CoopScoreRowNullNode: the executable narrows an empty
			// row's name through null and compares it (a fault); this
			// passes an empty row over.
			char const * const name = node != nullptr ? WideToCharRing(node->Name) : nullptr;
			if (name != nullptr && std::strcmp(packet.Name, name) == 0) {
				return row;
			}
			continue;
		}
		char const * const name = WideToCharRing(node->Name); // unchecked
		if (std::strcmp(packet.Name, name) == 0) { // in line
			return row;
		}
	}
	return -1;
}

// Score line `line`'s first control told the text of `label` (its
// string table line `number`): message 0x4B2 (WM_USER + 0xB2), the text
// as lParam.
void Tell_Line(void * dialog, int line, char const * label, int number)
{
	WideChar const * const text = StringTable::LoadString(label, nullptr, CampScorSource, number); // 0x734E60
	void * const control = Platform::Get_Dialog_Item(dialog, ScoreLineControls[line]); // 0x7E14A8
	Platform::Send_Message(control, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text));  // 0x7E14A4
}

// The host's start of the next mission: 0x34 to the others, the game
// mode's slot 26 (+0x68, its answer unused; called through unchecked),
// the random assignments made, one more player gone on and the options
// sent. In line in CampaignScoreClass::Show (0x46FC00).
void Start_Next_Mission()
{
	SessionClass & session = SessionClass::Instance;
	Send_Command(0x34);
	if constexpr (Fixes::Enabled) {
		// FIX CoopScoreNullMode: the executable calls the game mode's slot
		// 26 through a null MPGameMode (a fault); this passes it over.
		if (session.MPGameMode != nullptr) { // 0xA8B23C
			session.MPGameMode->vt_entry_68();
		}
	} else {
		session.MPGameMode->vt_entry_68(); // 0xA8B23C, unchecked
	}
	session.Process_Random_Assignments(); // 0x69B8C0
	++CampaignScoreClass::unknown_89E058;
	CoopCampaignDialog::Send_Options(); // 0x46D4A0
}

} // namespace

// gamemd 0x46D330 CampaignScoreClass::CampaignScoreClass() (?)
CampaignScoreClass::CampaignScoreClass()
{
	unknown_4 = 0;          // +0x04
	unknown_89E050 = 0;
	unknown_81B1E8 = -1;
}

// gamemd 0x471500 CampaignScoreClass::~CampaignScoreClass() (?)
CampaignScoreClass::~CampaignScoreClass()
{
}

// gamemd 0x46D360 CampaignScoreClass::Format_Time(wchar_t *, int) (?)
void CampaignScoreClass::Format_Time(WideChar * buffer, int seconds)
{
	Format_Hours(buffer, seconds, 0xA9);
}

// gamemd 0x470C00 CampaignEndScoreClass::CampaignEndScoreClass() (?)
CampaignEndScoreClass::CampaignEndScoreClass()
{
	unknown_89E008 = -1;
	ListCount = 0;
	unknown_89DFD4 = 0;
}

// gamemd 0x471520 CampaignEndScoreClass::~CampaignEndScoreClass() (?)
CampaignEndScoreClass::~CampaignEndScoreClass()
{
}

// gamemd 0x470C90 CampaignEndScoreClass::Format_Time(wchar_t *, int) (?)
void CampaignEndScoreClass::Format_Time(WideChar * buffer, int seconds)
{
	Format_Hours(buffer, seconds, 0x6EA);
}

// gamemd 0x46FC00 CampaignScoreClass::Show(DynamicVectorClass<CampaignScoreType *>, int, bool, int, wchar_t const *) (?)
//
// The mission's score and the next mission's setup (the dialog 0xBC6 with
// the setup's player rows; CoopCampaignDialog's helpers). The arguments
// are kept, every row's accept mark cleared, the list's blocks copied
// into Lines, the session's score table made (Fill_Score_Table) and Lines
// set to its lines sorted by score. The score art is loaded for the
// player's side, the dialog frame drawn, an Internet game's routing to
// the global channel turned off, and the dialog opened (the answer word
// in its DWL_USER, the dialog given the focus). Then, while the word is 0
// or 1 (the dialog procedure sets 1 when the accept button is pressed and
// another value to close):
//  - the message pump;
//  - with the word 1: this player's row marked as accepted when
//    unknown_89E05C is set (in a LAN or Internet game the host's options
//    sent first when the eighth argument is set, then 0x26 to the others;
//    the rows shown again) or unmarked (0x25 to the others in those
//    games); the host (NetShare::IsHandleNetworkName) with every row
//    accepted starts the next mission (Start_Next_Mission) when the eighth
//    argument is set, else the screen ends (unknown_89E04C false), as it
//    does when the argument is not set; the word back to 0;
//  - the global channel serviced and one packet taken from it (none, one
//    of another product than 0xAA04, or one the network dialogs' query
//    answer takes: the round ends); by its command:
//      0x26 (ready): its sender's score line says TXT_READY, its row is
//        accepted, the rows shown again; the host with every row
//        accepted starts the next mission when the argument is set;
//      0x25 (waiting): TXT_WAITING, its row not accepted;
//      0x24 (left): TXT_ABORTED, its row not accepted and given the open
//        slot, its node removed and freed, the rows shown again, the
//        accept button disabled and 0x5C0 enabled, GUI:PlayerLeftCoop
//        with its name printed to the chat output;
//      0x23: one more player gone on; all of the score lines: the
//        outcome true, 0x31 to the others and the screen ends;
//      0x34: the host started (noted);
//      0x31: the outcome true and the screen ends;
//      0x0C: a chat line printed ("[%s] %s" with its sender's name and
//        text, in its colour) when its name check value is this game's
//        (Game::Name_CRC of Game::NetworkText);
//      0x32: the host's options taken (Decode_Options): this row enabled
//        again, unknown_89E05C cleared, the players' accept marks
//        cleared, the rows shown again; then, once the host started,
//        0x5C0 disabled and 0x23 to the others;
//      0x33: a player's options taken (Decode_Player_Options): the
//        options sent, this row enabled, unknown_89E05C cleared, the
//        players' marks cleared, the rows shown again;
//    and after 0x23 (not all), 0x34 and any other command: the host with
//    every row accepted and the argument set ends the screen with the
//    outcome true and 0x31 to the others.
// The screen ends with the dialog frame drawn, the dialog closed and the
// frame drawn again; then routing turned back on (Internet game) and the
// score art unloaded. The list is freed with its copy (by its destructor
// here, in line there).
void CampaignScoreClass::Show(DynamicVectorClass<CampaignScoreType *> list, int unknown7, bool unknown8, int unknown9,
	WideChar const * text)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	IPXManagerClass & ipx = IPXManagerClass::Instance; // 0xA8E9C0
	unknown_89E05D = unknown8;
	ListCount = list.Count;
	unknown_89E058 = 0;
	unknown_89E050 = unknown7;
	unknown_81B1E8 = unknown9;
	bool ended = false; // the host started the next mission (0x34)
	Copy_Text(Text, text, 32);
	// 0x46D400 in line with 8: every mark set, then the first eight cleared.
	for (bool & accepted : CoopCampaignDialog::Accepted) {
		accepted = false;
	}
	if (ListCount > 0) {
		Copy_Lines(Lines, 8, list, ListCount);
	}
	CoopCampaignDialog::Fill_Score_Table(); // 0x46DA70
	int const lines = session.ScoreCount;    // 0xA8D580
	for (int i = 0; i < lines && i < 8; ++i) {
		Lines[i] = &session.Scores[i]; // 0xA8D1FC, 0x70 bytes each
	}
	if (lines > 1) {
		CRT_qsort(Lines, static_cast<std::size_t>(lines < 8 ? lines : 8), sizeof(Lines[0]), &Compare_Score_Lines); // 0x7C8B48
	}
	Seam::OwnerDraw_Load_Score_Art(ScenarioClass::Instance->PlayerSideIndex); // 0x72D300; 0xA8B230, +0x34B8
	Draw_Dialog_Frame(nullptr, true); // 0x52FEC0
	if (session.GameMode == 4) {
		ipx.Global_Route_Off(); // 0x543080
	}
	void * const dialog = UI::BeginDialog(Template(0xBC6), &Dialog_Proc, 0); // 0x622650
	int answer = 0;
	if (dialog != nullptr) {
		Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(&answer)); // DWL_USER, 0x7E1470
		UI::FocusOnWindow(dialog); // 0x622800
		bool done = false;
		while (!done && (answer == 0 || answer == 1)) {
			Message_Pump(); // 0x5D4D50
			if (answer == 1) {
				int const own = session.OwnRow; // 0xA8DA8C
				// The mark is written at the row unchecked (the byte before
				// or after the marks for a row outside 0..7), as in the
				// executable.
				bool inside = true;
				if constexpr (Fixes::Enabled) {
					// FIX CoopScoreOwnRowBound: the executable writes the
					// accept mark at OwnRow unchecked (before or after the
					// eight marks for a row outside 0..7); this marks nothing
					// then.
					inside = own >= 0 && own < 8;
				}
				bool const network = session.GameMode == 3 || session.GameMode == 4;
				if (unknown_89E05C) {
					if (inside) {
						CoopCampaignDialog::Accepted[own] = true;
					}
					if (network) {
						if (NetShare::IsHandleNetworkName() && unknown8) { // 0x5E8760
							CoopCampaignDialog::Send_Options();
						}
						Send_Command(0x26);
					}
					if (void * const shown = UI::FindDialog(0xBC6)) { // 0x775940
						Refresh_Rows(shown);
					}
				} else {
					if (inside) {
						CoopCampaignDialog::Accepted[own] = false;
					}
					if (network) {
						Send_Command(0x25);
					}
				}
				if (NetShare::IsHandleNetworkName() && All_Accepted()) {
					if (!unknown8) {
						unknown_89E04C = false;
						break;
					}
					Start_Next_Mission();
				}
				if (!unknown8) {
					unknown_89E04C = false;
					break;
				}
				answer = 0;
			}
			ipx.Service();
			GlobalPacketType & packet = session.GlobalReceivePacket; // 0xA8D638
			if (ipx.Get_Global_Message(&packet, &session.GlobalReceiveLength, &session.GlobalReceiveAddress,
					&session.GlobalReceiveProductID) == 0) { // 0x541370; 0xA8D800, 0xA8D804, 0xA8D810
				continue;
			}
			if (session.GlobalReceiveProductID != 0xAA04) {
				continue;
			}
			if (NetShare::Answer_Query(&packet, &session.GlobalReceiveAddress)) { // 0x5DFE00
				continue;
			}
			bool check = false; // the host's end test of the commands below
			switch (packet.Command) {
			case 0x26: {
				int const line = Find_Score_Line(packet);
				if (line >= 0) {
					Tell_Line(dialog, line, "TXT_READY", 0x628); // 0x81B454
				}
				int const row = Find_Row(packet);
				if (row >= 0) {
					CoopCampaignDialog::Accepted[row] = true;
				}
				if (void * const shown = UI::FindDialog(0xBC6)) {
					Refresh_Rows(shown);
				}
				if (NetShare::IsHandleNetworkName() && All_Accepted() && unknown8) {
					Start_Next_Mission();
				}
				break;
			}
			case 0x23:
				++unknown_89E058;
				if (unknown_89E058 == session.ScoreCount) {
					unknown_89E04C = true;
					Send_Command(0x31);
					done = true;
				} else {
					check = true;
				}
				break;
			case 0x34:
				ended = true;
				check = true;
				break;
			case 0x24: {
				int const line = Find_Score_Line(packet);
				if (line >= 0) {
					Tell_Line(dialog, line, "TXT_ABORTED", 0x653); // 0x81B42C
				}
				int const row = Find_Row(packet);
				if (row >= 0) {
					CoopCampaignDialog::Accepted[row] = false;
					CoopCampaignDialog::ShowAcceptPictures(dialog);
					session.PlayerRowNodes[row] = NetShare::OpenSlot; // 0xAC119C
				}
				for (int i = 0; i < NodeNameType::Array.Count; ++i) {
					NodeNameType * const node = NodeNameType::Array.Items[i];
					char const * const name = WideToCharRing(node->Name);
					if (name != nullptr && std::strcmp(packet.Name, name) == 0) {
						// The executable frees the node first, then finds its
						// pointer (FindItemIndex, slot 4: the first equal)
						// and takes that entry out (in line).
						int const index = NodeNameType::Array.FindItemIndex(node);
						::operator delete(node); // 0x7C8B3D
						NodeNameType::Array.RemoveItem(index);
						break;
					}
				}
				if (void * const shown = UI::FindDialog(0xBC6)) {
					Refresh_Rows(shown);
				}
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x6D1), 0); // 0x7E14A0, 0x7E14A8
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x5C0), 1);
				WideChar const * const who = CharToWideRing(packet.Name); // 0x735120
				WideChar const * const format = StringTable::LoadString("GUI:PlayerLeftCoop", nullptr, CampScorSource, 0x66F); // 0x81B470
				NetShare::Print_To_Chat_Output(-1, format, who); // 0x5E2700
				break;
			}
			case 0x25: {
				int const line = Find_Score_Line(packet);
				if (line >= 0) {
					Tell_Line(dialog, line, "TXT_WAITING", 0x677); // 0x81B448
				}
				int const row = Find_Row(packet);
				if (row >= 0) {
					CoopCampaignDialog::Accepted[row] = false;
				}
				break;
			}
			case 0x31:
				unknown_89E04C = true;
				done = true;
				break;
			case 0x0C:
				if (packet.NameCRC == Game::Name_CRC(Game::NetworkText)) { // 0x5DAC00; 0xA8D610
					static WideChar const format[] = u"[%s] %s"; // 0x81B460
					NetShare::Print_To_Chat_Output(packet.Color, format, CharToWideRing(packet.Name), packet.Message);
				}
				break;
			case 0x32:
				if (CoopCampaignDialog::Decode_Options()) { // 0x46D650
					CoopCampaignDialog::EnableOwnRow(dialog, 1); // 0x46DD70
					unknown_89E05C = false;
					Clear_Player_Accepts();
					if (void * const shown = UI::FindDialog(0xBC6)) {
						// FillNameCombos's body is in line here (its rows by
						// NameComboId 0x46F5E0); the same steps.
						CoopCampaignDialog::FillNameCombos(shown);
						CoopCampaignDialog::SelectSides(shown);
						CoopCampaignDialog::SelectColors(shown);
						CoopCampaignDialog::SelectStarts(shown); // 0x46FAC0
						CoopCampaignDialog::ShowAcceptPictures(shown);
						CoopCampaignDialog::Enable_Accept(shown);
					}
				}
				if (ended) {
					Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x5C0), 0);
					Send_Command(0x23);
				}
				break;
			case 0x33:
				if (CoopCampaignDialog::Decode_Player_Options()) { // 0x46D8B0
					CoopCampaignDialog::Send_Options();
					CoopCampaignDialog::EnableOwnRow(dialog, 1);
					unknown_89E05C = false;
					Clear_Player_Accepts();
					if (void * const shown = UI::FindDialog(0xBC6)) {
						// FillNameCombos's body in line, as for 0x32.
						Refresh_Rows(shown);
					}
				}
				break;
			default:
				check = true;
				break;
			}
			if (check && NetShare::IsHandleNetworkName() && All_Accepted() && unknown8) {
				unknown_89E04C = true;
				Send_Command(0x31);
				done = true;
			}
		}
		Draw_Dialog_Frame(nullptr, true);
		UI::EndDialog(dialog); // 0x622720
		Draw_Dialog_Frame(nullptr, true);
	}
	if (session.GameMode == 4) {
		ipx.Global_Route_On(); // 0x543090
	}
	Seam::OwnerDraw_Unload_Score_Art(); // 0x72D350
}

// 0x46DFD0, not in the ledger (no marker): pending.
std::intptr_t CampaignScoreClass::Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return Pending::Call<std::intptr_t>(0x46DFD0, dialog, message, wParam, lParam);
}

// gamemd 0x471420 CampaignEndScoreClass::Show(DynamicVectorClass<CampaignScoreType *>, int, int, int, wchar_t const *) (?)
//
// The campaign's closing score: the list's count and the text kept, its
// blocks copied into Lines and sorted by score (0x46DC90), the three
// values kept; the score art and the closing art loaded for the player's
// side, the dialog frame drawn and the dialog 0xBC7 run to its end
// (0x60D380, its answer unused); the art unloaded, the closing art first.
// The list is freed with its copy.
void CampaignEndScoreClass::Show(DynamicVectorClass<CampaignScoreType *> list, int unknown7, int unknown8, int unknown9,
	WideChar const * text)
{
	ListCount = list.Count;
	Copy_Text(Text, text, 34);
	int const count = ListCount;
	int copied = 0;
	if (count > 0) {
		copied = Copy_Lines(Lines, 8, list, count);
	}
	if (count > 1) {
		// The executable sorts all `count` (the blocks it copied past the
		// eight slots too); the eight kept here.
		CRT_qsort(Lines, static_cast<std::size_t>(copied), sizeof(Lines[0]), &Compare_Score_Lines); // 0x7C8B48
	}
	unknown_89DFC0 = unknown9;
	unknown_89E008 = unknown8;
	unknown_89DFD4 = unknown7;
	int const side = ScenarioClass::Instance->PlayerSideIndex; // 0xA8B230, +0x34B8
	Seam::OwnerDraw_Load_Score_Art(side);     // 0x72D300
	Seam::OwnerDraw_Load_End_Score_Art(side); // 0x72D730
	Draw_Dialog_Frame(nullptr, true);         // 0x52FEC0
	Seam::UI_Run_Modal_Dialog(Template(0xBC7), &Dialog_Proc, false); // 0x60D380
	Seam::OwnerDraw_Unload_End_Score_Art(); // 0x72D780
	Seam::OwnerDraw_Unload_Score_Art();     // 0x72D350
}

// 0x470D30, not in the ledger (no marker): pending.
std::intptr_t CampaignEndScoreClass::Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam)
{
	return Pending::Call<std::intptr_t>(0x470D30, dialog, message, wParam, lParam);
}
