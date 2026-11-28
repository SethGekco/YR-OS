// The lobby's decoder of the option lines the other players send (wave
// 22a, lobby pass). Named by behavior (lobby/lobbydecode.h).

#include "lobby/lobbydecode.h"

#include "file/ccfileclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "ini/iniclass.h"
#include "ipx/ipxaddressclass.h"
#include "lobby/lobby.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "wol/accept.h"
#include "platform/wcsicmp.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/vectorclass.h"
#include "runtime/wstring.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/netsharechat.h"
#include "session/netsharelobby.h"
#include "session/netsharemarks.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ui.h"
#include "wol/channelusers.h"
#include "wol/eventsinks.h"
#include "wol/gamestart.h"
#include "wol/options.h"
#include "wol/packedtext.h"
#include "wol/playerrows.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

int NetShare::LastGameSpeed = -1;     // 0x8316EC
int NetShare::LastMoney = -1;         // 0x8316F0
int NetShare::LastUnitCount = -1;     // 0x8316F4
int NetShare::LastCampDifficulty = 1; // 0x8316F8
bool NetShare::LastShortGame = false;    // 0xAC11C3
bool NetShare::LastSWAllowed = false;    // 0xAC11C4
bool NetShare::LastBuildOffAlly = false; // 0xAC11C5
bool NetShare::LastMCVRedeploy = false;  // 0xAC11C6
bool NetShare::LastCrates = false;       // 0xAC11C7
int NetShare::QuietColorInUse = 0;       // 0xAC1178

namespace {

char const NetShareFile[] = "D:\\ra2mdpost\\netshare.cpp"; // 0x8317D8

// atol (0x7C9B72) of a token: its 32-bit value (the runtime's long).
int Number(char const * token)
{
	return static_cast<int>(std::atol(token));
}

// The next token of the line strtok (0x7C9CC2) is cutting.
char * Next(char const * delimiters)
{
	return std::strtok(nullptr, delimiters);
}

// The Internet lobby, else the LAN guest's (0xBD).
void * Internet_Or_Guest_Dialog()
{
	void * const dialog = UI::FindDialog(0xC9);
	return dialog != nullptr ? dialog : UI::FindDialog(0xBD);
}

// The narrow name (WideToCharRing, 0x7350C0) of a row's node: null for an
// empty row (the node's name is at its start, so the executable passes the
// node itself).
char const * Row_Name(NodeNameType const * node)
{
	return WideToCharRing(node != nullptr ? node->Name : nullptr);
}

// _stricmp (0x7C8D20) of a name and a row's narrow name: an empty row's
// (null) name is read through (FIX LobbyEmptyRowName, see
// Decode_Game_Options: it matches no one).
bool Is_Named(char const * name, char const * rowName)
{
	if constexpr (Fixes::Enabled) {
		if (rowName == nullptr) {
			return false;
		}
	}
	return Game_stricmp(name, rowName) == 0;
}

// The node of row `row` set at PlayerRowNodes[row] whatever the row: the
// observer row read as -1 stores it in the word before the rows, OwnRow
// (0xA8DA8C; here its low 32 bits, OwnRow not lying before the rows in
// this layout), a digit out of range past the rows (FIX LobbyRowNodeBound,
// see Decode_Game_Options: nothing stored outside 0 to 7).
void Set_Row_Node(int row, NodeNameType * node)
{
	if constexpr (Fixes::Enabled) {
		if (row < 0 || row >= 8) {
			return;
		}
	}
	if (row == -1) {
		SessionClass::Instance.OwnRow = static_cast<int>(reinterpret_cast<std::uintptr_t>(node)); // 0xA8DA8C
		return;
	}
	SessionClass::Instance.PlayerRowNodes[row] = node; // 0xA8DA90, unchecked
}

// The first row whose node has the name `name` (_wcsicmp 0x7DD0F8; empty
// rows passed over), -1 for none.
int Row_Of_Name(WideChar const * name)
{
	NodeNameType * const * const rows = SessionClass::Instance.PlayerRowNodes;
	for (int row = 0; row < 8; ++row) {
		if (rows[row] != nullptr && Platform_Wcsicmp(name, rows[row]->Name) == 0) {
			return row;
		}
	}
	return -1;
}

// wcslen (0x7CA405) of the session's map description.
std::size_t Description_Length()
{
	unsigned short const * const text = SessionClass::Instance.Config.MapDescription;
	std::size_t length = 0;
	while (length < sizeof SessionClass::Instance.Config.MapDescription / sizeof text[0] && text[length] != 0) {
		++length;
	}
	return length;
}

// wcscpy (0x7CA489) into the session's map description (0xA8B322): any
// length, on into the fields after it (FIX LobbyDescriptionBound, see
// Decode_Game_Options: cut to its 45 characters).
void Set_Description(WideChar const * text)
{
	unsigned short * const out = SessionClass::Instance.Config.MapDescription;
	std::size_t const room = sizeof SessionClass::Instance.Config.MapDescription / sizeof out[0];
	std::size_t i = 0;
	for (; (!Fixes::Enabled || i + 1 < room) && text[i] != 0; ++i) {
		out[i] = static_cast<unsigned short>(text[i]);
	}
	(void)room;
	out[i] = 0;
}

WideChar const * Description()
{
	return reinterpret_cast<WideChar const *>(SessionClass::Instance.Config.MapDescription);
}

// strcmp (in line) of the session's digest (+0x8AA, 0xA8BAE2) and `text`:
// strncpy 0x21 leaves no terminator for a digest that long, and the
// compare reads on into the next fields (FIX LobbyDigestBound, see
// Decode_Game_Options: no more than its 0x21 bytes).
bool Same_Digest(char const * text)
{
	char const * const digest = SessionClass::Instance.unknown_8AA;
	if constexpr (Fixes::Enabled) {
		std::size_t const length = strnlen(digest, sizeof SessionClass::Instance.unknown_8AA);
		return std::string(digest, length) == text;
	}
	return std::strcmp(digest, text) == 0;
}

// The computer slots' countries, starts and allies ("%d,%d,%d," each,
// sprintf 0x7C8EF4 into a 0x34-byte entry and strcat in line) into
// `text`, unbounded. The executable builds the two texts in stack
// buffers of 0xE0 (before, esp+0x2E4 from the frame's top) and 0x94 bytes
// (after, esp+0x378) that lie one after the other, so an after text of
// more than 147 characters runs on into the before text (the comparison
// then compares the overrun); Slots_Frame lays them out the same way.
// FIX LobbySlotsTextOverrun (see Decode_Game_Options) builds strings.
void Slots_Text(char * text)
{
	AISlotsStruct const & slots = SessionClass::Instance.Config.AISlots; // 0xA8B27C
	text[0] = 0;
	for (int slot = 0; slot < 8; ++slot) {
		char entry[0x34];
		std::sprintf(entry, "%d,%d,%d,", slots.Countries[slot], slots.Starts[slot],
			slots.Allies[slot]); // 0x8317F8; 0xA8B29C, 0xA8B2DC, 0xA8B2FC
		std::strcat(text, entry);
	}
}

std::string Slots_Text()
{
	char text[0x200];
	Slots_Text(text);
	return text;
}

// The two texts' stack buffers: the after text's 0x94 bytes right before
// the before text's 0xE0.
struct Slots_Frame
{
	char Bytes[0x94 + 0xE0];
	char * After() { return Bytes; }
	char * Before() { return Bytes + 0x94; }
};

// Slots 22, 23 and 29 of the game mode (MPGameModeClass vt_entry_58,
// vt_entry_5C and vt_entry_74; wave 22b declares their pointers): two of
// the line's tokens, the score lines, the rest of the line.
bool Mode_Campaign_Maps(MPGameModeClass * mode, int index, DynamicVectorClass<int> const & maps, char * first, char * second)
{
	return mode->vt_entry_58(index, maps, first, second);
}

bool Mode_Campaign_Scores(MPGameModeClass * mode, int first, int second, CampaignScoreType * scores)
{
	return mode->vt_entry_5C(first, second, scores);
}

void Mode_Campaign_Text(MPGameModeClass * mode, int digit, char * text)
{
	mode->vt_entry_74(digit, text);
}

// ---- The kinds of line (all of 0x5E3D10; split here by its branches).

// 'Z': the NAT options (any game mode).
void Decode_NAT(char * line, std::size_t length, char const * sender)
{
	Debug::Log("Decoding public OPTION_NAT\n"); // 0x8319AC; 0x4068E0
	switch (line[1]) {
	case '1':
		for (NodeNameType const * const node : SessionClass::Instance.PlayerRowNodes) { // 0xA8DA90
			if (!Is_Named(sender, Row_Name(node))) {
				continue;
			}
			// strcpy (in line) of the text after "Z1" and the state digit
			// into a stack buffer of no stated size: a string here. A line
			// of fewer than three characters is copied from past its end
			// (FIX LobbyShortLine: "").
			std::string const to = (!Fixes::Enabled || length >= 3) ? std::string(line + 3) : std::string();
			WOL::Register_Connection_State(sender, to.c_str(), line[2] - '0'); // 0x793930
		}
		break;
	case '2':
		WOL::Set_Player_Send_Port(sender, static_cast<unsigned short>(Number(line + 2))); // 0x793A10 (the low word, DX)
		break;
	case '3': {
		if (WOL::Is_Channel_Host()) { // 0x7930A0
			break;
		}
		void * const dialog = UI::FindDialog(0xC9);
		void * const label = Platform::Get_Dialog_Item(dialog, 0x71F); // 0x7E14A8
		if (label == nullptr) {
			break;
		}
		Platform::Show_Window(label, 1); // 0x7E1498, SW_SHOWNORMAL
		Platform::Show_Window(Platform::Get_Dialog_Item(dialog, 0x468), 0);
		WideChar const * const text = StringTable::LoadString("TXT_NAT_NO_PREVIEW", nullptr, NetShareFile, 0x52E); // 0x734E60
		Platform::Send_Message(label, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text)); // 0x7E14A4
		break;
	}
	default:
		break;
	}
}

