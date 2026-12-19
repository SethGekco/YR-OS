// The co-operative campaign's score screens (wave 19a, network pass): the
// constructors, destructors and time formats of CampScor.cpp, and the two
// screens themselves (slot 1).
#include "platform/systemcall.h"
#include "coopcamp/campscore.h"

#include "coopcamp/coopcampdialog.h"
#include "game/gameoptionsclass.h"
#include "ipx/modemlobby.h"
#include "lobby/lobby.h"
#include "platform/wintimer.h"
#include "scenario/previewclass.h"
#include "session/netsharelobby.h"
#include "ui/dialogshims.h"
#include "convert/colorscheme.h"
#include "game/globals.h"
#include "ipx/ipxmanagerclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "pending/seams_net.h"
#include "session/netsharechat.h"
#include "session/netsharequery.h"
#include "platform/com.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "runtime/color.h"
#include "runtime/fixes.h"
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
#include "ui/ownerdraw.h"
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

// swprintf (0x7CA564) into `out` of `capacity` characters.
void Print(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

// The closing score's texts are formatted into the executable's 32
// characters (64 bytes on its stack), unbounded: a longer text runs on over
// the procedure's other buffers. Modelling: the default build gives them
// room for any string table text; FIX CoopEndScoreTextBound cuts them to
// 31 characters.
std::size_t End_Text_Room()
{
	if constexpr (Fixes::Enabled) {
		// FIX CoopEndScoreTextBound: the executable formats the closing
		// score's texts into 32 characters without a bound (running on over
		// its other stack buffers); this cuts them to 31 and the terminator.
		return 32;
	}
	return 0x200;
}

// `control` of `dialog` given `text` (message 0x4B2) and then the colour
// `rgb` (message 0x498), each through its own GetDlgItem.
void Tell_Coloured(void * dialog, int control, WideChar const * text, std::intptr_t rgb)
{
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, control), 0x4B2, 0,
		reinterpret_cast<std::intptr_t>(text)); // 0x7E14A8, 0x7E14A4
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, control), 0x498, 0, rgb);
}

// The controls of each score line (the table at 0x81B1EC, six words a
// line, 0 past the second line): the name, kills, lost, built and score,
// then the status text the setup's score screen tells (its ScoreLineControls
// are this table's sixth words, read from 0x81B200).
int const EndLineControls[8][6] = {
	{0x781, 0x783, 0x785, 0x787, 0x789, 0x70A},
	{0x782, 0x784, 0x786, 0x788, 0x78A, 0x70B},
};

