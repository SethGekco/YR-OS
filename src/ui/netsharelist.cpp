// The lobby's player list (ui/netshare.h), wave 21b (middle range). Named
// by behavior.

#include "ui/netshare.h"

#include "mpgamemode/mpgamemodeclass.h"
#include "pending/seams_middle.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/dictionary.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"
#include "ui/ui.h"

#include <new>

int NetShare::PlayerListColorColumn = 0; // 0xAC01A0
int NetShare::PlayerListSideColumn = 0;  // 0xAC01D0
int NetShare::PlayerListMarkColumn = 0;  // 0xAC01E0
int NetShare::PlayerListMode = 0;        // 0xAC0260

// The dictionary of wide names is a template copy inside the executable:
// its growth is out of line at 0x5EF010 (Remember_Selection's multiple
// selection calls it; the single selection holds the same steps inline).
// gamemd 0x5EF010 Dictionary<WideWstring, bool>::Expand() (?)
template void Dictionary<WideWstring, bool>::Expand();

namespace {

char const NetDlg2File[] = "D:\\ra2mdpost\\netdlg2.cpp"; // 0x831288

// (?) The executable's out-of-line shrink of the name set (0x5EEF60, a
// __thiscall): the template's Shrink with its two conditions inside
// (TableSize above MinTableSize, compared unsigned, and KeepSize clear),
// which Restore_Selection calls once its load test passed.
// gamemd 0x5EEF60 Dictionary<WideWstring, bool>::Shrink() (?)
void Shrink_Name_Set(NetShare::NameSet & set)
{
	if (static_cast<unsigned>(set.MinTableSize) < set.TableSize && !set.KeepSize) { // cmp byte 1
		set.Shrink();
	}
}

// An item's text as both selection functions read it: wide (0x4B6) when
// message 0x4CF says the item has a wide text, else narrow (0x4B7) widened
// with CharToWideString (capacity -1). The executable's buffers are 1,024
// wide and 1,024 narrow characters (the narrow one 3,072 bytes in
// Restore_Selection).
void Item_Text(void * list, std::uintptr_t index, WideChar * wide, char * narrow, bool clear)
{
	if (clear) {
		wide[0] = 0; // Remember_Selection's single selection clears it first
	}
	if (Platform::Send_Message(list, 0x4CF, index, 0) != 0) {
		Platform::Send_Message(list, 0x4B6, index, reinterpret_cast<std::intptr_t>(wide));
	} else {
		Platform::Send_Message(list, 0x4B7, index, reinterpret_cast<std::intptr_t>(narrow));
		CharToWideString(wide, narrow, -1); // 0x735060
	}
}

// swprintf(L"%s") (0x7CA564, 0x8240B4) into a buffer of `room` characters;
// unbounded in the executable.
void Copy_Wide(WideChar * out, int room, WideChar const * text)
{
	int i = 0;
	if (text != nullptr) {
		for (; i < room - 1 && text[i] != 0; ++i) {
			out[i] = text[i];
		}
	}
	out[i] = 0;
}

} // namespace

// gamemd 0x5E5F10 NetShare::Remember_Selection(HWND, Dictionary<WideWstring, bool> *) (?)
void NetShare::Remember_Selection(void * list, NameSet * selected)
{
	std::intptr_t const count = Platform::Send_Message(list, 0x18B, 0, 0); // LB_GETCOUNT
	WideWstring key; // 0x7B66C0
	if (count == 0) {
		return; // the key's destructor (0x7B6760)
	}
	WideChar wide[0x400] = {};
	char narrow[0x400] = {};
	std::intptr_t const style = Platform::Get_Window_Long(list, -16); // GWL_STYLE
	if ((style & 8) != 0) { // LBS_MULTIPLESEL
		for (std::intptr_t i = 0; i < count; ++i) {
			if (Platform::Send_Message(list, 0x187, static_cast<std::uintptr_t>(i), 0) == 0) { // LB_GETSEL
				continue;
			}
			Item_Text(list, static_cast<std::uintptr_t>(i), wide, narrow, false);
			key = wide; // 0x7B6880
			selected->Insert(key, true); // the node of 0xC bytes, Expand 0x5EF010 past the threshold
		}
		return;
	}
	if ((style & 0x4000) != 0) { // LBS_NOSEL
		return;
	}
	std::intptr_t const current = Platform::Send_Message(list, 0x188, 0, 0); // LB_GETCURSEL
	if (current < 0) {
		return;
	}
	Item_Text(list, static_cast<std::uintptr_t>(current), wide, narrow, true);
	key = wide;
	selected->Insert(key, true); // the growth inline here, the same steps
}