// 'W': the random map's start points.
void Decode_Waypoints(char * line)
{
	Debug::Log("Saw Waypoint info [%s]\n", line); // 0x831980
	int width = 0;
	int height = 0;
	int startX = 0;
	int startY = 0;
	int count = 0;
	char * token = std::strtok(line + 1, ","); // 0x817F70
	if (token != nullptr) {
		width = Number(token);
	}
	if ((token = Next(",")) != nullptr) {
		height = Number(token);
	}
	if ((token = Next(",")) != nullptr) {
		startX = Number(token);
	}
	if ((token = Next(",")) != nullptr) {
		startY = Number(token);
	}
	if ((token = Next(",")) != nullptr) {
		count = Number(token);
	}
	// Four numbers a point; the executable leaves missing ones as its stack
	// held them, which is never seen: nothing is stored unless the last
	// token is there (strtok gives none after the first missing one).
	int pointX[8] = {};
	int pointY[8] = {};
	int cellX[8] = {};
	int cellY[8] = {};
	for (int i = 0; i < 8; ++i) {
		if ((token = Next(",")) != nullptr) {
			pointX[i] = Number(token);
		}
		if ((token = Next(",")) != nullptr) {
			pointY[i] = Number(token);
		}
		if ((token = Next(",")) != nullptr) {
			cellX[i] = Number(token);
		}
		if ((token = Next(",")) != nullptr) {
			cellY[i] = Number(token);
		}
	}
	ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230
	if (token == nullptr || scenario == nullptr) {
		return;
	}
	scenario->Width = width;                 // +0x1134
	scenario->Height = height;               // +0x1138
	scenario->StartX = startX;               // +0x112C
	scenario->StartY = startY;               // +0x1130
	scenario->NumberStartingPoints = count;  // +0x113C
	for (int i = 0; i < 8; ++i) {
		scenario->StartingPoints[i] = Point2D{pointX[i], pointY[i]}; // +0x1140
		// The two words of each number (its low 16 bits).
		scenario->HouseHomeCells[i] = CellStruct{static_cast<short>(cellX[i]), static_cast<short>(cellY[i])}; // +0x11C0
	}
	void * const dialog = Internet_Or_Guest_Dialog();
	if (dialog != nullptr) {
		Platform::Invalidate_Rect(dialog, nullptr, 0); // 0x7E149C
	}
}

