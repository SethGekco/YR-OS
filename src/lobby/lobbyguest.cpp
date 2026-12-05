// The LAN lobby's guest dialog (0xBD) and its helpers (lobby/lobby.h,
// lobby/lobbypackets.h), wave 22b, middle range. Named by behavior.

#include "lobby/lobby.h"
#include "lobby/lobbypackets.h"

#include "game/game.h"
#include "game/globals.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/modemlobby.h"
#include "mapseed/rmgcells.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/dialogcontrol.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "runtime/wstring.h"
#include "scenario/previewclass.h"
#include "session/framecrc.h"
#include "session/globalpackettype.h"
#include "session/multimission.h"
#include "session/netsharechat.h"
#include "session/netsharelobby.h"
#include "session/netsharequery.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/progressscreenclass.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "wol/setupprocs.h"
#include "wol/waitdialog.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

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

// wcscpy (0x7CA489) of `text` into `out`, bounded here by `capacity`
// characters with the NUL (the executable's copy is not).
void Copy_Wide(WideChar * out, std::size_t capacity, WideChar const * text)
{
	std::size_t i = 0;
	for (; i + 1 < capacity && text[i] != 0; ++i) {
		out[i] = text[i];
	}
	out[i] = 0;
}

// strcpy (in line) of `text` into the `capacity` bytes at `out`; bounded
// here (the executable's copy is not): a text that does not fit loses its
// end and keeps its terminator.
void Copy_Narrow(unsigned char * out, std::size_t capacity, char const * text)
{
	std::size_t length = std::strlen(text) + 1;
	if (length > capacity) {
		length = capacity;
		out[capacity - 1] = 0;
		std::memcpy(out, text, length - 1);
		return;
	}
	std::memcpy(out, text, length);
}

} // namespace

// gamemd 0x5EA180 NetShare::Enable_Name_Row(HWND, int) (?)
void NetShare::Enable_Name_Row(void * dialog, int row)
{
	// The eight name combos and their rows disabled, then the one of `row`
	// (RowControlId in line: 0x411 + row, -1 outside 0..7) and its row
	// enabled.
	for (int i = 0; i < 8; ++i) {
		Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x411 + i), 0); // 0x7E14A8, 0x7E14A0
		EnableRow(dialog, i, false); // 0x5E9E70
	}
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, RowControlId(row)), 1);
	EnableRow(dialog, row, true);
}

// gamemd 0x5EDD00 NetShare::Fit_Chat_Text(HWND) (?)
WideWstring NetShare::Fit_Chat_Text(void * edit)
{
	WideWstring text; // 0x7B66C0
	OwnerDraw::Get_Window_Wide_Text(edit, &text); // 0x623EA0
	// The longest line: 120 characters of a text that narrows (no
	// character above 0xFF); else one less than the index of the first
	// character above 0x100 (quirk kept: 0x100 itself passes this scan,
	// and a text of such characters only ends at its length less one),
	// at least 40. Quirk kept (unsigned): a text that begins with such a
	// character gives 0 - 1, which is above 40 and above every length, so
	// it is not cut at all.
	unsigned limit = 0x78;
	if (!text.IsNarrowable()) { // 0x7B7D90
		limit = 0;
		while (limit < text.Length() && text.GetChar(limit) <= 0x100) { // 0x7B71B0, 0x7B7180
			++limit;
		}
		--limit;
		if (limit <= 0x28) {
			limit = 0x28;
		}
	}
	if (limit < text.Length()) {
		text.Resize(limit); // 0x7B78D0
		Platform::Send_Message(edit, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text.PeekBuffer())); // 0x7E14A4; 0x7B7140
	}
	WideWstring const breaks(u"\n\r"); // 0x831D9C; 0x7B66D0
	text.TrimTrailingCharacters(breaks); // 0x7B6F40
	return text; // 0x7B6720 into the answer, then both destroyed (0x7B6760)
}

// gamemd 0x5DE360 NetShare::Send_Chat_Line(HWND, int, int) (?)
void NetShare::Send_Chat_Line(void * dialog, int color, int packetColor)
{
	// The chat box's text (message 0x4B3, at most 111 characters) taken
	// and the box emptied; the dialog repainted (InvalidateRect with
	// erase).
	WideChar text[0x70];
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x540), 0x4B3, 0x6F,
		reinterpret_cast<std::intptr_t>(text)); // 0x7E14A8, 0x7E14A4
	text[0x6F] = 0;
	std::size_t const length = Wide_Length(text); // 0x7CA405
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x540), 0x4B2, 0, reinterpret_cast<std::intptr_t>(u"")); // 0x887734
	Platform::Invalidate_Rect(dialog, nullptr, 1); // 0x7E149C
	// Quirk kept: a line of one or two characters is dropped.
	if (length <= 2) {
		return;
	}
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	Print_To_Chat_Output(color, u"[%s] %s", CharToWideRing(session.Handle), text); // 0x81B460; 0xA8B380, 0x735120; 0x5E2700
	// The chat message (command 0xC) the global channel carries.
	GlobalPacketType packet; // 0x71 dwords, a word and a byte zeroed
	packet.Command = 0xC;
	Copy_Narrow(reinterpret_cast<unsigned char *>(packet.Name), sizeof packet.Name, session.Handle); // strcpy in line
	Copy_Wide(packet.Message, sizeof packet.Message / sizeof packet.Message[0], text); // wcscpy 0x7CA489
	packet.Color = packetColor;
	packet.NameCRC = Game::Name_CRC(Game::NetworkText); // 0xA8D610; 0x5DAC00
	// To every player but the first (this computer): the lobby's list while
	// the lobby dialog is up (LobbyState 2), else the session's other list
	// (+0x280C). Each count is read once.
	DynamicVectorClass<NodeNameType *> const & nodes = LobbyState == 2 // 0xAC0264
		? NodeNameType::Array // 0xA8DA74
		: session.unknown_vector_280C; // 0xA8DA44
	int const count = nodes.Count;
	for (int i = 1; i < count; ++i) {
		IPXManagerClass::Instance.Send_Global_Message(&packet, 0x1C7, 1,
			reinterpret_cast<IPXAddressClass const *>(nodes.Items[i]->Address), 0, 0); // +0x28; 0xA8E9C0, 0x5410F0
		Game::CallBack(); // 0x48D080
	}
}