// The closing score's WM_INITDIALOG (in line in 0x470D30): the campaign's
// text (control 0x733, Text), GUI:CampaignLabel with the ninth argument
// (0x735), GUI:DifficultyString with the difficulty's name (TXT_DIFFICULTY_
// EASY, _MEDIUM, _BRUTAL for unknown_89E008 0, 1, 2; GUI:Blank alone for
// any other; 0x732), the time played (unknown_89DFD4 / 60 seconds as
// Format_Time gives it, in line; 0x3EA), and each score line in its
// house's colour (its scheme's BaseColor as HsvColor::ToRgb gives it,
// RGB): the name, then Kills, Lost, Built and Score ("%d") in the line's
// five controls; line 0's name and score again in 0x73A and 0x73B, line
// 1's in 0x739 and 0x738.
void End_Init_Dialog(void * dialog)
{
	std::size_t const room = End_Text_Room();
	WideChar text[0x200];
	text[0] = 0;
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x733), 0x4B2, 0,
		reinterpret_cast<std::intptr_t>(CampaignEndScoreClass::Text)); // 0x89E0A4
	Print(text, room, StringTable::LoadString("GUI:CampaignLabel", nullptr, CampScorSource, 0x700),
		CampaignEndScoreClass::unknown_89DFC0); // 0x81B514
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x735), 0x4B2, 0, reinterpret_cast<std::intptr_t>(text));
	char const * level = nullptr;
	int line = 0x70A;
	switch (CampaignEndScoreClass::unknown_89E008) {
	case 0:
		level = "TXT_DIFFICULTY_EASY"; // 0x81B500
		line = 0x704;
		break;
	case 1:
		level = "TXT_DIFFICULTY_MEDIUM"; // 0x81B4D0
		line = 0x706;
		break;
	case 2:
		level = "TXT_DIFFICULTY_BRUTAL"; // 0x81B4B8
		line = 0x708;
		break;
	default:
		break;
	}
	if (level != nullptr) {
		// The name is looked up first, then the format.
		WideChar const * const name = StringTable::LoadString(level, nullptr, CampScorSource, line);
		Print(text, room, StringTable::LoadString("GUI:DifficultyString", nullptr, CampScorSource, line), name); // 0x81B4E8
	} else {
		Print(text, room, StringTable::LoadString("GUI:Blank", nullptr, CampScorSource, 0x70A)); // 0x81B4AC
	}
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x732), 0x4B2, 0, reinterpret_cast<std::intptr_t>(text));
	CampaignEndScoreClass::Format_Time(text, CampaignEndScoreClass::unknown_89DFD4 / 60); // 0x470C90's body in line
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x3EA), 0x4B2, 0, reinterpret_cast<std::intptr_t>(text));
	WideChar kills[0x200];
	WideChar lost[0x200];
	WideChar built[0x200];
	WideChar score[0x200];
	for (int i = 0; i < CampaignEndScoreClass::ListCount; ++i) { // 0x89E020, read each round
		bool inside = true;
		if constexpr (Fixes::Enabled) {
			// FIX CoopEndScoreLineBound: the executable reads a line pointer
			// and its controls for every ListCount (past the eight lines at
			// 0x89DFE0 and the table at 0x81B1EC for more); this stops at
			// eight.
			inside = i < 8;
		}
		if (!inside) {
			break;
		}
		CampaignScoreType const * const entry = CampaignEndScoreClass::Lines[i]; // 0x89DFE0
		ColorScheme const * const scheme = ColorScheme::Array.Items[entry->Color]; // 0xB054D4; +0x28, unchecked
		HsvColor const hsv{scheme->BaseColor.R, scheme->BaseColor.G, scheme->BaseColor.B}; // +0x308
		ColorStruct rgb{};
		ColorStruct const * const got = hsv.ToRgb(&rgb); // 0x517440
		std::intptr_t const colour = static_cast<std::intptr_t>(got->R) | (static_cast<std::intptr_t>(got->G) << 8)
			| (static_cast<std::intptr_t>(got->B) << 16);
		int const * const controls = EndLineControls[i];
		Tell_Coloured(dialog, controls[0], entry->Name, colour);
		Print(kills, room, u"%d", entry->Kills[0]); // 0x81B3D0; +0x40
		Tell_Coloured(dialog, controls[1], kills, colour);
		Print(lost, room, u"%d", entry->Lost[0]); // +0x30
		Tell_Coloured(dialog, controls[2], lost, colour);
		Print(built, room, u"%d", entry->Built[0]); // +0x50
		Tell_Coloured(dialog, controls[3], built, colour);
		Print(score, room, u"%d", entry->Score[0]); // +0x60
		Tell_Coloured(dialog, controls[4], score, colour);
		if (i == 0) {
			CampaignScoreType const * const first = CampaignEndScoreClass::Lines[0]; // 0x89DFE0
			Tell_Coloured(dialog, 0x73A, first->Name, colour);
			Print(text, room, u"%d", first->Score[0]);
			Tell_Coloured(dialog, 0x73B, text, colour);
		} else if (i == 1) {
			CampaignScoreType const * const second = CampaignEndScoreClass::Lines[1]; // 0x89DFE4
			Tell_Coloured(dialog, 0x739, second->Name, colour);
			Print(text, room, u"%d", second->Score[0]);
			Tell_Coloured(dialog, 0x738, text, colour);
		}
	}
}

} // namespace

// gamemd 0x46D330 CampaignScoreClass::CampaignScoreClass() (?)
CampaignScoreClass::CampaignScoreClass()
{
	unknown_4 = 0;          // +0x04
	unknown_89E050 = 0;
	unknown_81B1E8 = -1;
}

// gamemd 0x46D350 CampaignScoreClass::~CampaignScoreClass() (?)
// gamemd 0x471500 CampaignScoreClass::~CampaignScoreClass() (deleting)
CampaignScoreClass::~CampaignScoreClass()
{
}

// gamemd 0x46DC90 CampaignScoreClass::Compare_Lines(void const *, void const *) (?)
int CampaignScoreClass::Compare_Lines(void const * left, void const * right)
{
	int const a = (*static_cast<CampaignScoreType * const *>(left))->Score[0];  // +0x60
	int const b = (*static_cast<CampaignScoreType * const *>(right))->Score[0];
	if (a == b) {
		return 0;
	}
	return a <= b ? 1 : -1;
}