// 'O': the observer row and its node.
void Decode_Observer_Row(char * line, std::size_t length)
{
	using namespace NetShare;
	void * const dialog = Internet_Or_Guest_Dialog();
	if (dialog == nullptr) {
		return;
	}
	SessionClass & session = SessionClass::Instance;
	int const row = line[1] == '8' ? -1 : line[1] - '0';
	bool const moved = row != ObserverRow; // 0x8316A4
	ObserverRow = row;
	if (moved) {
		ShowObserverRow(dialog); // 0x5EBA00
		// wcscpy (0x7CA489) of the widened text (CharToWideRing 0x735120,
		// up to 1,023 characters) into a 256-character stack buffer,
		// unbounded (FIX LobbyObserverNameBound: cut to the buffer); a line
		// of fewer than two characters is widened from past its end (FIX
		// LobbyShortLine: "").
		WideChar const * const wide = CharToWideRing((!Fixes::Enabled || length >= 2) ? line + 2 : "");
		WideChar name[0x100] = {};
		for (std::size_t i = 0; (!Fixes::Enabled || i + 1 < sizeof name / sizeof name[0]) && wide[i] != 0; ++i) {
			name[i] = wide[i];
		}
		if (name[0] != 0) {
			NodeNameType * node = nullptr;
			{
				WideWstring const code(name); // 0x7B66D0
				node = PlaceholderOfCode(code); // 0x5EDFC0
			} // 0x7B6760
			if (node == nullptr) {
				node = FindNode(name); // 0x5E8BF0
				if (node == nullptr) {
					return;
				}
			}
			bool observer = node == NodeNameType::OpenObserverSlot; // 0xAC11B4
			if (!observer && node != OpenSlot && node != ClosedSlot && node != WaitingSlot && node != EasyAISlot
				&& node != NormalAISlot && node != HardAISlot) { // 0xAC119C .. 0xAC11AC
				observer = node->SpectatorFlag == 0xFFFFFFFFu; // +0x6B
			}
			if (observer) {
				Set_Row_Node(ObserverRow, node);
				GDlgSupp::FillObserverCombo(dialog, GDlgSupp::ControlAId(ObserverRow)); // 0x4E3B00, 0x4E37D0
				Platform::Send_Message(Platform::Get_Dialog_Item(dialog, RowControlId(ObserverRow)), 0x4F1, 0, 1);
				int const colorId = GDlgSupp::ControlBId(ObserverRow); // 0x4E41D0
				GDlgSupp::FillRandomColorCombo(dialog, colorId); // 0x4E4770
				GDlgSupp::SelectColor(dialog, colorId, 8);       // 0x4E49A0
			} else {
				GDlgSupp::FillSideCombo(dialog, GDlgSupp::ControlAId(ObserverRow)); // 0x4E3A00
				Platform::Send_Message(Platform::Get_Dialog_Item(dialog, RowControlId(ObserverRow)), 0x4F1, 0, 0);
				int const colorId = GDlgSupp::ControlBId(ObserverRow);
				GDlgSupp::FillColorCombo(dialog, colorId); // 0x4E45A0
				GDlgSupp::SelectColor(dialog, colorId, -2);
			}
			Set_Row_Node(ObserverRow, node);
		}
	}
	int const now = ObserverRow;
	if (now >= 0 && now != session.OwnRow) { // 0xA8DA8C
		EnableRow(dialog, now, false); // 0x5E9E70
	}
}

// 'C': the co-operative campaign.
void Decode_Campaign(char * line, char const * text)
{
	std::size_t const length = std::strlen(text);
	if (length < 2) {
		return;
	}
	Debug::Log("@@@@ Decoding cooperative campaign game options %s\n", text); // 0x83194C
	if (line[1] != '0') {
		for (int index = 0; index <= MPGameModeClass::ModeCount(); ++index) { // 0x5D5ED0, asked each round
			MPGameModeClass * const mode = MPGameModeClass::Get(index); // 0x5D5F30 (asked three times, the same answer)
			if (mode == nullptr) {
				continue;
			}
			Debug::Log("Handling Campaign info for Mode %d: %s\n", index, WideToCharRing(mode->UIName.PeekBuffer())); // 0x8318FC
			if (length < 3) {
				return;
			}
			Mode_Campaign_Text(mode, line[1] - '0', line + 2); // slot 29 (+0x74)
		}
		return;
	}
	int map = -1;
	int second = 0;
	int third = 0;
	// The two score lines handed to slot 23 (0xE0 bytes on the stack); the
	// executable sets only the eight numbers the line gives, the rest is
	// whatever its stack held: zeros here.
	CampaignScoreType scores[2] = {};
	DynamicVectorClass<int> maps; // made in line: capacity 0, growth 10
	char * token = std::strtok(line + 2, ","); // 0x817F70
	if (token != nullptr) {
		map = Number(token);
	}
	if ((token = Next(",")) != nullptr) {
		second = Number(token);
	}
	if ((token = Next(",")) != nullptr) {
		third = Number(token);
	}
	int * const numbers[8] = {
		&scores[1].Kills[0], &scores[1].Built[0], &scores[1].Lost[0], &scores[1].Score[0],
		&scores[0].Kills[0], &scores[0].Built[0], &scores[0].Lost[0], &scores[0].Score[0],
	};
	for (int * const number : numbers) {
		if ((token = Next(",")) != nullptr) {
			*number = Number(token);
		}
	}
	for (int i = 0; i < 10; ++i) {
		token = Next(",");
		if (token == nullptr) {
			break;
		}
		int const value = Number(token);
		if (value < 0) {
			break;
		}
		maps.AddItem(value); // in line; dropped when the vector cannot grow
	}
	char * const first = Next(",");
	char * const last = Next(",");
	if (first == nullptr || last == nullptr) {
		return; // the copy freed, the vector destroyed (in line)
	}
	for (int index = 0; index <= MPGameModeClass::ModeCount(); ++index) {
		MPGameModeClass * const mode = MPGameModeClass::Get(index); // asked four times, the same answer
		if (mode == nullptr) {
			continue;
		}
		Debug::Log("Setting Campaign info for Mode %d: %s\n", index, WideToCharRing(mode->UIName.PeekBuffer())); // 0x831924
		// The list goes by value (DynamicVectorClass's copy constructor
		// 0x4779E0); the slot destroys its copy.
		if (Mode_Campaign_Maps(mode, map, maps, first, last)) { // slot 22 (+0x58)
			Mode_Campaign_Scores(mode, second, third, scores); // slot 23 (+0x5C)
		}
	}
}