// gamemd 0x5E6230 NetShare::Restore_Selection(HWND, Dictionary<WideWstring, bool> *) (?)
void NetShare::Restore_Selection(void * list, NameSet * selected)
{
	std::intptr_t const count = Platform::Send_Message(list, 0x18B, 0, 0); // LB_GETCOUNT
	WideWstring key; // 0x7B66C0
	if (count == 0) {
		return;
	}
	WideChar wide[0x400] = {};
	char narrow[0xC00] = {};
	std::intptr_t const style = Platform::Get_Window_Long(list, -16); // GWL_STYLE
	if ((style & 8) != 0) { // LBS_MULTIPLESEL
		for (std::intptr_t i = 0; i < count; ++i) {
			Item_Text(list, static_cast<std::uintptr_t>(i), wide, narrow, false);
			key = wide; // 0x7B6880
			// The bucket is walked without the Count test of Find.
			for (NameSet::Node * node = selected->Table[selected->KeyHash(key)]; node != nullptr; node = node->Next) {
				if (node->Key == key) { // 0x7B67C0
					Platform::Send_Message(list, 0x185, 1, i); // LB_SETSEL
					break;
				}
			}
		}
		return;
	}
	if ((style & 0x4000) != 0 || selected->Count == 0) { // LBS_NOSEL
		return;
	}
	// The load the removal is judged by, before it: (Count - 1) /
	// TableSize, divided on the x87 and stored as a float (chopped).
	float const load = FPU::Chop_To_Float(
		FPU::Chop_Divide(static_cast<double>(selected->Count - 1), static_cast<double>(static_cast<int>(selected->TableSize))));
	int const size = static_cast<int>(selected->TableSize);
	int bucket = 0;
	while (bucket < size && selected->Table[bucket] == nullptr) {
		++bucket;
	}
	if (bucket >= size) {
		return;
	}
	NameSet::Node * const node = selected->Table[bucket];
	key = node->Key; // 0x7B68E0
	NameSet::Node * const next = node->Next;
	delete node; // the key's destructor (0x7B6760), then 0x7C8B3D
	selected->Table[bucket] = next;
	--selected->Count;
	if (static_cast<double>(load) <= selected->ShrinkThreshold) { // fcomp against the double
		Shrink_Name_Set(*selected); // 0x5EEF60
	}
	WideChar const * const text = key.PeekBuffer(); // 0x7B7100
	int i = 0;
	for (; text[i] != 0 && i < 0x3FF; ++i) { // wcscpy (0x7CA489), unbounded in the executable
		wide[i] = text[i];
	}
	wide[i] = 0;
	std::intptr_t const found = Platform::Send_Message(list, 0x4CA, static_cast<std::uintptr_t>(-1),
		reinterpret_cast<std::intptr_t>(wide));
	if (found != -1) {
		Platform::Send_Message(list, 0x186, static_cast<std::uintptr_t>(found), 0); // LB_SETCURSEL
	}
}