// gamemd 0x5E3630 NetShare::Ask_For_Accept() (?)
void NetShare::Ask_For_Accept()
{
	SessionClass & session = SessionClass::Instance;
	if (session.GameMode == 3) { // 0xA8B238, a LAN game
		Ask_For_Accept_LAN(); // inlined: 0x5E35A0
	} else if (session.GameMode == 4) { // online
		WOL::Request_Accept(); // 0x7A2730
	}
}

// gamemd 0x5E35A0 NetShare::Ask_For_Accept_LAN() (?)
void NetShare::Ask_For_Accept_LAN()
{
	GlobalPacketType packet; // 0x71 dwords, a word and a byte zeroed
	packet.Command = 0x28;  // the host asks for acceptance
	Copy_Narrow(reinterpret_cast<unsigned char *>(packet.Name), sizeof packet.Name,
		SessionClass::Instance.Handle); // 0xA8B380; strcpy in line
	// To every node but the first (this computer); the count read once.
	int const count = NodeNameType::Array.Count; // 0xA8DA84
	for (int i = 1; i < count; ++i) {
		IPXManagerClass::Instance.Send_Global_Message(&packet, 0x1C7, 1,
			reinterpret_cast<IPXAddressClass const *>(NodeNameType::Array.Items[i]->Address), 0, 0); // +0x28; 0xA8E9C0, 0x5410F0
		Game::CallBack(); // 0x48D080
	}
}

// gamemd 0x5E3850 NetShare::Send_Private_Game_Options(char const *, char const *) (?)
void NetShare::Send_Private_Game_Options(char const * name, char const * options)
{
	if (WOL::Chat != nullptr) { // 0xAC116C
		// The user (0x1B dwords zeroed) named `name` (strcpy into +0x24;
		// bounded here to the 0x48 bytes left in the user, the executable's
		// copy is not) and the options handed to the chat object.
		WOL::TUser user;
		unsigned char * const bytes = reinterpret_cast<unsigned char *>(&user);
		Copy_Narrow(bytes + offsetof(WOL::TUser, name), sizeof(WOL::TUser) - offsetof(WOL::TUser, name), name);
		WOL::Chat->RequestPrivateGameOptions(&user, const_cast<char *>(options)); // slot 14 (+0x38), __stdcall
		return;
	}

	// Command 0x18 with the handle and the options (at +0x2F, as the
	// public options' command 0x17; bounded here to the packet's end).
	unsigned char packet[0x1C7] = {}; // 0x71 dwords, a word and a byte zeroed
	int const command = 0x18;
	std::memcpy(packet, &command, sizeof command);
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	Copy_Narrow(packet + 0x04, 0x2B, session.Handle); // strcpy in line of 0xA8B380
	Copy_Narrow(packet + 0x2F, sizeof packet - 0x2F, options);
	// Quirk kept: the colour and the name's CRC go into the session's
	// receive packet (+0x2400, 0xA8D638: its +0x1BF and +0x1C3, 0xA8D7F7
	// and 0xA8D7FB) where the public options put them into their own
	// packet; the packet sent keeps zeros there.
	int const color = session.GetChosenColor(); // 0x69B720
	unsigned const crc = Game::Name_CRC(Game::NetworkText); // 0xA8D610; 0x5DAC00
	unsigned char * const receive = reinterpret_cast<unsigned char *>(&session.GlobalReceivePacket);
	std::memcpy(receive + 0x1BF, &color, sizeof color);
	std::memcpy(receive + 0x1C3, &crc, sizeof crc);

	// To the players (but the first) whose name, narrowed, is `name`; the
	// count is read each round.
	for (int i = 1; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84
		NodeNameType * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
		if (std::strcmp(WideToCharRing(node->Name), name) != 0) { // 0x7350C0; strcmp 0x7C8D20
			continue;
		}
		// "Sending private game options to %s" (0x83179C) with the node
		// (its wide name read as narrow text): the debug print is compiled
		// out.
		IPXManagerClass::Instance.Send_Global_Message(packet, 0x1C7, 1,
			reinterpret_cast<IPXAddressClass const *>(node->Address), 0, 0); // +0x28; 0xA8E9C0, 0x5410F0
		Game::CallBack(); // 0x48D080
	}
}