// 'L': the host's rows; this player's row found again.
void Decode_Rows(char const * text)
{
	using namespace NetShare;
	SessionClass & session = SessionClass::Instance;
	// The caller's text (not the copy) past the 'L', widened.
	WideWstring rows; // the executable leaves it unconstructed (FromNarrow does not free)
	{
		Wstring const narrow(text + 1); // 0x7B4630
		rows.FromNarrow(narrow);        // 0x7B7ED0
	} // 0x7B46F0
	Apply_Rows_Text(rows.PeekBuffer()); // 0x7B7100; 0x5E8EA0
	void * const dialog = UI::FindDialog(0xC9);
	if (dialog == nullptr) {
		return;
	}
	if (NodeNameType::Array.Count == 0) { // 0xA8DA84
		WOL::Leave_Full_Channel(dialog); // 0x791AA0
		return;
	}
	int const row = Row_Of_Name(NodeNameType::Array.Items[0]->Name); // 0xA8DA78
	if (row == -1) {
		WOL::Leave_Full_Channel(dialog);
		return;
	}
	if (row == session.OwnRow) {
		return;
	}
	int const sideId = GDlgSupp::ControlAId(row); // 0x4E37D0
	int const nameId = RowControlId(row);         // in line: 0x411 + row
	if (session.PlayerRowNodes[row]->SpectatorFlag == 0xFFFFFFFFu) { // +0x6B
		GDlgSupp::FillObserverCombo(dialog, sideId); // 0x4E3B00
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, nameId), 0x4F1, 0, 1);
		int const colorId = GDlgSupp::ControlBId(row);
		GDlgSupp::FillRandomColorCombo(dialog, colorId); // 0x4E4770
		GDlgSupp::SelectColor(dialog, colorId, 8);       // 0x4E49A0
		GDlgSupp::FillRandomStartCombo(dialog, GDlgSupp::ControlCId(row)); // 0x4E5260, 0x4E4E60
		GDlgSupp::FillNoTeamCombo(dialog, GDlgSupp::ControlDId(row));      // 0x4E5CB0, 0x4E5940
	} else {
		// ControlAId is asked again here (the same answer).
		MPGameModeClass * const mode = session.MPGameMode; // 0xA8B23C
		if (mode != nullptr && !mode->vt_entry_04()) { // slot 1
			GDlgSupp::FillSideCombo(dialog, sideId); // 0x4E3A00
		}
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, nameId), 0x4F1, 0, 0);
		int const colorId = GDlgSupp::ControlBId(row);
		GDlgSupp::FillColorCombo(dialog, colorId); // 0x4E45A0
		GDlgSupp::SelectColor(dialog, colorId, -2);
		GDlgSupp::FillStartCombo(dialog, GDlgSupp::ControlCId(row)); // 0x4E50C0
		GDlgSupp::FillTeamCombo(dialog, GDlgSupp::ControlDId(row));  // 0x4E5B60
	}
	int const own = NodeNameType::Array.Count == 0 ? -1 : Row_Of_Name(NodeNameType::Array.Items[0]->Name);
	session.OwnRow = own;
	for (int other = 0; other < 8; ++other) {
		Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, RowControlId(other)), 0); // 0x7E14A0
		EnableRow(dialog, other, false); // 0x5E9E70
	}
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, RowControlId(own)), 1);
	EnableRow(dialog, own, true);
	GDlgSupp::SelectPlayerSide(dialog, session.OwnRow);  // 0x4E3CE0
	GDlgSupp::SelectPlayerColor(dialog, session.OwnRow); // 0x4E48E0
	GDlgSupp::SelectPlayerStart(dialog, session.OwnRow); // 0x4E53D0
	GDlgSupp::SelectPlayerTeam(dialog, session.OwnRow);  // 0x4E5E20
} // the wide rows text destroyed (0x7B6760)

// 'P': the players' pings (Internet games).
void Decode_Pings(char * line, std::size_t length)
{
	Debug::Log("Got Ping game options string. %s\n", line); // 0x8318D8
	if (SessionClass::Instance.GameMode != 4) {
		return;
	}
	// A line of fewer than three characters is read from past its end
	// (FIX LobbyShortLine: no entries).
	char const * cursor = (!Fixes::Enabled || length >= 3) ? line + 3 : "";
	if constexpr (Fixes::Enabled) {
		while (*cursor != 0) {
			// (FIX LobbyPingBuffers, see Decode_Game_Options: strings
			// instead of the executable's unbounded stack buffers.)
			std::string name;
			while (*cursor != 0 && *cursor != ',') {
				name += *cursor++;
			}
			if (*cursor != 0) {
				++cursor;
			}
			std::string ping;
			while (*cursor != 0 && *cursor != ',') {
				ping += *cursor++;
			}
			int const value = Number(ping.c_str());
			if (*cursor != 0) {
				++cursor;
			}
			WOL::Got_Ping(name.c_str(), value); // 0x7A0EA0
		}
		return;
	}
	// The name and the ping go through stack buffers of 0x20 (esp+0x324)
	// and 0x88 bytes (esp+0x3AC, right before the name's), unbounded: a
	// ping text longer than 0x88 bytes runs on into the name.
	char frame[0x88 + 0x20];
	char * const ping = frame;
	char * const name = frame + 0x88;
	while (*cursor != 0) {
		int at = 0;
		while (*cursor != 0 && *cursor != ',') {
			name[at++] = *cursor++;
		}
		name[at] = 0;
		if (*cursor != 0) {
			++cursor;
		}
		at = 0;
		while (*cursor != 0 && *cursor != ',') {
			ping[at++] = *cursor++;
		}
		ping[at] = 0;
		int const value = Number(ping); // 0x7C9B72
		if (*cursor != 0) {
			++cursor;
		}
		WOL::Got_Ping(name, value); // 0x7A0EA0
	}
}

