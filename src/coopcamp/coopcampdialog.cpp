// The co-operative campaign's setup dialog helpers (wave 18, lower range).
#include "coopcamp/coopcampdialog.h"

#include "game/game.h"
#include "graphics/surface.h"
#include "lobby/lobbypackets.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "runtime/fixes.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"

#include <cstdarg>
#include <cstdint>
#include <cstring>

bool CoopCampaignDialog::Accepted[8] = {}; // 0x89E000

namespace {

// The row's node is one of the placeholders that stand for no player:
// open, closed or waiting (the comparisons the executable makes in line, in
// this order; the open observer row is tested after them).
bool IsEmptyRow(NodeNameType const * node)
{
	return node == NetShare::OpenSlot || node == NetShare::ClosedSlot || node == NetShare::WaitingSlot; // 0xAC119C, 0xAC11A0, 0xAC11B0
}

std::intptr_t AsLParam(void const * pointer)
{
	return static_cast<std::intptr_t>(reinterpret_cast<std::uintptr_t>(pointer));
}

// swprintf (0x7CA564) into `out` of `capacity` characters.
void Print(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

// The picture names (the pointers at 0x81B1E0 and 0x81B1E4).
char const HostPicture[] = "wolhost.pcx";   // 0x81B2B8
char const AcceptPicture[] = "wolacpt.pcx"; // 0x81B2AC

} // namespace

// gamemd 0x46D400 CoopCampaignDialog::Reset_Accepts(int) (?)
void CoopCampaignDialog::Reset_Accepts(int count)
{
	std::memset(Accepted, 1, sizeof(Accepted)); // 0x1010101 twice
	if (count > 0) {
		if constexpr (Fixes::Enabled) {
			// FIX CoopAcceptsResetBound: the executable clears `count` bytes
			// from the marks (rep stos, past the eight for a larger count);
			// this stops at the eight.
			if (count > 8) {
				count = 8;
			}
		}
		std::memset(Accepted, 0, static_cast<std::size_t>(count)); // unbounded
	}
}

// gamemd 0x46D430 CoopCampaignDialog::Clear_Player_Accepts() (?)
void CoopCampaignDialog::Clear_Player_Accepts()
{
	SessionClass const & session = SessionClass::Instance;
	for (int row = 0; row < 8; ++row) {
		if (NetShare::IsPlayerNode(session.PlayerRowNodes[row])) { // 0x5E93F0; 0xA8DA90 .. 0xA8DAB0
			Accepted[row] = false;
		}
	}
}

// gamemd 0x46D460 CoopCampaignDialog::All_Accepted() (?)
bool CoopCampaignDialog::All_Accepted()
{
	int row = 0;
	for (; row < 8; ++row) {
		if (!Accepted[row]) {
			break;
		}
	}
	return row == 8;
}

// gamemd 0x46D480 CoopCampaignDialog::Set_Accepted(int, bool) (?)
void CoopCampaignDialog::Set_Accepted(int row, bool accepted)
{
	if constexpr (Fixes::Enabled) {
		// FIX CoopAcceptRowBound: the executable writes the mark at `row`
		// unchecked (another byte for a row outside 0..7); this writes
		// nothing then.
		if (row < 0 || row >= 8) {
			return;
		}
	}
	Accepted[row] = accepted; // unchecked
}

// gamemd 0x46D490 CoopCampaignDialog::Is_Accepted(int) (?)
bool CoopCampaignDialog::Is_Accepted(int row)
{
	if constexpr (Fixes::Enabled) {
		// FIX CoopAcceptRowReadBound: the executable reads the mark at
		// `row` unchecked; this answers false for a row outside 0..7.
		if (row < 0 || row >= 8) {
			return false;
		}
	}
	return Accepted[row]; // unchecked
}

// gamemd 0x46DA20 CoopCampaignDialog::Set_Item_Number(HWND, int, int) (?)
// gamemd 0x470C40 CoopCampaignDialog::Set_Item_Number(HWND, int, int) (?)
void CoopCampaignDialog::Set_Item_Number(void * dialog, int id, int value)
{
	WideChar text[32]; // the executable's 64 bytes ("%d" needs at most 12 characters)
	Print(text, 32, u"%d", value); // swprintf 0x7CA564; 0x81B3D0
	void * const control = Platform::Get_Dialog_Item(dialog, id); // GetDlgItem 0x7E14A8
	Platform::Send_Message(control, 0x4B2, 0, AsLParam(text)); // SendMessageA 0x7E14A4
}

// gamemd 0x46FBD0 CoopCampaignDialog::Service_Network() (?)
bool CoopCampaignDialog::Service_Network()
{
	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	if (mode == 3) {
		return NetShare::Lobby_Packets_Service(); // jmp 0x5DAF20
	}
	if (mode == 4) {
		return WOL::Pump(); // jmp 0x77F900
	}
	Game::CallBack(); // 0x48D080
	return false;
}

// gamemd 0x46F5E0 CoopCampaignDialog::NameComboId(int) (?)
int CoopCampaignDialog::NameComboId(int row)
{
	if (row == 0) {
		return 0x411;
	}
	// dec, neg, sbb, and 0xFFFFFBED, add 0x412: 0x412 for row 1, -1 else.
	return row == 1 ? 0x412 : -1;
}

// gamemd 0x46F810 CoopCampaignDialog::RowColor(int) (?)
int CoopCampaignDialog::RowColor(int row)
{
	NodeNameType const * const node = SessionClass::Instance.PlayerRowNodes[row]; // 0xA8DA90
	if (NetShare::IsAINode(node)) { // 0x5E9440
		return SessionClass::Instance.Config.AISlots.Colors[row]; // 0xA8B2BC
	}
	if (IsEmptyRow(node) || node == NodeNameType::OpenObserverSlot) { // 0xAC11B4
		return -2;
	}
	if constexpr (Fixes::Enabled) {
		// FIX CoopRowColorNoNode: the executable reads a row without a node (the placeholders made) through null; this answers it as an empty row.
		if (node == nullptr) {
			return -2;
		}
	}
	return node->GetColor(); // 0x696F20
}

// gamemd 0x46F880 CoopCampaignDialog::RowStart(int) (?)
int CoopCampaignDialog::RowStart(int row)
{
	NodeNameType const * const node = SessionClass::Instance.PlayerRowNodes[row];
	if (NetShare::IsAINode(node)) {
		return SessionClass::Instance.Config.AISlots.Starts[row]; // 0xA8B2DC
	}
	if (IsEmptyRow(node) || node == NodeNameType::OpenObserverSlot) {
		return -2;
	}
	if constexpr (Fixes::Enabled) {
		// FIX CoopRowStartNoNode: the executable reads a row without a node (the placeholders made) through null; this answers it as an empty row.
		if (node == nullptr) {
			return -2;
		}
	}
	return node->GetStartPoint(); // 0x696F50
}

// gamemd 0x46F600 CoopCampaignDialog::FillNameCombos(HWND) (?)
void CoopCampaignDialog::FillNameCombos(void * dialog)
{
	for (int row = 0; row < 8; ++row) {
		int id;
		if (row == 0) {
			id = 0x411;
		} else if (row == 1) {
			id = 0x412;
		} else {
			continue;
		}
		void * const combo = Platform::Get_Dialog_Item(dialog, id); // GetDlgItem, 0x7E14A8
		if (Platform::Show_Window(combo, 0) == 0) {                 // SW_HIDE, 0x7E1498
			continue;
		}
		// (The id is never -1 here; the test against it is kept as a
		// comment.) The control is asked for again.
		void * const again = Platform::Get_Dialog_Item(dialog, id);
		NodeNameType * const node = SessionClass::Instance.PlayerRowNodes[row]; // 0xA8DA90
		if (node == nullptr) {
			continue; // quirk kept: the combo stays hidden
		}
		Platform::Send_Dialog_Item_Message(dialog, id, 0x14B, 0, 0); // CB_RESETCONTENT, 0x7E1490
		// The node's name (its first field) as the item's text.
		std::intptr_t const item = Platform::Send_Message(again, 0x4C2, 0, AsLParam(node)); // 0x7E14A4
		Platform::Send_Message(again, 0x151, static_cast<std::uintptr_t>(item), AsLParam(node)); // CB_SETITEMDATA
		Platform::Send_Message(again, 0x14E, static_cast<std::uintptr_t>(item), 0);              // CB_SETCURSEL
		Platform::Show_Window(combo, 5); // SW_SHOW
	}
}

// gamemd 0x46F6D0 CoopCampaignDialog::SelectSides(HWND) (?)
void CoopCampaignDialog::SelectSides(void * dialog)
{
	SessionClass & session = SessionClass::Instance;
	for (int row = 0; row < 8; ++row) {
		int const id = GDlgSupp::ControlAId(row); // 0x4E37D0
		void * const combo = Platform::Get_Dialog_Item(dialog, id);
		if (Platform::Show_Window(combo, 0) == 0) {
			continue;
		}
		NodeNameType * const node = session.PlayerRowNodes[row];
		int fallback = -2;
		if (session.MPGameMode != nullptr && (session.GameMode == 3 || session.GameMode == 4)) { // 0xA8B23C; 0xA8B238
			fallback = session.MPGameMode->vt_entry_28(); // slot 10
		}
		int side;
		if (NetShare::IsAINode(node)) {
			side = session.Config.AISlots.Countries[row]; // 0xA8B29C
		} else if (IsEmptyRow(node)) {
			side = fallback;
		} else if (node == NodeNameType::OpenObserverSlot) {
			side = -3;
		} else {
			bool noNode = false;
			if constexpr (Fixes::Enabled) {
				// FIX CoopRowSideNoNode: the executable reads a row without a node (the placeholders made) through null; this gives it the fallback side.
				noNode = node == nullptr;
			}
			side = noNode ? fallback : node->GetCountry(); // 0x696F10
		}
		if (session.MPGameMode != nullptr && !session.MPGameMode->vt_entry_1C(static_cast<unsigned>(side))) { // slot 7
			side = fallback;
			if (NetShare::IsAINode(node)) {
				session.Config.AISlots.Countries[row] = fallback;
			} else if (NetShare::IsPlayerNode(node)) { // 0x5E93F0
				node->SetCountry(fallback); // 0x696F90
			}
		}
		GDlgSupp::SelectSide(dialog, id, side); // 0x4E3F70
		Platform::Show_Window(combo, 5);
	}
}

// gamemd 0x46F8F0 CoopCampaignDialog::SelectColors(HWND) (?)
void CoopCampaignDialog::SelectColors(void * dialog)
{
	int const own = SessionClass::Instance.OwnRow; // 0xA8DA8C, read once
	if (own != -1) {
		GDlgSupp::SelectColor(dialog, GDlgSupp::ControlBId(own), RowColor(own)); // 0x4E49A0; 0x4E41D0; in line
	}
	for (int row = 0; row < 8; ++row) {
		if (row == own) {
			continue;
		}
		GDlgSupp::SelectColor(dialog, GDlgSupp::ControlBId(row), RowColor(row));
	}
}

// gamemd 0x46FAC0 CoopCampaignDialog::SelectStarts(HWND) (?)
void CoopCampaignDialog::SelectStarts(void * dialog)
{
	for (int row = 0; row < 8; ++row) {
		int const id = GDlgSupp::ControlCId(row); // 0x4E4E60
		GDlgSupp::SelectStart(dialog, id, RowStart(row)); // 0x4E5480; RowStart in line
	}
}

// gamemd 0x46FA20 CoopCampaignDialog::ShowAcceptPictures(HWND) (?)
void CoopCampaignDialog::ShowAcceptPictures(void * dialog)
{
	BSurface * const host = PCX::Instance.GetSurface(HostPicture, nullptr);     // 0xAC4848; 0x6BA140
	BSurface * const accept = PCX::Instance.GetSurface(AcceptPicture, nullptr);
	for (int row = 0; row < 8; ++row) {
		NodeNameType const * const node = SessionClass::Instance.PlayerRowNodes[row];
		if (node == nullptr || !NetShare::IsPlayerNode(node)) {
			continue;
		}
		int id;
		if (row == 0) {
			id = 0x6D2;
		} else if (row == 1) {
			id = 0x6D3;
		} else {
			continue;
		}
		void * const picture = Platform::Get_Dialog_Item(dialog, id);
		if (picture == nullptr) {
			continue;
		}
		Surface * shown = nullptr;
		if (Accepted[row]) { // 0x89E000
			shown = row == 0 ? host : accept;
		}
		OwnerDraw::SetStaticPCX(picture, shown); // 0x603D30
	}
}

// gamemd 0x46DCC0 CoopCampaignDialog::EnableOtherRows(HWND, int) (?)
void CoopCampaignDialog::EnableOtherRows(void * dialog, int enable)
{
	int const flag = enable & 0xFF;
	for (int row = 0; row < 8; ++row) {
		if (!NetShare::IsPlayerNode(SessionClass::Instance.PlayerRowNodes[row])
			|| row == SessionClass::Instance.OwnRow) { // 0xA8DA8C, read each pass
			continue;
		}
		Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, NameComboId(row)), flag); // in line; 0x7E14A0
		Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, GDlgSupp::ControlAId(row)), flag);
		Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, GDlgSupp::ControlBId(row)), flag);
		Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, GDlgSupp::ControlCId(row)), flag);
	}
}