// The guest's lobby dialog procedure (about 1.7 KB; read from the
// disassembly in wave 22b, its callees and globals checked against the
// pseudocode in wave 25b).
// gamemd 0x5E1CA0 NetShare::Guest_Lobby_Proc(HWND, unsigned, WPARAM, LPARAM) (?)
std::intptr_t NetShare::Guest_Lobby_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	ProgressScreenClass & progress = ProgressScreenClass::Instance; // 0xAC4F58
	switch (message) {
	case 0x2: // WM_DESTROY: the progress window and the map's preview gone
		if (progress.HasWindow()) { // 0x643E60
			progress.ClearWindow();  // 0x643E70
		}
		if (ModemLobby::Preview != nullptr) { // 0xAC1154
			delete ModemLobby::Preview; // ~PreviewClass 0x6406F0, operator delete 0x7C8B3D
			ModemLobby::Preview = nullptr;
		}
		return 0;

	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog); // 0x621E90
		if (ModemLobby::Preview != nullptr) {
			ModemLobby::Preview->DrawStartPoints(dialog); // 0x640710
		}
		if (progress.HasWindow()) {
			progress.Draw(-1, -1); // 0x643AE0
		}
		OwnerDraw::RunPendingFadeOut(dialog);     // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 0;

	case 0x14: // WM_ERASEBKGND
		return 1;

	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;

	case 0x84: { // WM_NCHITTEST: the tooltip's text for the control under the mouse
		void * const tooltip = Platform::Get_Dialog_Item(dialog, 0x695); // 0x7E14A8
		if (tooltip == nullptr) {
			return 0;
		}
		// The coordinates unsigned (LOWORD, HIWORD), the point taken from
		// the window's corner; the rectangle is left as the stack had it
		// when GetWindowRect fails.
		// FIX LobbyGuestTipRect: the executable reads the stack's words as
		// the window's corner when GetWindowRect fails (garbage C++ cannot
		// reproduce); this takes the corner as 0, 0 then.
		auto const packed = static_cast<std::uint32_t>(lParam);
		LTRBStruct rect;
		if constexpr (Fixes::Enabled) {
			rect = LTRBStruct{};
		}
		Platform::Get_Window_Rect(dialog, &rect); // 0x7E13BC
		Point2D const point{static_cast<int>(packed & 0xFFFF) - rect.Left, static_cast<int>(packed >> 16) - rect.Top};
		WideChar const * text = u""; // 0x887734
		void * const control = Platform::Child_Window_From_Point(dialog, point, 1); // 0x7E13B8; CWP_SKIPINVISIBLE
		if (control != nullptr) {
			if (char const * const label = OwnerDraw::GetTooltipStringLabel(dialog, control)) { // 0x6040B0
				text = StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\netdlg2.cpp", 0xD3C); // 0x831288; 0x734E60
			}
		}
		Platform::Send_Message(tooltip, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text)); // 0x7E14A4
		return 0;
	}

	case 0x111: { // WM_COMMAND
		int const id = static_cast<int>(wParam & 0xFFFF);
		unsigned const code = static_cast<unsigned>(wParam >> 16);
		bool combo = false;
		switch (id) {
		case 2: // IDCANCEL: the lobby left unless the game is under way
			if (!LobbyLaunched) { // 0xAC0268
				LobbyResult = 2; // 0xAC025C
			}
			return 0;

		case 0x540: { // the chat box
			// Its text fitted to the box (the answer is dropped); an entered
			// line (notification 0x501) sent.
			Fit_Chat_Text(reinterpret_cast<void *>(lParam)); // 0x5EDD00; ~WideWstring 0x7B6760
			if (code == 0x501) {
				Send_Chat_Line(dialog, 0x40FFFF, 0xF0F0); // 0x7EEF44, 0x7EEF2C; 0x5DE360
			}
			return 0;
		}

		case 0x59F: { // the accept button
			if (NodeNameType::Array.Count == 0) { // 0xA8DA84
				return 0;
			}
			NodeNameType::Array.Items[0]->unknown_int_77 = 1; // 0xA8DA78; +0x77, this computer's accept mark
			char options[0x30];
			std::snprintf(options, sizeof options, "A1"); // 0x831688; sprintf 0x7C8EF4
			Send_Public_Game_Options(options); // 0x5E3720
			EnableOwnRow(dialog, false);       // 0x5EDDE0
			void * const button = Platform::Get_Dialog_Item(dialog, 0x59F);
			Platform::Enable_Window(button, 0);              // 0x7E14A0
			Platform::Invalidate_Rect(button, nullptr, 0);   // 0x7E149C
			Platform::Send_Message(button, 0x4DC, 0, 0);
			Refresh_Player_List(false); // 0x5DAFE0, CL cleared
			return 0;
		}

		default:
			// The player rows' combos: the name rows 0x510, 0x513, 0x514,
			// 0x51E..0x528, 0x6A1..0x6A8, 0x6AA, 0x6AB and 0x76D..0x774.
			combo = id == 0x510 || id == 0x513 || id == 0x514 || (id >= 0x51E && id <= 0x528)
				|| (id >= 0x6A1 && id <= 0x6A8) || id == 0x6AA || id == 0x6AB || (id >= 0x76D && id <= 0x774);
			break;
		}
		if (!combo || code != 1) { // CBN_SELCHANGE
			return 0;
		}
		// The row of the combo, the greatest of its four columns' answers
		// (a later column on a tie); then that column's change handled.
		int const rowA = GDlgSupp::RowOfControlA(id); // 0x4E3830
		int const rowB = GDlgSupp::RowOfControlB(id); // 0x4E4230
		int const rowC = GDlgSupp::RowOfControlC(id); // 0x4E4EC0
		int const rowD = GDlgSupp::RowOfControlD(id); // 0x4E59A0
		int row = rowA > rowB ? rowA : rowB;
		if (row <= rowC) {
			row = rowC;
		}
		if (row <= rowD) {
			row = rowD;
		}
		int const sideId = GDlgSupp::ControlAId(row);  // 0x4E37D0
		int const colorId = GDlgSupp::ControlBId(row); // 0x4E41D0
		int const startId = GDlgSupp::ControlCId(row); // 0x4E4E60
		int const teamId = GDlgSupp::ControlDId(row);  // 0x4E5940
		if (row == rowA) {
			SideComboChanged(dialog, sideId); // 0x5E9B60
		} else if (row == rowB) {
			ColorComboChanged(dialog, colorId); // 0x5E9C00
		} else if (row == rowC) {
			StartComboChanged(dialog, startId); // 0x5E9CE0
		} else {
			TeamComboChanged(dialog, teamId); // 0x5E9DB0
		}
		// The row's four choices sent to the host ("R" side, colour, start,
		// team), privately.
		int const side = GDlgSupp::SelectedSide(dialog, sideId, -1);    // 0x4E4170
		int const color = GDlgSupp::SelectedColor(dialog, colorId, -1); // 0x4E4E20
		int const start = GDlgSupp::SelectedStart(dialog, startId, -1); // 0x4E5900
		int const team = GDlgSupp::SelectedTeam(dialog, teamId, -1);    // 0x4E6030
		char options[0x30];
		std::snprintf(options, sizeof options, "R%d,%d,%d,%d", side, color, start, team); // 0x831678; 0x7C8EF4
		Send_Private_Game_Options(WideToCharRing(Game::NetworkText), options); // 0xA8D610, 0x7350C0; 0x5E3850
		return 0;
	}

	case 0x497: // the dialog's start message (WM_USER + 0x97)
		GDlgSupp::FillSideCombos(dialog);  // 0x4E3B90
		GDlgSupp::InitColorChoices();      // 0x4E43C0
		GDlgSupp::FillColorCombos(dialog); // 0x4E4820
		GDlgSupp::InitStartChoices();      // 0x4E4F50
		GDlgSupp::FillStartCombos(dialog); // 0x4E5310
		GDlgSupp::InitTeamChoices();       // 0x4E5AC0
		for (int & allies : SessionClass::Instance.Config.AISlots.Allies) { // 0xA8B2FC, eight -2
			allies = -2;
		}
		GDlgSupp::FillTeamCombos(dialog); // 0x4E5D60
		ResetRowTeams(-1);                // 0x5EE510
		Enable_Name_Row(dialog, SessionClass::Instance.OwnRow);         // 0xA8DA8C; 0x5EA180
		GDlgSupp::SelectPlayerSide(dialog, SessionClass::Instance.OwnRow);  // 0x4E3CE0
		GDlgSupp::SelectPlayerColor(dialog, SessionClass::Instance.OwnRow); // 0x4E48E0
		Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x59F), 0); // the accept button
		HaveScenario = false;         // 0xAC11C2
		Set_Accepted(nullptr, 0);     // 0x5DBE20
		Refresh_Player_List(false);   // 0x5DAFE0
		Refresh_Game_List();          // 0x5DB9B0
		Show_Game_Options(dialog, true); // 0x5E3010
		Choose_Scenario(-1);          // 0x5E7BF0
		SessionClass::Instance.ScenarioMaxPlayers = 8; // 0xA8BB0C
		return 0;

	case 0x4E9: { // a tooltip's text asked for (OwnerDraw::TooltipTextRequest)
		auto * const request = reinterpret_cast<OwnerDraw::TooltipTextRequest *>(lParam);
		request->Text = static_cast<WideChar const *>(nullptr); // 0x7B6880: emptied
		if (request->Control == nullptr || request->Value == -1) {
			return 1;
		}
		int const id = Platform::Get_Dialog_Control_Id(request->Control); // 0x7E13B4
		if (ControlRow(id) != -1) { // 0x5E9950: a name combo, the item's text
			std::intptr_t const data = ComboItemData(dialog, id, request->Value); // 0x5E9B20
			request->Text = RowText(reinterpret_cast<NodeNameType const *>(data)); // 0x5E99C0
			return 1;
		}
		if (GDlgSupp::RowOfControlA(id) != -1) { // 0x4E3830: a side combo
			int const side = GDlgSupp::SelectedSide(dialog, id, request->Value); // 0x4E4170
			if (side != -1) {
				request->Text = GDlgSupp::SideName(side); // 0x4E38A0
			}
			return 1;
		}
		if (GDlgSupp::RowOfControlB(id) != -1) { // 0x4E4230: a colour combo
			int const color = GDlgSupp::SelectedColor(dialog, id, request->Value); // 0x4E4E20
			request->Text = GDlgSupp::ColorName(color); // 0x4E42A0
		}
		return 1;
	}

	case 0x4EC:
		OwnerDraw::SendTransitionComplete(dialog); // 0x60AAA0
		return 0;

	default:
		return 0;
	}
}