// gamemd 0x46DC50 CampaignScoreClass::Sort_Lines() (?)
void CampaignScoreClass::Sort_Lines()
{
	SessionClass & session = SessionClass::Instance;
	int const lines = session.ScoreCount; // 0xA8D580
	// Modelling: the executable writes ScoreCount pointers from 0x89DF80;
	// the score table holds at most the eight kept here (Fill_Score_Table).
	int const kept = lines < 8 ? lines : 8;
	for (int i = 0; i < kept; ++i) {
		Lines[i] = &session.Scores[i]; // 0xA8D1FC, 0x70 bytes each
	}
	if (lines > 1) {
		CRT_qsort(Lines, static_cast<std::size_t>(kept), sizeof(Lines[0]), &Compare_Lines); // 0x7C8B48
	}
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

// gamemd 0x470C30 CampaignEndScoreClass::~CampaignEndScoreClass() (?)
// gamemd 0x471520 CampaignEndScoreClass::~CampaignEndScoreClass() (deleting)
CampaignEndScoreClass::~CampaignEndScoreClass()
{
}

// gamemd 0x471400 CampaignEndScoreClass::Sort_Lines() (?)
void CampaignEndScoreClass::Sort_Lines()
{
	if (ListCount > 1) { // 0x89E020
		// Modelling: the executable sorts ListCount words from 0x89DFE0;
		// the list holds a line per human house, never more than the eight
		// kept here.
		int const kept = ListCount < 8 ? ListCount : 8;
		CRT_qsort(Lines, static_cast<std::size_t>(kept), sizeof(Lines[0]), &CampaignScoreClass::Compare_Lines); // 0x7C8B48
	}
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
	CoopCampaignDialog::Reset_Accepts(8); // 0x46D400 in line with 8: every mark set, then all eight cleared
	if (ListCount > 0) {
		Copy_Lines(Lines, 8, list, ListCount);
	}
	CoopCampaignDialog::Fill_Score_Table(); // 0x46DA70
	Sort_Lines(); // 0x46DC50 in line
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
				if (NetShare::IsHandleNetworkName() && CoopCampaignDialog::All_Accepted()) {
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
				if (NetShare::IsHandleNetworkName() && CoopCampaignDialog::All_Accepted() && unknown8) {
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
					CoopCampaignDialog::Clear_Player_Accepts(); // 0x46D430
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
					CoopCampaignDialog::Clear_Player_Accepts(); // 0x46D430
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
			if (check && NetShare::IsHandleNetworkName() && CoopCampaignDialog::All_Accepted() && unknown8) {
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

bool CampaignScoreClass::DifficultyTimerSet = false;   // 0x89E0A0
bool CampaignScoreClass::DifficultyMoved = false;      // 0x89E0A1
bool CampaignScoreClass::DifficultySliderSeen = false; // 0x89E0A2

namespace {

// wcslen (0x7CA405).
std::size_t Wide_Length(WideChar const * text)
{
	std::size_t length = 0;
	while (text[length] != 0) {
		++length;
	}
	return length;
}

// wcscmp (0x7CA5D3) equal to 0: the two texts the same.
bool Wide_Same(WideChar const * left, WideChar const * right)
{
	std::size_t i = 0;
	for (; left[i] != 0 && left[i] == right[i]; ++i) {
	}
	return left[i] == right[i];
}

// The setup dialog (Show's, 0xBC6) its procedure works on: `dialog`, or
// for none the open one (UI::FindDialog 0x775940); null for neither.
void * Setup_Dialog(void * dialog)
{
	return dialog != nullptr ? dialog : UI::FindDialog(0xBC6);
}

// A player's side, colour or start chosen (in line at each of the
// procedure's combo notifications): the host's options sent (0x46D4A0),
// a guest's own choices sent to the host (Send_Player_Options 0x46D810's
// body in line), the players' accept marks cleared (0x46D430's body in
// line) and the rows shown again (the name combos 0x46F600, the sides
// 0x46F6D0, the colours 0x46F8F0's body, the starts 0x46FAC0, the accept
// pictures and the accept button).
void Choice_Made(void * dialog)
{
	if (NetShare::IsHandleNetworkName()) { // 0x5E8760
		CoopCampaignDialog::Send_Options();
	} else {
		CoopCampaignDialog::Send_Player_Options();
	}
	CoopCampaignDialog::Clear_Player_Accepts();
	if (void * const shown = Setup_Dialog(dialog)) {
		Refresh_Rows(shown);
	}
}

// The chat box's notification (control 0x540, in line in 0x46DFD0): its
// text fitted (NetShare::Fit_Chat_Text 0x5EDD00, the answer destroyed at
// once, 0x7B6760); on notification 0x501 (the line entered) the box's
// text (message 0x4B3, at most 111 characters) taken and the box emptied,
// the dialog repainted (InvalidateRect with erase); a line of more than
// two characters printed ("[%s] %s" with this player's name, in the
// colour 0x40FFFF read from 0x7EEF44) and sent as a chat packet (0xC,
// zeroed: the handle, the text, the colour 0xF0F0 read from 0x7EEF2C and
// Game::NetworkText's check value) to every node but the first that is
// not null, the count read once.
void Chat_Line(void * dialog, std::uintptr_t wParam, std::intptr_t lParam)
{
	NetShare::Fit_Chat_Text(reinterpret_cast<void *>(lParam)); // 0x5EDD00; ~WideWstring 0x7B6760
	if ((wParam >> 16) != 0x501) {
		return;
	}
	WideChar text[0x70];
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x540), 0x4B3, 0x6F,
		reinterpret_cast<std::intptr_t>(text)); // 0x7E14A8, 0x7E14A4
	text[0x6F] = 0;
	std::size_t const length = Wide_Length(text); // 0x7CA405
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x540), 0x4B2, 0,
		reinterpret_cast<std::intptr_t>(u"")); // 0x887734
	Platform::Invalidate_Rect(dialog, nullptr, 1); // 0x7E149C
	// Quirk kept: a line of one or two characters is dropped.
	if (length <= 2) {
		return;
	}
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	static WideChar const format[] = u"[%s] %s"; // 0x81B460
	NetShare::Print_To_Chat_Output(0x40FFFF, format, CharToWideRing(session.Handle), text); // 0x7EEF44; 0xA8B380, 0x735120; 0x5E2700
	GlobalPacketType packet; // 0x71 dwords, a word and a byte zeroed
	packet.Command = 0xC;
	std::strcpy(packet.Name, session.Handle); // in line: the handle's 20 bytes fit
	for (std::size_t i = 0; i <= length; ++i) { // wcscpy 0x7CA489: at most 111 characters and the terminator
		packet.Message[i] = text[i];
	}
	packet.Color = 0xF0F0; // 0x7EEF2C
	packet.NameCRC = Game::Name_CRC(Game::NetworkText); // 0xA8D610; 0x5DAC00
	IPXManagerClass & ipx = IPXManagerClass::Instance; // 0xA8E9C0
	int const count = NodeNameType::Array.Count; // 0xA8DA84, read once
	for (int i = 1; i < count; ++i) {
		NodeNameType * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
		if (node != nullptr) {
			ipx.Send_Named_Message(&packet, 0x1C7, 1, node->Name); // 0x541260; the node's name is its first field
			ipx.Service(); // 0x541820
		}
	}
}

// Message 0x497's own part (in line in 0x46DFD0, before the WM_INITDIALOG
// body it runs on into): the slider's first scroll not seen yet; every
// computer slot's side and colour -1, the colour choices made again
// (0x4E43C0; with the eighth argument the colour combos filled, 0x4E4820);
// every row's start -2 (Config.AISlots.Starts, and each player node's, 0x696FF0)
// and the start choices made again (0x4E4F50). With the eighth argument
// set: this player's row found (the last row whose node is named as the
// session's handle, the rows read up to the node list's count), its colour
// chosen (0x4E48E0), the game mode's slot 14 given the dialog, the
// difficulty slider (0x732) given its range (0 to 2) and the difficulty
// (posted 0x4AC, TBM_SETRANGE, TBM_SETPOS), the other rows disabled
// (0x46DCC0), a guest's own choices sent (0x46D810's body in line), the
// rows shown again and the setup controls shown (0x46DE20 with SW_SHOW);
// without it, the setup controls hidden. Then the 20 second timer 1 set.
void Setup_Rows(void * dialog)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	CampaignScoreClass::DifficultySliderSeen = false; // 0x89E0A2
	bool const next = CampaignScoreClass::unknown_89E05D;
	AISlotsStruct & slots = session.Config.AISlots; // 0xA8B27C
	for (int i = 0; i < 8; ++i) {
		slots.Colors[i] = -1;    // 0xA8B2BC
		slots.Countries[i] = -1; // 0xA8B29C
	}
	GDlgSupp::InitColorChoices(); // 0x4E43C0
	if (next) {
		GDlgSupp::FillColorCombos(dialog); // 0x4E4820
	}
	for (int row = 0; row < 8; ++row) {
		slots.Starts[row] = -2; // 0xA8B2DC
		NodeNameType * const node = session.PlayerRowNodes[row]; // 0xA8DA90
		if (NetShare::IsPlayerNode(node)) { // 0x5E93F0
			node->SetStartPoint(-2); // 0x696FF0
		}
	}
	GDlgSupp::InitStartChoices(); // 0x4E4F50
	if (!next) {
		CoopCampaignDialog::ShowControls(dialog, 0); // 0x46DE20; SW_HIDE
		Platform::Timer_Set(dialog, 1, 20000); // SetTimer 0x7E1494
		return;
	}
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84, read each round
		if constexpr (Fixes::Enabled) {
			// FIX CoopScoreOwnRowSearchBound: the executable reads the rows'
			// nodes up to the node list's count (past the eight at 0xA8DA90
			// for a longer list); this stops at the eight.
			if (i >= 8) {
				break;
			}
		}
		NodeNameType const * const node = session.PlayerRowNodes[i]; // 0xA8DA90, unbounded
		if (node != nullptr && Wide_Same(CharToWideRing(session.Handle), node->Name)) { // 0x735120; wcscmp 0x7CA5D3
			session.OwnRow = i; // 0xA8DA8C; no break: the last such row
		}
	}
	GDlgSupp::SelectPlayerColor(dialog, session.OwnRow); // 0x4E48E0
	if (session.MPGameMode != nullptr) { // 0xA8B23C
		session.MPGameMode->vt_entry_38(dialog); // slot 14
	}
	if (void * const slider = Platform::Get_Dialog_Item(dialog, 0x732)) { // 0x7E14A8
		Platform_PostMessage(slider, 0x4AC, 0, 0); // 0x7E14AC
		Platform_PostMessage(slider, 0x406, 1, 0x20000); // TBM_SETRANGE: 0 to 2
		Platform_PostMessage(slider, 0x405, 1, GameOptionsClass::Instance.CampDifficulty); // TBM_SETPOS; 0xA8EB68
	}
	CoopCampaignDialog::EnableOtherRows(dialog, 0); // 0x46DCC0
	if (!NetShare::IsHandleNetworkName()) {
		CoopCampaignDialog::Send_Player_Options();
	}
	if (void * const shown = Setup_Dialog(dialog)) {
		Refresh_Rows(shown);
	}
	CoopCampaignDialog::ShowControls(dialog, 5); // SW_SHOW
	Platform::Timer_Set(dialog, 1, 20000); // SetTimer 0x7E1494
}