// The scenario the options name is not the one this computer had: the
// session's maps searched before (in Decode_Options); here the accept
// button, the answer to the host and the preview.
void Not_Same_Scenario(bool found, int top)
{
	using namespace NetShare;
	SessionClass & session = SessionClass::Instance;
	Debug::Log("Not same scenario...\n"); // 0x831880
	char const * answer = "K0"; // 0x83186C
	// +0x8D0: set, a map that is not here cannot be sent.
	if (!session.unknown_8D0 || found || Game_stricmp(session.ScenarioFilename, "RandMap.Sed") == 0) { // 0x82BC30
		HaveScenario = true; // 0xAC11C2
		Platform::Enable_Window(Platform::Get_Dialog_Item(NetShare::Lobby_Dialog(), 0x59F), 1);
		Platform::Invalidate_Rect(Platform::Get_Dialog_Item(NetShare::Lobby_Dialog(), 0x59F), nullptr, 0);
		answer = "K1"; // 0x83184C
		if (!session.unknown_8D0 && !found && Game_stricmp(session.ScenarioFilename, "RandMap.Sed") != 0) {
			if (NetShare::Lobby_Dialog() != nullptr) {
				WideChar const * const format = StringTable::LoadString("GUI:JoinerMapTransfer", nullptr, NetShareFile, 0x824);
				Print_To_Chat_Output(-1, format, Description()); // 0x5E2700
			}
			answer = "K2"; // 0x831850
		}
	} else {
		if (NetShare::Lobby_Dialog() != nullptr) {
			WideChar const * const format = StringTable::LoadString("GUI:JoinerNoMap", nullptr, NetShareFile, 0x814);
			Print_To_Chat_Output(-1, format, Description());
		}
		HaveScenario = false;
		Platform::Enable_Window(Platform::Get_Dialog_Item(NetShare::Lobby_Dialog(), 0x59F), 0);
		Platform::Invalidate_Rect(Platform::Get_Dialog_Item(NetShare::Lobby_Dialog(), 0x59F), nullptr, 0);
	}
	Send_Public_Game_Options(answer); // 0x5E3720 (the text in ECX)
	Fetch_Preview(NetShare::Lobby_Dialog()); // 0x5E74E0
	// The start positions open: the most players, or for a mode whose slot
	// 1 says so the scenario's co-operative human starts when fewer.
	int open = session.ScenarioMaxPlayers; // 0xA8BB0C
	MPGameModeClass * const mode = session.MPGameMode;
	if (mode != nullptr && mode->vt_entry_04()) {
		// ScenarioClass::Instance is read through unchecked (FIX
		// LobbyNoScenario: no scenario counts as no fewer starts).
		ScenarioClass const * const scenario = ScenarioClass::Instance;
		if ((!Fixes::Enabled || scenario != nullptr) && scenario->NumCoopHumanStartSpots <= open) { // +0x11E4
			open = scenario->NumCoopHumanStartSpots;
		}
	}
	GDlgSupp::ResetStartChoices(open); // 0x4E4FC0
	if (top == 0xBD || top == 0xC9) {
		GDlgSupp::FillStartCombos(UI::GetTopDialog()); // 0x4E5310; 0x775B10
		GDlgSupp::FillTeamCombos(UI::GetTopDialog());  // 0x4E5D60
		ResetRowTeams(-1); // 0x5EE510
	}
}