// ---- Wave 22b: the map list dialog (the modem host's Select_Map runs it);
// its procedure and idle work converted in wave 25b (middle range).

WideChar NetShare::MapListName[0x100] = {}; // 0xAC0EC8
int NetShare::MapListShown = 0;             // 0xAC0D30
int NetShare::MapListScenario = 0;          // 0xAC10E0
bool NetShare::MapListFilling = false;      // 0xAC11C8
bool NetShare::MapListRefused = false;      // 0xAC11C9
std::intptr_t NetShare::MapListModeItem = -1; // 0x8316FC

namespace {

// wcscmp (0x7CA5D3) of `a` and `b`, as whether they are equal (only that
// is read).
bool Wide_Equal(WideChar const * a, WideChar const * b)
{
	std::size_t i = 0;
	while (a[i] != 0 && a[i] == b[i]) {
		++i;
	}
	return a[i] == b[i];
}

// The maps `mode` allows (Is_Valid_Map, 0x5D63E0; the session's count read
// once, its storage each round) put into `dialog`'s map list 0x553 by the
// mode's slot 19 (+0x4C) with no item to select. In line three times in
// the executable: a DynamicVectorClass on the stack (VectorClass(0, 0)
// 0x5EF0B0, the vtable 0x7EEF70, growth 10, none counted), AddItem
// 0x5EEE40, then the vtable 0x7EEF50 and VectorClass::Clear 0x5EED00.
// Modelling: slot 19 is declared with the mode's teams (MPTeam *); the
// executable hands it this list of maps, which it only adds as items (the
// cooperative mode's override reads no item either).
void Fill_Map_List(void * dialog, MPGameModeClass * mode)
{
	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	DynamicVectorClass<::MultiMission const *> maps(0, nullptr);
	int const count = session.MultiMission.Count; // 0xA8B8D8
	for (int i = 0; i < count; ++i) {
		::MultiMission const * const mission = session.MultiMission.Items[i]; // 0xA8B8CC
		if (mode->Is_Valid_Map(mission)) {
			maps.AddItem(mission);
		}
	}
	mode->DrawTeamDropdown(Platform::Get_Dialog_Item(dialog, 0x553), // GetDlgItem 0x7E14A8
		reinterpret_cast<DynamicVectorClass<MPTeam *> *>(&maps), nullptr);
}

// In `dialog`'s list `id` the last item whose value is `data` (item 0
// without one) selected (LB_SETCURSEL) and scrolled to the top
// (LB_SETTOPINDEX); `equal` compares an item's value with `data`. The
// count is read once (LB_GETCOUNT). In line.
template<class Equal>
void Select_Last(void * dialog, int id, Equal equal)
{
	std::intptr_t const count = Platform::Send_Dialog_Item_Message(dialog, id, 0x18B, 0, 0); // SendDlgItemMessageA 0x7E1490
	std::intptr_t found = 0;
	for (std::intptr_t i = 0; i < count; ++i) {
		if (equal(Platform::Send_Dialog_Item_Message(dialog, id, 0x199, static_cast<std::uintptr_t>(i), 0))) {
			found = i;
		}
	}
	Platform::Send_Dialog_Item_Message(dialog, id, 0x186, static_cast<std::uintptr_t>(found), 0);
	Platform::Send_Dialog_Item_Message(dialog, id, 0x197, static_cast<std::uintptr_t>(found), 0);
}

// The description of the map MapDialog's list has selected kept in
// MapListName (wcscpy 0x7CA489 of the map's +0x00, unbounded there; here
// within the 0x100 characters up to the next global, 0xAC10C8), emptied
// when none is selected or its item has no map. In line twice.
void Keep_Map_Name()
{
	void * const list = NetShare::MapDialog; // 0xAC0D40, read once
	std::intptr_t const item = Platform::Send_Dialog_Item_Message(list, 0x553, 0x188, 0, 0); // LB_GETCURSEL
	if (item != -1) {
		std::intptr_t const data = Platform::Send_Dialog_Item_Message(list, 0x553, 0x199,
			static_cast<std::uintptr_t>(item), 0); // LB_GETITEMDATA
		if (data != 0) {
			Copy_Wide(NetShare::MapListName, sizeof NetShare::MapListName / sizeof NetShare::MapListName[0],
				reinterpret_cast<::MultiMission const *>(data)->Description);
			return;
		}
	}
	NetShare::MapListName[0] = 0;
}

// The list set up (message 0x497): the session's mode (by its index; the
// first mode without one) in the mode list 0x6EB (FillModeList, its index
// read before the mode is tested: a fault without any mode, as in the
// executable), its maps in the map list, the random map button (0x583)
// enabled when the mode allows computer players (slot 15, read through the
// same mode); the session's map (unless -1 or past the list, or a null
// entry) selected in the list by its pointer; the session's map kept as
// MapListScenario, none shown yet (MapListShown -1). MapListFilling is set
// for the time.
void Map_List_Init(void * dialog)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	NetShare::MapListFilling = true; // 0xAC11C8
	MPGameModeClass * mode = MPGameModeClass::Get(session.Config.MPModeIndex); // 0xA8B250; 0x5D5F30
	if (mode == nullptr) {
		mode = MPGameModeClass::FirstMode(); // 0x5D5E10
	}
	MPGameModeClass::FillModeList(Platform::Get_Dialog_Item(dialog, 0x6EB), mode->MPModeIndex); // +0x28; 0x5D6130
	if (mode != nullptr) {
		Fill_Map_List(dialog, mode);
	}
	bool const random = mode->IsAIAllowed(); // slot 15 (+0x3C)
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x583), random ? 1 : 0); // EnableWindow 0x7E14A0
	int const chosen = session.Config.ScenarioIndex; // 0xA8B254
	if (chosen != -1 && chosen < session.MultiMission.Count) {
		::MultiMission const * const map = session.MultiMission.Items[chosen];
		if (map != nullptr) {
			std::intptr_t const data = reinterpret_cast<std::intptr_t>(map);
			Select_Last(dialog, 0x553, [data](std::intptr_t value) { return value == data; });
		}
	}
	NetShare::MapListScenario = session.Config.ScenarioIndex; // 0xAC10E0
	NetShare::MapListShown = -1;     // 0xAC0D30
	NetShare::MapListFilling = false;
}