// The time `seconds` shown at control 0x3EA (Format_Time's body in line,
// its null test kept) and the map's description at 0x77E.
void Show_Time_And_Map(void * dialog)
{
	SessionClass & session = SessionClass::Instance;
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x77E), 0x4B2, 0,
		reinterpret_cast<std::intptr_t>(session.Config.MapDescription)); // 0xA8B322
	// The executable formats into 32 characters on its stack (64 here, as
	// Format_Time writes: the time format is short).
	WideChar text[64];
	text[0] = 0;
	CampaignScoreClass::Format_Time(text, CampaignScoreClass::unknown_89E050 / 60); // 0x46D360's body in line
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x3EA), 0x4B2, 0, reinterpret_cast<std::intptr_t>(text));
}

// The status a score line's player gets (its control EndLineControls[i][5],
// TXT_WAITING or TXT_READY for this player's line) when this player's
// accept mark is set or cleared (in line twice in 0x46DFD0): the first
// line named as the node list's first node (this computer), the lines
// read up to the session's ScoreCount (read each round).
void Tell_Own_Line(void * dialog, char const * label, int number)
{
	SessionClass const & session = SessionClass::Instance;
	for (int i = 0; i < session.ScoreCount; ++i) { // 0xA8D580
		int const control = EndLineControls[i][5]; // 0x81B200 + 0x18 * i, read before the compare
		NodeNameType const * const own = NodeNameType::Array.Items[0]; // 0xA8DA78
		if (Wide_Same(own->Name, CampaignScoreClass::Lines[i]->Name)) { // wcscmp 0x7CA5D3; 0x89DF80
			WideChar const * const text = StringTable::LoadString(label, nullptr, CampScorSource, number); // 0x734E60
			Platform::Send_Message(Platform::Get_Dialog_Item(dialog, control), 0x4B2, 0, reinterpret_cast<std::intptr_t>(text));
			return;
		}
	}
}

} // namespace