// Any other line: the full options line. Answers whether the scenario
// differs (Decode_Game_Options' answer).
bool Decode_Options(char * line, char const * text)
{
	bool changed = false;
	using namespace NetShare;
	SessionClass & session = SessionClass::Instance;
	GameOptionsType & config = session.Config;
	GameOptionsClass & options = GameOptionsClass::Instance; // 0xA8EB60
	// NetShare::Lobby_Dialog (0x5E26C0) stands for the four look-ups the
	// executable repeats in line at each use.
	int const top = UI::GetTopDialogValue(); // 0x775B20
	if (top != 0xBC && top != 0xBD) {
		Platform::Send_Dialog_Item_Message(NetShare::Lobby_Dialog(), 0x53E, 0x49D, 0, 1); // 0x7E1490: the list's drawing held
	}
	Debug::Log("Decoding game options %s\n", text); // 0x8318BC
	char * token = std::strtok(line, ","); // 0x817F70
	if (token != nullptr) {
		Unsorted::Seed = Number(token); // 0xA8ED94
	}
	if ((token = Next(",")) != nullptr) {
		options.GameSpeed = Number(token); // 0xA8EB60
	}
	if ((token = Next(",")) != nullptr) {
		config.GameSpeed = Number(token); // 0xA8B268
	}
	if ((token = Next(",")) != nullptr) {
		config.Money = Number(token); // 0xA8B25C
	}
	if ((token = Next(",")) != nullptr) {
		config.UnitCount = Number(token); // 0xA8B270
	}
	if ((token = Next(",")) != nullptr) {
		config.ShortGame = Number(token) != 0; // 0xA8B262
	}
	if ((token = Next(",")) != nullptr) {
		config.SWAllowed = Number(token) != 0; // 0xA8B263
	}
	if ((token = Next(",")) != nullptr) {
		config.BuildOffAlly = Number(token) != 0; // 0xA8B264
	}
	if ((token = Next(",")) != nullptr) {
		config.MCVRedeploy = std::atoi(token) != 0; // 0x7C9BFD; 0xA8B320
	}
	if ((token = Next(",")) != nullptr) {
		config.Crates = std::atoi(token) != 0; // 0xA8B261
	}
	if ((token = Next(",")) != nullptr) {
		config.MPModeIndex = Number(token); // 0xA8B250
	}
	if ((token = Next(",")) == nullptr) {
		// Quirk kept: the player list's drawing stays held.
		return false;
	}
	options.CampDifficulty = Number(token); // 0xA8EB68
	bool same = true;

	// The map's description: none in a matched online game, else the
	// token's 7-bit packed wide text unpacked.
	char * const packed = Next(",");
	WideWstring description;
	if (session.GameMode == 4 && WOL::Is_Quick_Match()) { // 0x77CF40
		static WideChar const empty[1] = {0}; // 0x887734
		description = WideWstring(empty); // 0x7B66D0, then copied (0x7B6720)
	} else {
		Wstring const narrow(packed); // 0x7B4630
		description = WOL::Wide_From_Packed(narrow); // 0x7B83E0, then copied
	}

	int const oldMaxPlayers = session.ScenarioMaxPlayers; // 0xA8BB0C
	if ((token = Next(",")) != nullptr) {
		session.ScenarioMaxPlayers = std::atoi(token);
		if (session.ScenarioMaxPlayers != oldMaxPlayers) {
			same = false;
		}
	}
	bool const oldFixed = session.unknown_8D0; // +0x8D0  0xA8BB08
	if ((token = Next(",")) != nullptr) {
		session.unknown_8D0 = std::atoi(token) != 0;
		if (session.unknown_8D0 != oldFixed) {
			same = false;
		}
	}
	int const oldSize = session.unknown_8CC; // +0x8CC  0xA8BB04, the map file's size
	if ((token = Next(",")) != nullptr) {
		session.unknown_8CC = std::atoi(token);
		if (session.unknown_8CC != oldSize) {
			same = false;
		}
	}
	if ((token = Next(",")) != nullptr) {
		if (Game_stricmp(session.ScenarioFilename, token) != 0) { // 0xA8B8E0
			same = false;
		}
		std::strncpy(session.ScenarioFilename, token, sizeof session.ScenarioFilename); // 0x7C91D0, 0x202
		// strcpy (in line) into the scenario's file name, unbounded (a
		// name of 0x202 bytes is left unterminated by strncpy and read on),
		// through ScenarioClass::Instance unchecked.
		ScenarioClass * const scenario = ScenarioClass::Instance;
		if constexpr (Fixes::Enabled) {
			if (scenario != nullptr) { // FIX LobbyNoScenario
				// FIX LobbyScenarioNameBound
				std::size_t const length = strnlen(session.ScenarioFilename, sizeof session.ScenarioFilename);
				std::size_t const cut = length < sizeof scenario->FileName ? length : sizeof scenario->FileName - 1;
				std::memcpy(scenario->FileName, session.ScenarioFilename, cut); // +0x125C
				scenario->FileName[cut] = 0;
			}
		} else {
			std::strcpy(scenario->FileName, session.ScenarioFilename); // +0x125C
		}
	}
	char * const digest = Next(":"); // 0x8318B8
	if (digest != nullptr) {
		if (!Same_Digest(digest)) {
			same = false;
		}
		std::strncpy(session.unknown_8AA, digest, sizeof session.unknown_8AA); // 0x21
	}
	MPGameModeClass * mode = MPGameModeClass::Get(config.MPModeIndex); // 0x5D5F30 (ECX)
	if (mode != session.MPGameMode) {
		same = false;
	}
	if (top == 0xBD || top == 0xC9) {
		Change_Row_Count(NetShare::Lobby_Dialog(), oldMaxPlayers, session.ScenarioMaxPlayers, mode); // 0x5EBDD0
	}

	// The map looked up among the session's maps by name, then by file
	// size and digest (the map file's [Digest] 1=); its description taken.
	bool found = true;
	if (!same || Description_Length() == 0) {
		found = false;
		same = false;
		DynamicVectorClass< ::MultiMission *> const & maps = session.MultiMission; // 0xA8B8C8
		for (int i = 0; i < maps.Count; ++i) { // 0xA8B8D8, read each round
			::MultiMission const * const map = maps.Items[i]; // 0xA8B8CC
			if (Game_stricmp(session.ScenarioFilename, map->FileName) != 0) { // +0x58
				continue;
			}
			CCFileClass file(map->FileName); // 0x4739F0
			if (!file.Exists(false) || file.GetFileSize() != session.unknown_8CC) { // 0x473C50, 0x473C00
				continue;
			}
			INIClass ini; // made in line
			ini.Load(file, false); // 0x525A10
			char sent[0x20];
			ini.ReadString("Digest", "1", "No digest here mate. Nope.", sent, sizeof sent); // 0x528A10; 0x81BFE0, 0x831898, 0x83189C
			if (session.unknown_8AA[0] == 0 || Same_Digest(sent)) {
				Set_Description(map->Description); // +0x00
				found = true;
			}
		} // ~INIClass 0x5256F0; the file's destructors 0x43AE50, 0x431B80
		if (!found && description.Length() > 0) { // 0x7B71B0
			Set_Description(description.PeekBuffer()); // 0x7B7100
		}
		if (session.MPGameMode != nullptr) {
			session.MPGameMode->vt_entry_24(); // slot 9 (+0x24)
		}
	}

	mode = MPGameModeClass::Get(config.MPModeIndex);
	if (mode != session.MPGameMode) {
		if (session.MPGameMode != nullptr) {
			session.MPGameMode->vt_entry_9C(); // slot 39 (+0x9C)
		}
		if (mode != nullptr) {
			mode->vt_entry_20(); // slot 8 (+0x20)
		}
	}
	session.MPGameMode = mode;
	if (mode != nullptr && !same) {
		mode->UnfixAlliances(); // slot 31 (+0x7C)
		EnableTeamCombos();     // 0x5EE3A0
	}
	void * const dialog = NetShare::Lobby_Dialog();
	if (mode != nullptr) {
		Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x6EC), 0x4B2, 0,
			reinterpret_cast<std::intptr_t>(mode->UIName.PeekBuffer())); // +0x20; 0x7B7140
	}
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5A8), 0x4B2, 0,
		reinterpret_cast<std::intptr_t>(Description()));
	// Written through ScenarioClass::Instance unchecked (FIX
	// LobbyNoScenario: a null scenario is skipped).
	if (!Fixes::Enabled || ScenarioClass::Instance != nullptr) {
		ScenarioClass::Instance->TechLevel = -1; // +0x1254
	}
	Unsorted::CurrentFrame = 0; // 0xA8ED84
	session.CommProtocol = 2;   // 0xA8B24C
	if (oldFixed != session.unknown_8D0 || oldSize != session.unknown_8CC) {
		same = false;
	}
	if (!same) {
		Not_Same_Scenario(found, top);
	}

	if (digest == nullptr) {
		Print_To_Chat_Output(-1, u"Gameopt parse failed"); // 0x831820
	}

	// The players: "name,country,colour,start,team,%X,%X,%X" each, up to
	// "@". The first hex word is read into one local for the whole loop
	// (zeroed once: a word that does not scan keeps the one before); the
	// other two into locals the executable never sets (zero here).
	unsigned address = 0;
	unsigned firewall = 0;
	unsigned word = 0;
	for (char * name = Next(",:"); name != nullptr; name = Next(",:")) { // 0x83181C
		if (std::strcmp(name, "@") == 0) { // 0x831818
			break;
		}
		if ((token = Next(",:")) == nullptr) {
			break;
		}
		int const country = Number(token);
		if ((token = Next(",:")) == nullptr) {
			break;
		}
		int const color = Number(token);
		if ((token = Next(",:")) == nullptr) {
			break;
		}
		int const start = Number(token);
		if ((token = Next(",:")) == nullptr) {
			break;
		}
		int const team = Number(token);
		if ((token = Next(",:")) == nullptr) {
			break;
		}
		std::sscanf(token, "%X", &address); // 0x7CA530; 0x825BD0
		int row = 8;
		if (address != 0 && session.GameMode == 4) {
			for (row = 0; row < 8; ++row) {
				if (Is_Named(name, Row_Name(session.PlayerRowNodes[row]))) {
					break;
				}
			}
			if (row < 8) {
				// The player's address: the word as the first four node
				// bytes, the rest and the network zero, port 0.
				unsigned char const network[4] = {};
				unsigned char node[6] = {};
				std::memcpy(node, &address, sizeof address);
				session.unknown_2994[row].Set(network, node, 0); // 0xA8DBCC + 12 * row; 0x53ED20
				if ((token = Next(",:")) != nullptr) {
					std::sscanf(token, "%X", &firewall);
					session.PlayerFirewall[row] = firewall; // 0xA8DC2C
					if ((token = Next(",:")) != nullptr) {
						std::sscanf(token, "%X", &word);
						session.unknown_2FF8[row] = static_cast<int>(word); // 0xA8E230
					}
				}
			}
		}
		if (row == 8) {
			Next(",:");
			Next(",:");
		}
		// This player's colour taken from the host. Quirk kept: the flag is
		// set just before it is tested, so TXT_COLOR_IN_USE never shows.
		QuietColorInUse = 1; // 0xAC1178
		if (Game_stricmp(name, session.Handle) == 0 && color != session.Color) { // 0xA8B380; 0xA8B3B4
			if (QuietColorInUse == 0) {
				Print_To_Chat_Output(-1, StringTable::LoadString("TXT_COLOR_IN_USE", nullptr, NetShareFile, 0x8B6));
			}
			session.Color = color;
		}
		if (Game_stricmp(name, session.Handle) == 0) {
			QuietColorInUse = 0;
		}
		bool applied = false;
		if (WOL::Chat != nullptr) { // 0xAC116C
			{
				Wstring const wolName(name); // 0x7B4630
				applied = WOL::Apply_Player_Options(&wolName, country, color, start, team); // 0x77ED00
			} // 0x7B46F0
			// Quirk kept: the chat object is asked for again; gone, the
			// LAN's function answers.
			if (!applied && WOL::Chat == nullptr) {
				applied = Apply_Player_Options(name, country, color, start, team); // 0x5DBF50
			}
		} else {
			applied = Apply_Player_Options(name, country, color, start, team);
		}
		if (applied) {
			changed = true;
		}
	}

	// The computer slots: difficulty, country, colour, start and ally each.
	Slots_Frame frame;
	std::string before;
	if constexpr (Fixes::Enabled) {
		before = Slots_Text(); // FIX LobbySlotsTextOverrun
	} else {
		Slots_Text(frame.Before());
	}
	AISlotsStruct & slots = config.AISlots; // 0xA8B27C
	int players = 0;
	for (int slot = 0; slot < 8; ++slot) {
		if ((token = Next(",:")) == nullptr) {
			break;
		}
		slots.Difficulties[slot] = Number(token);
		if ((token = Next(",:")) == nullptr) {
			break;
		}
		slots.Countries[slot] = Number(token);
		if ((token = Next(",:")) == nullptr) {
			break;
		}
		slots.Colors[slot] = Number(token);
		if (slots.Countries[slot] != -1) {
			++players;
		}
		if ((token = Next(",:")) == nullptr) {
			break;
		}
		slots.Starts[slot] = Number(token);
		if ((token = Next(",:")) == nullptr) {
			break;
		}
		slots.Allies[slot] = Number(token);
	}
	config.AIPlayers = players; // 0xA8B274
	if constexpr (Fixes::Enabled) {
		if (Slots_Text() != before) { // FIX LobbySlotsTextOverrun
			changed = true;
		}
	} else {
		Slots_Text(frame.After()); // runs on into the before text past 0x93 characters
		if (std::strcmp(frame.After(), frame.Before()) != 0) {
			changed = true;
		}
	}
	// (The copy is freed here, 0x7C93E8.)

	if (!(session.GameMode == 4 && WOL::Is_Quick_Match())) { // 0x77CF40
		Show_Game_Options(NetShare::Lobby_Dialog(), false); // 0x5E3010
	}
	// The options as last applied (game speed is the session's, +0x30).
	if (LastGameSpeed != config.GameSpeed || LastMoney != config.Money || LastUnitCount != config.UnitCount
		|| LastShortGame != config.ShortGame || LastSWAllowed != config.SWAllowed
		|| LastBuildOffAlly != config.BuildOffAlly || LastMCVRedeploy != config.MCVRedeploy
		|| LastCrates != config.Crates || LastCampDifficulty != options.CampDifficulty) {
		changed = true;
	}
	if (!same || changed) {
		Withdraw_Accept(); // 0x5E3AB0
	}
	if (top != 0xBC && top != 0xBD) {
		Platform::Send_Dialog_Item_Message(NetShare::Lobby_Dialog(), 0x53E, 0x49D, 0, 0); // the list drawn again
	}
	if (WOL::Chat != nullptr) {
		WOL::Refresh_Lobby_Lists_Plain(); // 0x785360
	} else {
		Refresh_Player_List_Jump(); // 0x5DAFD0: "xor cl, cl; jmp 0x5DAFE0", Refresh_Player_List(false)
	}
	LastGameSpeed = config.GameSpeed;
	LastMoney = config.Money;
	LastUnitCount = config.UnitCount;
	LastShortGame = config.ShortGame;
	LastSWAllowed = config.SWAllowed;
	LastBuildOffAlly = config.BuildOffAlly;
	LastMCVRedeploy = config.MCVRedeploy;
	LastCrates = config.Crates;
	LastCampDifficulty = options.CampDifficulty;
	return !same; // the description destroyed (0x7B6760)
}

} // namespace