// The random map button (0x583): the dialog faded and hidden, a random map
// made (Choose_Random_Map); for one (not -1) the mode list's mode (when
// one is selected and its item has one) fills the map list again, the
// random map's entry (when within the session's maps) is selected
// (SelectMapByData), it is chosen (Choose_Scenario) and its preview
// fetched when the preview has no picture (the preview read unchecked),
// the kept map chosen again (MapListScenario into the session, then
// Choose_Scenario), the list's choice taken (Accept_Map_Choice) and the
// dialog frame drawn: the list ends when the choice was taken. Otherwise
// (no map, or the choice not taken) the dialog's opening animation runs
// and it is shown again.
void Random_Map(void * dialog)
{
	SessionClass & session = SessionClass::Instance;
	OwnerDraw::FadeDialog(dialog);     // 0x608070
	Platform::Show_Window(dialog, 0);  // SW_HIDE; ShowWindow 0x7E1498
	int const index = NetShare::Choose_Random_Map(); // 0x5E8590
	if (index != -1) {
		std::intptr_t const item = Platform::Send_Dialog_Item_Message(dialog, 0x6EB, 0x188, 0, 0); // LB_GETCURSEL
		if (item != -1) {
			auto * const mode = reinterpret_cast<MPGameModeClass *>(Platform::Send_Dialog_Item_Message(dialog, 0x6EB,
				0x199, static_cast<std::uintptr_t>(item), 0)); // LB_GETITEMDATA
			if (mode != nullptr) {
				Fill_Map_List(dialog, mode);
			}
		}
		if (index < session.MultiMission.Count) { // 0xA8B8D8
			NetShare::SelectMapByData(dialog, reinterpret_cast<std::intptr_t>(session.MultiMission.Items[index])); // 0x5E70D0
		}
		NetShare::Choose_Scenario(index); // 0x5E7BF0, ECX
		// The preview (0xAC1154) read unchecked.
		if (ModemLobby::Preview->ImageSurface == nullptr) { // +0x00
			NetShare::Fetch_Preview(dialog); // 0x5E74E0
		}
		session.Config.ScenarioIndex = NetShare::MapListScenario; // 0xAC10E0 into 0xA8B254
		NetShare::Choose_Scenario(NetShare::MapListScenario);
		bool const taken = NetShare::Accept_Map_Choice(dialog); // 0x5E7160
		Draw_Dialog_Frame(nullptr, true); // 0x52FEC0
		if (taken) {
			return;
		}
	}
	OwnerDraw::RunOpenAnimationIfNeeded(dialog); // 0x608260, its answer dropped
	Platform::Show_Window(dialog, 5); // SW_SHOW
}