// gamemd 0x46DFD0 CampaignScoreClass::Dialog_Proc(HWND, UINT, WPARAM, LPARAM) (?)
//
// Show's dialog (0xBC6): the mission's score and the next mission's setup.
// UI::StandardWndProc first, its answer when not 0; the answer word from
// DWL_USER. By message:
//  - WM_DESTROY: the map preview (ModemLobby::Preview) deleted, timer 1
//    killed;
//  - WM_PAINT: the preview's start points drawn, a pending fade run, the
//    window validated;
//  - WM_INITDIALOG (and message 0x497 after its own part, Setup_Rows): the
//    map's description and the time played; every mark set, then the
//    player rows' cleared; each score line (up to the session's
//    ScoreCount) in its house's colour: the name, kills, lost, built and
//    score, then its status: TXT_WAITING when a row's node is named as the
//    line, else TXT_ABORTED (and the accept button disabled) when the mark
//    past the eight is clear (the row index is 8 then: the executable
//    reads the byte after the marks); the host's difficulty slider
//    enabled; the game mode's name, the top panel animated with the map's
//    description and preview (eighth argument) or not; this player's mark
//    cleared (unknown_89E05C) and the start choices reset for the
//    scenario's human start spots;
//  - WM_COMMAND (the low word): the sides (0x510, 0x6A1), colours (0x522,
//    0x6A2) and starts (0x6A3, 0x6A4) changed (NetShare's handlers, then
//    Choice_Made); the chat box (0x540, Chat_Line); the leave button
//    (0x5C0: the answer 2, the outcome false, 0x24 to the others in a LAN
//    or Internet game; the procedure answers 1); the accept button (0x6D1:
//    this row disabled, the host's options sent once the difficulty has
//    moved; then accepted (TXT_READY on this player's line, the button
//    disabled, unknown_89E05C set) or no longer (TXT_WAITING, the button
//    says GUI:Continue, 0x5C0 enabled, unknown_89E05C cleared); either way
//    the answer 1 and the dialog repainted);
//  - WM_TIMER: timer 0 (the slider's delay) killed and, when the slider
//    moved meanwhile, the options sent (whoever this is), the marks
//    cleared and the rows shown again; timer 1 sends 0xD to the others;
//  - WM_HSCROLL of the slider: the difficulty taken (not at the first
//    scroll after 0x497); while the delay runs only noted (DifficultyMoved,
//    never cleared); else the options sent, the marks cleared, the rows
//    shown again and the 500 ms delay started;
//  - 0x4ED: the dialog frame drawn, the control image asked for, the
//    dialog hidden.
// Anything else answers 0.
std::intptr_t OPENYR_CALLBACK CampaignScoreClass::Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam); // 0x622B50
	if (handled != 0) {
		return handled;
	}
	auto * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474; DWL_USER
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	switch (message) {
	case 0x02: // WM_DESTROY
		if (PreviewClass * const preview = ModemLobby::Preview) { // 0xAC1154
			delete preview; // 0x6406F0, 0x7C8B3D
			ModemLobby::Preview = nullptr;
		}
		Platform::Timer_Kill(dialog, 1); // KillTimer 0x7E148C
		return 0;
	case 0x0F: // WM_PAINT
		if (ModemLobby::Preview != nullptr) {
			ModemLobby::Preview->DrawStartPoints(dialog); // 0x640710
		}
		OwnerDraw::RunPendingFadeOut(dialog); // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 0;
	case 0x497:
		Setup_Rows(dialog);
		[[fallthrough]]; // on into WM_INITDIALOG's body
	case 0x110: { // WM_INITDIALOG
		Show_Time_And_Map(dialog);
		std::memset(CoopCampaignDialog::Accepted, 1, sizeof(CoopCampaignDialog::Accepted)); // 0x1010101 twice
		CoopCampaignDialog::Clear_Player_Accepts(); // 0x46D430's body in line
		for (int i = 0; i < session.ScoreCount; ++i) { // 0xA8D580, read each round
			if constexpr (Fixes::Enabled) {
				// FIX CoopScoreInitLineBound: the executable shows a score
				// line for every ScoreCount (reading past the eight lines at
				// 0x89DF80 and the control table at 0x81B1EC for more); this
				// stops at eight.
				if (i >= 8) {
					break;
				}
			}
			CampaignScoreType const * const entry = Lines[i]; // 0x89DF80
			ColorScheme const * const scheme = ColorScheme::Array.Items[entry->Color]; // 0xB054D4; +0x28, unchecked
			HsvColor const hsv{scheme->BaseColor.R, scheme->BaseColor.G, scheme->BaseColor.B}; // +0x308
			ColorStruct rgb{};
			ColorStruct const * const got = hsv.ToRgb(&rgb); // 0x517440
			std::intptr_t const colour = static_cast<std::intptr_t>(got->R) | (static_cast<std::intptr_t>(got->G) << 8)
				| (static_cast<std::intptr_t>(got->B) << 16);
			int const * const controls = EndLineControls[i]; // 0x81B1EC
			// "%d" into 32 characters each on the executable's stack.
			WideChar kills[32];
			WideChar lost[32];
			WideChar built[32];
			WideChar score[32];
			Tell_Coloured(dialog, controls[0], entry->Name, colour);
			Print(kills, 32, u"%d", entry->Kills[0]); // 0x81B3D0; +0x40
			Tell_Coloured(dialog, controls[1], kills, colour);
			Print(lost, 32, u"%d", entry->Lost[0]); // +0x30
			Tell_Coloured(dialog, controls[2], lost, colour);
			Print(built, 32, u"%d", entry->Built[0]); // +0x50
			Tell_Coloured(dialog, controls[3], built, colour);
			Print(score, 32, u"%d", entry->Score[0]); // +0x60
			Tell_Coloured(dialog, controls[4], score, colour);
			bool found = false;
			int row = 0;
			for (; row < 8; ++row) {
				NodeNameType const * const node = session.PlayerRowNodes[row]; // 0xA8DA90
				if constexpr (Fixes::Enabled) {
					// FIX CoopScoreInitNullRow: the executable compares an
					// empty row's name through null (wcscmp of the node's first
					// field, a fault); this passes an empty row over.
					if (node == nullptr) {
						continue;
					}
				}
				if (Wide_Same(node->Name, entry->Name)) { // wcscmp 0x7CA5D3
					found = true;
					break;
				}
			}
			int const status = controls[5];
			if (found) {
				WideChar const * const text = StringTable::LoadString("TXT_WAITING", nullptr, CampScorSource, 0x4BD); // 0x81B448
				Platform::Send_Message(Platform::Get_Dialog_Item(dialog, status), 0x4B2, 0, reinterpret_cast<std::intptr_t>(text));
			} else {
				// The row index is 8 here: the executable tests the byte
				// after the eight marks (0x89E008). Modelling: that byte is
				// the low byte of CampaignEndScoreClass::unknown_89E008.
				bool mark = (CampaignEndScoreClass::unknown_89E008 & 0xFF) != 0;
				if constexpr (Fixes::Enabled) {
					// FIX CoopScoreInitMarkPastRows: the executable tests the
					// accept mark at the row index after its search (always
					// 8 here: the low byte of the closing score's difficulty
					// at 0x89E008, past the eight marks); this reads a line
					// whose player has no row as not accepted.
					mark = false;
				}
				if (!mark) {
					WideChar const * const text = StringTable::LoadString("TXT_ABORTED", nullptr, CampScorSource, 0x4C0); // 0x81B42C
					Platform::Send_Message(Platform::Get_Dialog_Item(dialog, status), 0x4B2, 0, reinterpret_cast<std::intptr_t>(text));
					Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x6D1), 0); // 0x7E14A0
				}
			}
			Platform::Send_Message(Platform::Get_Dialog_Item(dialog, status), 0x498, 0, colour);
		}
		if (NetShare::IsHandleNetworkName()) { // 0x5E8760
			if (void * const slider = Platform::Get_Dialog_Item(dialog, 0x732)) {
				Platform::Enable_Window(slider, 1);
			}
		}
		NetShare::Show_Mode_Name(dialog, session.MPGameMode); // 0x5E2EF0; 0xA8B23C
		if (unknown_89E05D) {
			OwnerDraw::EnableTopPanelAnimation(dialog); // 0x60CBA0
			NetShare::Show_Map_Description(dialog);     // 0x5E2F60
			NetShare::Show_Map_Preview(dialog);         // 0x5ED370
		} else {
			OwnerDraw::DisableTopPanelAnimation(dialog); // 0x60CC00
		}
		unknown_89E05C = false;
		GDlgSupp::ResetStartChoices(ScenarioClass::Instance->NumCoopHumanStartSpots); // 0x4E4FC0; 0xA8B230 +0x11E4, unchecked
		return 0;
	}
	case 0x111: { // WM_COMMAND: the low word
		int const id = static_cast<int>(wParam & 0xFFFF);
		switch (id) {
		case 0x510:
		case 0x6A1:
			NetShare::SideComboChanged(dialog, id); // 0x5E9B60
			Choice_Made(dialog);
			return 0;
		case 0x522:
		case 0x6A2:
			NetShare::ColorComboChanged(dialog, id); // 0x5E9C00
			Choice_Made(dialog);
			return 0;
		case 0x6A3:
		case 0x6A4:
			NetShare::StartComboChanged(dialog, id); // 0x5E9CE0
			Choice_Made(dialog);
			return 0;
		case 0x540:
			Chat_Line(dialog, wParam, lParam);
			return 0;
		case 0x5C0: // leave
			if constexpr (Fixes::Enabled) {
				// FIX CoopScoreNoValue: the executable stores the answer
				// through the dialog's value (DWL_USER) unchecked (a fault
				// for none); this stores nothing without one.
				if (answer == nullptr) {
					return 1;
				}
			}
			*answer = 2;
			unknown_89E04C = false;
			if (session.GameMode == 3 || session.GameMode == 4) { // 0xA8B238
				Send_Command(0x24);
			}
			return 1;
		case 0x6D1: { // accept
			CoopCampaignDialog::EnableOwnRow(dialog, 0); // 0x46DD70
			if (DifficultyMoved && NetShare::IsHandleNetworkName()) { // 0x89E0A1
				CoopCampaignDialog::Send_Options();
			}
			bool read = true; // the own line looked for: the node list's first node read unchecked
			if constexpr (Fixes::Enabled) {
				// FIX CoopScoreAcceptLines: the executable reads the node
				// list's first node unchecked (an empty list) and the score
				// lines up to ScoreCount (past the eight at 0x89DF80 and the
				// control table at 0x81B200 for more); this looks for the
				// line only with a node and among the eight.
				read = NodeNameType::Array.Count > 0 && session.ScoreCount <= 8;
			}
			bool const accepted = unknown_89E05C;
			if (!accepted) {
				if (read) {
					Tell_Own_Line(dialog, "TXT_READY", 0x542); // 0x81B454
				}
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x6D1), 0);
			} else {
				if (read) {
					Tell_Own_Line(dialog, "TXT_WAITING", 0x553); // 0x81B448
				}
				WideChar const * const text = StringTable::LoadString("GUI:Continue", nullptr, CampScorSource, 0x558); // 0x81B438
				Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x6D1), 0x4B2, 0, reinterpret_cast<std::intptr_t>(text));
				Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x5C0), 1);
			}
			if (!Fixes::Enabled || answer != nullptr) { // FIX CoopScoreNoValue (above): nothing stored without a value
				*answer = 1;
			}
			unknown_89E05C = !accepted;
			Platform::Invalidate_Rect(dialog, nullptr, 0); // 0x7E149C
			return 0;
		}
		default:
			return 0;
		}
	}
	case 0x113: // WM_TIMER
		if (wParam == 0) { // the slider's delay
			Platform::Timer_Kill(dialog, 0); // 0x7E148C
			DifficultyTimerSet = false;
			if (!DifficultyMoved) {
				return 0;
			}
			CoopCampaignDialog::Send_Options(); // 0x46D4A0: whoever this is
			CoopCampaignDialog::Clear_Player_Accepts();
			if (void * const shown = Setup_Dialog(dialog)) {
				Refresh_Rows(shown); // 0x46F600's body in line (by NameComboId 0x46F5E0), the same steps
			}
			return 0;
		}
		if (wParam == 1) {
			Send_Command(0xD);
		}
		return 0;
	case 0x114: // WM_HSCROLL
		if (reinterpret_cast<void *>(lParam) != Platform::Get_Dialog_Item(dialog, 0x732)) {
			return 0;
		}
		if (DifficultySliderSeen) {
			GameOptionsClass::Instance.CampDifficulty = static_cast<int>(
				Platform::Send_Dialog_Item_Message(dialog, 0x732, 0x400, 0, 0)); // TBM_GETPOS, 0x7E1490; 0xA8EB68
		} else {
			DifficultySliderSeen = true;
		}
		if (DifficultyTimerSet) {
			DifficultyMoved = true;
			return 0;
		}
		CoopCampaignDialog::Send_Options();
		CoopCampaignDialog::Clear_Player_Accepts();
		if (void * const shown = Setup_Dialog(dialog)) {
			Refresh_Rows(shown); // 0x46F600's body in line, the same steps
		}
		Platform::Timer_Set(dialog, 0, 500); // 0x7E1494
		DifficultyTimerSet = true;
		return 0;
	case 0x4ED:
		Draw_Dialog_Frame(nullptr, true);            // 0x52FEC0
		OwnerDraw::SetNeedsControlImage(dialog, 1); // 0x60F760
		Platform::Show_Window(dialog, 0);           // 0x7E1498; SW_HIDE
		return 0;
	default:
		return 0;
	}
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
		CRT_qsort(Lines, static_cast<std::size_t>(copied), sizeof(Lines[0]), &CampaignScoreClass::Compare_Lines); // 0x7C8B48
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