// gamemd 0x5DAFE0 NetShare::Refresh_Player_List(bool) (?)
void NetShare::Refresh_Player_List(bool full)
{
	void * dialog = UI::GetTopDialog(); // 0x775B10
	int value = UI::GetTopDialogValue(); // 0x775B20
	if (value == 0xBC || value == 0xBD) {
		RefreshRows(dialog, full); // 0x5EA3E0
		return;
	}
	for (dialog = UI::GetDialogBelow(dialog); dialog != nullptr; dialog = UI::GetDialogBelow(dialog)) { // 0x7759B0
		value = OwnerDraw::GetDialogID(dialog); // 0x60D320
		if (value == 0xBC || value == 0xBD) {
			RefreshRows(dialog, full);
			return;
		}
	}
	dialog = UI::GetTopDialog();
	void * const list = Platform::Get_Dialog_Item(dialog, 0x53E);
	if (dialog == nullptr || list == nullptr) {
		return;
	}
	void * const lines = Platform::Get_Dialog_Item(dialog, 0x53E);
	alignas(ListCell) unsigned char storage[sizeof(ListCell)];
	ListCell * const cell = reinterpret_cast<ListCell *>(storage);
	OwnerDraw::Construct_List_Cell(cell); // 0x600630
	std::intptr_t const top = Platform::Send_Dialog_Item_Message(dialog, 0x53E, 0x18E, 0, 0); // LB_GETTOPINDEX
	Platform::Send_Dialog_Item_Message(dialog, 0x53E, 0x49D, 0, 1);
	NameSet selected(0x80, &HashWideName); // 0x5E2670
	Remember_Selection(list, &selected); // 0x5E5F10
	Platform::Send_Dialog_Item_Message(dialog, 0x53E, 0x184, 0, 0); // LB_RESETCONTENT
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	if (PlayerListMode == 0) { // 0xAC0260
		Platform::Send_Message(lines, 0x4CC, 0, reinterpret_cast<std::intptr_t>(CharToWideRing(session.Handle))); // 0xA8B380; 0x735120
		for (int i = 1; i < session.unknown_vector_280C.Count; ++i) { // 0xA8DA54, read each time
			Platform::Send_Message(lines, 0x4CC, static_cast<std::uintptr_t>(i),
				reinterpret_cast<std::intptr_t>(session.unknown_vector_280C.Items[i])); // 0xA8DA48: the node, its name at +0x00
		}
	} else {
		// The ColorValues of GDlgSupp (the COLORREF table at 0x8316A8),
		// private to gdlgsupp.cpp. MERGE: read GDlgSupp's table once it is
		// exposed.
		static int const colors[9] = {
			0x0DE2DD, 0x1919FF, 0xE2742A, 0x2ED13E, 0x19A0FF, 0xE6D732, 0xBD2895, 0xEB9AFF, 0x606060,
		};
		WideChar name[0x80];
		WideChar side[0x80]; // not set before the first row in the executable
		if constexpr (Fixes::Enabled) {
			// FIX NetShareListSideZeroed: the executable leaves the side
			// text as it is on the stack until a row's country is 0 to 8
			// (a first row with another country shows that garbage); this
			// starts it empty.
			side[0] = 0;
		}
		for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84
			NodeNameType * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
			int mark = 0;
			if (IsNetworkNameNode(i)) { // 0x5E8740
				mark = 2;
				node->unknown_int_77 = 1; // +0x77
			} else if (node->unknown_int_77 != 0) {
				mark = 1;
			}
			Copy_Wide(name, 0x80, node->Name); // swprintf(L"%s") of the node: its name at +0x00
			int const country = node->GetCountry(); // 0x696F10
			BSurface * const flag = GDlgSupp::SideIcon(country); // 0x4E3560
			static int const textLines[9] = {0x18E, 0x191, 0x194, 0x197, 0x19A, 0x19D, 0x1A0, 0x1A3, 0x1A6};
			if (country >= 0 && country <= 8) {
				// Quirk kept: any other country (Yuri's) keeps the side text
				// of the row before.
				char const * const label = country <= 4 ? "TXT_GDI" : "TXT_NOD"; // 0x831280, 0x831278
				Copy_Wide(side, 0x80, StringTable::LoadString(label, nullptr, NetDlg2File, textLines[country])); // 0x734E60
			}
			Platform::Send_Message(lines, 0x4CC, static_cast<std::uintptr_t>(-1), reinterpret_cast<std::intptr_t>(name));
			std::uintptr_t const row = static_cast<std::uintptr_t>(i & 0xFFFF) << 16;
			cell->Kind = 4;
			if constexpr (Fixes::Enabled) {
				// FIX NetShareListColorBound: the executable reads the
				// COLORREF table (0x8316A8) at any colour, a word around
				// the table for one outside 0 to 8; this gives 0 then.
				cell->Color = node->Color >= 0 && node->Color <= 8 ? colors[node->Color] : 0; // +0x53
			} else {
				cell->Color = colors[node->Color]; // +0x53, unchecked
			}
			cell->Text.Set(u""); // 0x7B7600 with 0x887734
			Platform::Send_Dialog_Item_Message(dialog, 0x53E, 0x4A8,
				(static_cast<unsigned>(PlayerListColorColumn) & 0xFFFF) | row, reinterpret_cast<std::intptr_t>(cell));
			cell->Kind = 2;
			cell->Text.Set(side);
			cell->Image = flag;
			Platform::Send_Dialog_Item_Message(dialog, 0x53E, 0x4A8,
				(static_cast<unsigned>(PlayerListSideColumn) & 0xFFFF) | row, reinterpret_cast<std::intptr_t>(cell));
			cell->Text.Set(u"");
			cell->Kind = 2;
			if (mark == 2) {
				cell->Image = PCX::Instance.GetSurface("wolhost.pcx", nullptr); // 0xAC4848; 0x6BA140; 0x81B2B8
			} else if (mark == 0) {
				cell->Kind = 0;
			} else {
				cell->Image = PCX::Instance.GetSurface("wolacpt.pcx", nullptr); // 0x81B2AC
			}
			Platform::Send_Dialog_Item_Message(dialog, 0x53E, 0x4A8,
				(static_cast<unsigned>(PlayerListMarkColumn) & 0xFFFF) | row, reinterpret_cast<std::intptr_t>(cell));
		}
		if (session.MPGameMode != nullptr) { // 0xA8B23C
			session.MPGameMode->vt_entry_78(dialog); // slot 30
		}
	}
	Restore_Selection(list, &selected); // 0x5E6230
	Platform::Send_Dialog_Item_Message(dialog, 0x53E, 0x197, static_cast<std::uintptr_t>(top), 0); // LB_SETTOPINDEX
	Platform::Send_Dialog_Item_Message(dialog, 0x53E, 0x49D, 0, 0);
	Platform::Invalidate_Rect(list, nullptr, 0);
	Platform::Update_Window(list);
	// The set's destruction, inline: every node freed and every bucket
	// emptied, Count 0, then the table halved down to MinTableSize (unless
	// KeepSize) and freed.
	for (unsigned b = 0; b < selected.TableSize; ++b) {
		NameSet::Node * node = selected.Table[b];
		while (node != nullptr) {
			NameSet::Node * const next = node->Next;
			delete node; // 0x7B6760, 0x7C8B3D
			node = next;
		}
		selected.Table[b] = nullptr;
	}
	selected.Count = 0;
	while (static_cast<unsigned>(selected.MinTableSize) < selected.TableSize && !selected.KeepSize) {
		selected.Shrink();
	}
	::operator delete(selected.Table); // 0x7C8B3D
	selected.Table = nullptr;
	cell->~ListCell(); // the two texts (0x7B6760 twice)
}

// gamemd 0x5DAFD0 NetShare::Refresh_Player_List_Jump() (?)
void NetShare::Refresh_Player_List_Jump()
{
	Refresh_Player_List(false); // xor cl, cl; jmp 0x5DAFE0
}