// A mode chosen in the mode list (0x6EB, LBN_SELCHANGE): nothing for the
// item already noted (MapListModeItem) or none; otherwise the item noted
// and, read again, its mode (none: nothing) asked by slot 3 (+0x0C) for
// its consent with a message string. Refused: the string shown in a
// message box (kind 0, no service) unless one was shown since the last
// consent (MapListRefused), and the mode list's first item selected (the
// noted item kept). Consented: slot 4 (+0x10), the mode's maps put into
// the map list and the random map button enabled as at the set-up; the
// map whose description is the kept name (MapListName; the last such
// item, item 0 without one) selected and scrolled to; the name kept again
// from that selection (Keep_Map_Name) and MapListRefused cleared.
void Mode_Changed(void * dialog)
{
	std::intptr_t const item = Platform::Send_Dialog_Item_Message(dialog, 0x6EB, 0x188, 0, 0); // LB_GETCURSEL
	if (item == NetShare::MapListModeItem || item == -1) { // 0x8316FC
		return;
	}
	NetShare::MapListModeItem = item;
	std::intptr_t const again = Platform::Send_Dialog_Item_Message(dialog, 0x6EB, 0x188, 0, 0);
	if (again == -1) {
		return;
	}
	auto * const mode = reinterpret_cast<MPGameModeClass *>(Platform::Send_Dialog_Item_Message(dialog, 0x6EB, 0x199,
		static_cast<std::uintptr_t>(again), 0)); // LB_GETITEMDATA
	if (mode == nullptr) {
		return;
	}
	WideWstring message; // 0x7B66C0, in the argument's stack slot
	// Modelling: slot 3 is declared with YRpp's DWORD; the executable
	// passes the string's address, cut to 32 bits here (no mode reads it:
	// every mode's slot 3 is the base's 0x5C0E50, which answers true).
	unsigned const address = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(&message));
	if (!mode->vt_entry_0C(address)) {
		if (!NetShare::MapListRefused) { // 0xAC11C9
			NetShare::Message_Box(static_cast<WideWstring const &>(message).PeekBuffer(), 0, nullptr, false); // 0x7B7100; 0x5E2CD0
			NetShare::MapListRefused = true;
		}
		Platform::Send_Dialog_Item_Message(dialog, 0x6EB, 0x186, 0, 0); // LB_SETCURSEL
		return; // ~WideWstring 0x7B6760
	}
	mode->vt_entry_10(); // slot 4, its answer dropped
	Fill_Map_List(dialog, mode);
	bool const random = mode->IsAIAllowed(); // slot 15 (+0x3C)
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, 0x583), random ? 1 : 0);
	// The name's address tested (always set) before the search.
	Select_Last(dialog, 0x553, [](std::intptr_t value) {
		// wcscmp of the item's map (its description at +0x00) with the
		// kept name; an item without a map is read through null, as in the
		// executable.
		return Wide_Equal(reinterpret_cast<::MultiMission const *>(value)->Description, NetShare::MapListName);
	});
	Keep_Map_Name();
	NetShare::MapListRefused = false;
}

} // namespace