// gamemd 0x46DD70 CoopCampaignDialog::EnableOwnRow(HWND, int) (?)
void CoopCampaignDialog::EnableOwnRow(void * dialog, int enable)
{
	int const flag = enable & 0xFF;
	SessionClass const & session = SessionClass::Instance;
	// OwnRow is read again for each control.
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, NameComboId(session.OwnRow)), flag); // in line
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, GDlgSupp::ControlAId(session.OwnRow)), flag);
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, GDlgSupp::ControlBId(session.OwnRow)), flag);
	Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, GDlgSupp::ControlCId(session.OwnRow)), flag);
	if (NetShare::IsHandleNetworkName()) { // 0x5E8760
		void * const control = Platform::Get_Dialog_Item(dialog, 0x732);
		if (control != nullptr) {
			Platform::Enable_Window(control, flag);
			Platform::Invalidate_Rect(control, nullptr, 0); // 0x7E149C
		}
	}
}

// gamemd 0x46DE20 CoopCampaignDialog::ShowControls(HWND, int) (?)
void CoopCampaignDialog::ShowControls(void * dialog, int command)
{
	void * control = Platform::Get_Dialog_Item(dialog, 0x732);
	if (control != nullptr) {
		Platform::Show_Window(control, command);
		Platform::Invalidate_Rect(control, nullptr, 0);
	}
	static int const shown[] = {
		0x72F, 0x798, 0x799, 0x79A, 0x79B, 0x77E, 0x6D2, 0x6D3, 0x411, 0x412,
		0x6DA, 0x6DB, 0x6A1, 0x510, 0x6A2, 0x522, 0x6A3, 0x6A4, 0x6D1, 0x5A8,
	};
	for (int id : shown) {
		control = Platform::Get_Dialog_Item(dialog, id);
		if (control != nullptr) {
			Platform::Show_Window(control, command);
		}
	}
	control = Platform::Get_Dialog_Item(dialog, 0x71C);
	if (control != nullptr) {
		Platform::Show_Window(control, command == 0 ? 1 : 0);
	}
	control = Platform::Get_Dialog_Item(dialog, 0x468);
	if (control != nullptr) {
		Platform::Show_Window(control, command);
	}
}