// gamemd 0x470D30 CampaignEndScoreClass::Dialog_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK CampaignEndScoreClass::Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam)
{
	std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam); // 0x622B50
	if (handled != 0) {
		return handled;
	}
	auto * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474; DWL_USER
	switch (message) {
	case 0x0F: // WM_PAINT
		OwnerDraw::Paint(dialog);             // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog); // 0x607FD0
		return 0;
	case 0x110: // WM_INITDIALOG
		End_Init_Dialog(dialog);
		return 0;
	case 0x111: // WM_COMMAND: the low word alone
		if (static_cast<unsigned short>(wParam) == 0x6D1) {
			if constexpr (Fixes::Enabled) {
				// FIX CoopEndScoreNoValue: the executable stores the answer
				// through a dialog's null value (DWL_USER) and faults; this
				// stores nothing without one.
				if (answer == nullptr) {
					return 0;
				}
			}
			*answer = 1;
		}
		return 0;
	case 0x497:
		Platform_PostMessage(Platform::Get_Dialog_Item(dialog, 0x72B), 0x4D7, 0,
			static_cast<long>(reinterpret_cast<std::intptr_t>(dialog))); // 0x7E14AC, 0x7E14A8
		return 0;
	case 0x4D8:
		if (wParam == 0) {
			Platform::Send_Dialog_Item_Message(dialog, 0x72B, 0x4D5, 0, 0x1D); // 0x7E1490
		}
		return 0;
	case 0x4EC:
		Platform::Send_Dialog_Item_Message(dialog, 0x72B, 0x4D3, 0, 0);
		return 0;
	case 0x4ED:
		Draw_Dialog_Frame(nullptr, true);              // 0x52FEC0
		Platform::Show_Window(dialog, 0);             // 0x7E1498; SW_HIDE
		OwnerDraw::SetNeedsControlImage(dialog, 1);   // 0x60F760
		return 0;
	default:
		return 0;
	}
}