// gamemd 0x5E6920 NetShare::Map_Dialog_Proc(HWND, unsigned, WPARAM, LPARAM) (?)
std::intptr_t NetShare::Map_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	switch (message) {
	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog); // 0x621E90
		if (ModemLobby::Preview != nullptr) { // 0xAC1154
			ModemLobby::Preview->DrawStartPoints(dialog); // 0x640710
		}
		OwnerDraw::RunPendingFadeOut(dialog); // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // ValidateRect 0x7E1478
		return 0;

	case 0x14: // WM_ERASEBKGND
		return 1;

	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;

	case 0x82: // WM_NCDESTROY
		OwnerDraw::FreeCacheSurface(dialog); // 0x6223C0
		return 0;

	case 0x111: { // WM_COMMAND
		std::uint32_t const command = static_cast<std::uint32_t>(wParam);
		switch (command & 0xFFFF) {
		case 0x5C0: // back
			UI::CloseDialog(dialog, 2); // 0x7757E0
			return 0;
		case 0x583: // the random map
			Random_Map(dialog);
			return 0;
		case 0x6C5: // accept
			Accept_Map_Choice(dialog); // 0x5E7160, its answer dropped
			return 0;
		case 0x6EB: // the mode list
			if (!MapListFilling && command >> 16 == 1) { // 0xAC11C8; LBN_SELCHANGE
				Mode_Changed(dialog);
			}
			return 0;
		default:
			return 0;
		}
	}

	case 0x497: // set up
		Map_List_Init(dialog);
		return 0;

	case 0x4E9: { // a tooltip's text asked for (OwnerDraw::TooltipTextRequest)
		auto * const request = reinterpret_cast<OwnerDraw::TooltipTextRequest *>(lParam);
		int const id = Platform::Get_Dialog_Control_Id(request->Control); // GetDlgCtrlID 0x7E13B4
		request->Text = static_cast<WideChar const *>(nullptr); // 0x7B6880: emptied
		if (id == 0x6EB && request->Value != -1) {
			std::intptr_t const data = Platform::Send_Dialog_Item_Message(dialog, 0x6EB, 0x199,
				static_cast<std::uintptr_t>(request->Value), 0); // LB_GETITEMDATA
			if (data != 0) {
				// The mode's tooltip (+0x24; PeekBuffer 0x7B7140).
				request->Text = reinterpret_cast<MPGameModeClass *>(data)->CSFTooltip.PeekBuffer();
			}
		}
		return 1;
	}

	case 0x4EC: // the opening transition done
		Draw_Dialog_Frame(nullptr, true);      // 0x52FEC0
		OwnerDraw::SendTransitionComplete(dialog); // 0x60AAA0
		return 0;

	default:
		return 0;
	}
}

// gamemd 0x5E66F0 NetShare::Map_Dialog_Service() (?)
// gamemd 0x5E67B0 NetShare::Map_Dialog_Service() (no function starts there: inside the one above, mid-instruction)
bool NetShare::Map_Dialog_Service()
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	std::intptr_t const item = Platform::Send_Dialog_Item_Message(MapDialog, 0x553, 0x188, 0, 0); // 0xAC0D40; LB_GETCURSEL
	if (item != -1) {
		std::intptr_t const data = Platform::Send_Dialog_Item_Message(MapDialog, 0x553, 0x199,
			static_cast<std::uintptr_t>(item), 0); // LB_GETITEMDATA
		int const count = session.MultiMission.Count;               // 0xA8B8D8, read once
		::MultiMission * const * const maps = session.MultiMission.Items; // 0xA8B8CC, read once
		for (int index = 0; index < count; ++index) {
			if (reinterpret_cast<std::intptr_t>(maps[index]) != data) {
				continue;
			}
			// The selected map, when it is not the one shown (index -1 is
			// tested too): chosen for its preview, then the kept map chosen
			// again.
			if (index != MapListShown) { // 0xAC0D30
				Choose_Scenario(index); // 0x5E7BF0, ECX
				if (session.MultiMission.Items[index]->Is_Random_Map()) { // read again; 0x69ADF0
					if (ModemLobby::Preview != nullptr) { // 0xAC1154
						delete ModemLobby::Preview;        // 0x6406F0, 0x7C8B3D
					}
					// operator new(4) and PreviewClass() 0x6406E0 (a failed
					// new leaves null in the executable, which then reads
					// through it; new throws here).
					ModemLobby::Preview = new PreviewClass();
					ModemLobby::Preview->ReadPCXPreview("RandMap.img"); // 0x829ABC; 0x641DB0, the answer dropped
					if (ModemLobby::Preview->ImageSurface == nullptr) { // +0x00
						Fetch_Preview(MapDialog); // 0x5E74E0
					}
					Platform::Invalidate_Rect(MapDialog, nullptr, 0); // InvalidateRect 0x7E149C
					RMG::StartsToScenario(); // 0x58BB30
				} else {
					Fetch_Preview(MapDialog);
				}
				MapListShown = index;
				session.Config.ScenarioIndex = MapListScenario; // 0xAC10E0 into 0xA8B254
				Choose_Scenario(MapListScenario);
			}
			break;
		}
	}
	Keep_Map_Name();
	// Then the game mode's own idle work (each a jmp; the answer is its).
	switch (session.GameMode) {
	case 3:
		return Lobby_Packets_Service(); // 0x5DAF20
	case 4:
		return WOL::Pump(); // 0x77F900
	case 1:
	case 2:
		return ModemHost::Lobby_Service(); // 0x5BB260
	default:
		Game::CallBack(); // 0x48D080
		return false;
	}
}