// gamemd 0x5E3D10 NetShare::Decode_Game_Options(char const *, char const *) (?)
bool NetShare::Decode_Game_Options(char const * text, char const * sender)
{
	SessionClass & session = SessionClass::Instance;
	// The fixes of this function's branches (the helpers above):
	// FIX LobbyEmptyRowName: the executable's _stricmp reads an empty row's
	// null name; this matches no one with it.
	// FIX LobbyRowNodeBound: the executable stores a row's node at
	// PlayerRowNodes[row] whatever the row (-1 in OwnRow before the rows, a
	// digit out of range past them); this stores nothing outside 0 to 7.
	// FIX LobbyDescriptionBound: the executable's wcscpy writes a map
	// description of any length on past MapDescription's 45 units into the
	// fields after it; this cuts it there.
	// FIX LobbyDigestBound: the executable compares the session's digest on
	// past its 0x21 bytes (strncpy leaves a long one unterminated); this
	// reads no more than them.
	// FIX LobbySlotsTextOverrun: the executable builds the computer slots'
	// texts unbounded in stack buffers of 0xE0 and 0x94 bytes (the second
	// runs on into the first, and past both for longer texts); this builds
	// strings.
	// FIX LobbyShortLine: the executable reads a line shorter than its
	// fixed start ('Z1', 'O', 'P' lines) from past its end (heap bytes of
	// the copy); this takes an empty text.
	// FIX LobbyObserverNameBound: the executable's wcscpy copies the
	// observer's widened name (up to 1,023 characters) into a
	// 256-character stack buffer unbounded; this cuts it there.
	// FIX LobbyPingBuffers: the executable copies the ping lines' names and
	// pings into stack buffers of 0x20 and 0x88 bytes unbounded; this uses
	// strings.
	// FIX LobbyNoScenario: the executable reads and writes through
	// ScenarioClass::Instance unchecked; this skips a null scenario (and
	// takes it as no fewer starts).
	// FIX LobbyScenarioNameBound: the executable strcpy's the scenario's
	// name (0x202 bytes, unterminated when that long) into the scenario's
	// 0x104-byte FileName unbounded; this cuts it there.
	// _strdup (0x7D5408): strtok cuts the copy; freed (0x7C93E8) on the way
	// out.
	std::string copy(text);
	char * const line = copy.data();
	std::size_t const length = copy.size();
	if (line[0] == 'Z') {
		Decode_NAT(line, length, sender);
		return false;
	}
	if (session.GameMode == 4 && (WOL::ChatMuted || WOL::GamePhase != 0)) { // 0xB77DC1, 0xB77E28
		return false;
	}
	switch (line[0]) {
	case 'W':
		Decode_Waypoints(line);
		return false;
	case 'O':
		Decode_Observer_Row(line, length);
		return false;
	case 'A': {
		int const accepted = Number(line + 1);
		if (WOL::Chat != nullptr) { // 0xAC116C
			Wstring const name(sender); // 0x7B4630
			WOL::Set_User_Accepted(&name, accepted); // 0x77E900
		} else {
			Set_Accepted(sender, accepted); // 0x5DBE20
		}
		return false;
	}
	case 'C':
		Decode_Campaign(line, text);
		return false;
	case 'L':
		Decode_Rows(text);
		return false;
	case 'G':
		if (UI::FindDialog(0xC9) != nullptr) {
			session.unknown_2878 = true; // +0x2878  0xA8DAB0
			if (WOL::Chat != nullptr) {
				WOL::Ask_Guest_To_Accept(); // 0x7A2750
			} else {
				NetShare::Ask_Guest_To_Accept(); // 0x5E2340
			}
		}
		return false;
	case 'K':
		if (UI::FindDialog(0xC2) != nullptr || UI::FindDialog(0xBC) != nullptr) {
			SetMapStatus(sender, line[1] == '1' ? 1 : line[1] == '2' ? 2 : 0); // 0x5E39C0
		}
		return false;
	case 'P':
		Decode_Pings(line, length);
		return false;
	default:
		break;
	}

	return Decode_Options(line, text);
}