// gamemd 0x5E68A0 NetShare::Map_Dialog(HWND) (?)
int NetShare::Map_Dialog(void * parent)
{
	Draw_Dialog_Frame(nullptr, true);        // 0x52FEC0
	OwnerDraw::LoadCustomizeBattleArt();     // 0x72D120
	MapDialog = UI::OpenDialog(Game::hInstance, 0x6B, parent, &Map_Dialog_Proc, false); // 0xAC0D40; 0xB732F0; 0x775700
	UI::RegisterWindow(MapDialog, 0x6B);     // 0x622820
	Platform::Send_Message(MapDialog, 0x4A9, 0, 1); // SendMessageA 0x7E14A4
	Platform::Show_Window(MapDialog, 1);     // SW_SHOWNORMAL; ShowWindow 0x7E1498
	int const answer = WOL::Run_Modal_Dialog(MapDialog, &Map_Dialog_Service, 0, true, true); // 0x7759E0
	OwnerDraw::UnloadCustomizeBattleArt();   // 0x72D170
	return answer;
}

// ---- Wave 22b: the join request's timer, the map's preview, leaving a game.

// gamemd 0x5DAEE0 NetShare::JoinTimer initializer (?)
// The timer started on the system clock with no time left; the clock word
// is not written. Its exit routine (0x5DAF10) only sets a guard bit.
CDTimerClass NetShare::JoinTimer{static_cast<int>(SystemTimer::GetTime()), 0, 0}; // 0xAC0230; 0x6C8C40

// gamemd 0x5ED370 NetShare::Show_Map_Preview(HWND) (?)
void NetShare::Show_Map_Preview(void * window)
{
	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	// The chosen map (0xA8B8CC at 0xA8B254), read unchecked.
	if (!session.MultiMission.Items[session.Config.ScenarioIndex]->Is_Random_Map()) { // 0x69ADF0
		Fetch_Preview(window); // 0x5E74E0, ECX
		return;
	}
	if (ModemLobby::Preview != nullptr) { // 0xAC1154
		delete ModemLobby::Preview;        // 0x6406F0, 0x7C8B3D
	}
	// operator new(4) and PreviewClass() 0x6406E0 (a failed new leaves
	// null in the executable, which then reads through it; new throws
	// here).
	ModemLobby::Preview = new PreviewClass();
	ModemLobby::Preview->ReadPCXPreview("RandMap.img"); // 0x829ABC; 0x641DB0, the answer dropped
	if (ModemLobby::Preview->ImageSurface == nullptr) { // +0x00
		Fetch_Preview(window);
	}
	Platform::Invalidate_Rect(window, nullptr, 0); // InvalidateRect 0x7E149C
}

// gamemd 0x5DF8C0 NetShare::Leave_Game(int) (?)
void NetShare::Leave_Game(int game)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	IPXManagerClass & manager = IPXManagerClass::Instance; // 0xA8E9C0
	// Command 0x0A with the handle (strcpy of 0xA8B380 in line), the rest of
	// the 0x1C7 bytes zero.
	unsigned char packet[0x1C7] = {}; // 0x71 dwords, a word and a byte zeroed
	int const command = 0x0A;
	std::memcpy(packet, &command, sizeof command);
	Copy_Narrow(packet + 0x04, sizeof packet - 0x04, session.Handle);
	for (int i = 1; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84, read each round
		manager.Send_Global_Message(packet, 0x1C7, 1,
			reinterpret_cast<IPXAddressClass const *>(NodeNameType::Array.Items[i]->Address), 0, 0); // +0x28; 0x5410F0
		Game::CallBack(); // 0x48D080
	}
	if (LobbyState == 1 || LobbyState == 2) { // 0xAC0264
		// The game's node (0xA8DA60, unchecked) and its address (+0x28).
		IPXAddressClass const * const address =
			reinterpret_cast<IPXAddressClass const *>(session.unknown_vector_2824.Items[game]->Address);
		if (!address->IsBroadcast()) { // 0x53EE00
			manager.Send_Global_Message(packet, 0x1C7, 1, address, 0, 0);
		}
	}
	manager.Send_Global_Message(packet, 0x1C7, 0, nullptr, 0, 0); // broadcast
	ClearOptionTexts();                // 0x5E8B40
	ResetRows();                       // 0x5E8AE0
	DeleteNodes(NodeNameType::Array);  // 0x5C6120, ECX 0xA8DA74
	Game::NetworkText[0] = 0;          // 0xA8D610 (a word)
}
