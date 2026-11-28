// The abort box of the network wait (wave 20b, upper range): its dialog
// procedure, its kick buttons and its response bars. NetQueue::
// Wait_For_Players (event/netqueue.cpp) opens it.
#include "event/netqueue.h"
#include "drawing/drawing.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxmanagerclass.h"
#include "platform/time.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "runtime/fixes.h"
#include "session/netsharechat.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"

#include <cstdint>
#include <cstring>

int NetQueue::StallTicks = 0; // 0xB04890

// Its initializer (0x4E8180) stores 0xFF, 0, 0.
ColorStruct NetQueue::BarFrameColor = {InitialValues::g_a8eae4, InitialValues::g_a8eae5,
	InitialValues::g_a8eae6}; // 0xA8EAE4

namespace {

// The source file name the string table lookups pass (0x8374A0).
char const QueueSource[] = "D:\\ra2mdpost\\Queue.CPP";

// The box's controls by row: the name buttons (0x837300; rows 1 and 2
// swapped) and the response bars (0x837320).
int const NameIds[8] = {0x640, 0x642, 0x641, 0x643, 0x644, 0x645, 0x646, 0x647};
int const BarIds[8] = {0x648, 0x649, 0x64A, 0x64B, 0x64C, 0x64D, 0x64E, 0x64F};

void Put32(unsigned char * at, std::int32_t value)
{
	std::memcpy(at, &value, 4);
}

// The list's new last line kept in view: at most 50 lines (the first
// deleted past that), scrolled so the last shows.
void Scroll_List(void * list)
{
	std::intptr_t lines = Platform::Send_Message(list, 0x18B, 0, 0); // LB_GETCOUNT
	if (lines > 50) {
		Platform::Send_Message(list, 0x182, 0, 0); // LB_DELETESTRING
		--lines;
	}
	Platform::Send_Message(list, 0x197, static_cast<std::uintptr_t>(lines - 1), 0); // LB_SETTOPINDEX
}

} // namespace

// gamemd 0x64AAE0 NetQueue::Propose_Kick(HWND, int) (?)
void NetQueue::Propose_Kick(void * dialog, int slot)
{
	DynamicVectorClass<NodeNameType *> const & nodes = NodeNameType::Array; // 0xA8DA74
	if (slot < 0 || slot >= nodes.Count) { // 0xA8DA84
		return;
	}
	// "Propose_Kick_Player %d - %s. Local id is %d" (the node pointer for
	// the %s) to the compiled-out log, 0x4068E0.
	void * const list = Platform::Get_Dialog_Item(dialog, 0x651); // 0x7E14A8
	WideChar const * refusal = nullptr;
	if (slot == 0) {
		refusal = StringTable::LoadString("TXT_RECONNECT_KICK_SELF", nullptr, QueueSource, 0xD2F); // 0x734E60
	} else if (SessionClass::Instance.GameMode == 4 && WOL::Tournament != 0) { // 0xA8B238; 0xB779C4
		refusal = StringTable::LoadString("TXT_CANT_KICK", nullptr, QueueSource, 0xD39);
	}
	if (refusal != nullptr) {
		NetShare::List_Add_Text(-1, refusal, list); // 0x5E2820
		Scroll_List(list);
		return;
	}
	// The packet on the stack (esp+0x0C, 0x1C7 bytes go out): the command,
	// the name strncpy'd (20 characters), the target's house and the
	// player's. Its other bytes are whatever the stack held; zero here.
	unsigned char packet[0x1C8] = {};
	Put32(packet, 0x1C);
	std::strncpy(reinterpret_cast<char *>(packet + 4), WideToCharRing(nodes.Items[0]->Name), 0x14); // 0x7350C0; 0x7C91D0
	Put32(packet + 0x33, nodes.Items[0]->HouseIndex);    // +0x6F
	Put32(packet + 0x2F, nodes.Items[slot]->HouseIndex);
	for (int i = 1; i < nodes.Count; ++i) { // the count read each turn
		// "Sending kick proposal to %s" (the node pointer) to the log.
		IPXManagerClass::Instance.Send_Global_Message(packet, 0x1C7, 1, // 0xA8E9C0; 0x5410F0
			reinterpret_cast<IPXAddressClass const *>(nodes.Items[i]->Address), 0, 0); // +0x28
	}
	Vote_Kick(nodes.Items[0]->HouseIndex, nodes.Items[slot]->HouseIndex); // 0x64AD10
}

// gamemd 0x64A7B0 NetQueue::Paint_Bars(HWND) (?)
void NetQueue::Paint_Bars(void * dialog)
{
	// The row count read each turn, unbounded: past the eight bars the
	// executable reads its control table on into the next one.
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		if constexpr (Fixes::Enabled) {
			// FIX AbortBarsBound: the executable reads the bar ids of a
			// ninth and later node past its table of eight (the next
			// table's words); this draws at most eight.
			if (i >= 8) {
				break;
			}
		}
		LTRBStruct box{};
		UI::GetDisplayRect(Platform::Get_Dialog_Item(dialog, BarIds[i]), &box); // 0x7E14A8; 0x775690
		RectangleStruct const whole{box.Left, box.Top, box.Right - box.Left, box.Bottom - box.Top};
		SessionClass const & session = SessionClass::Instance;
		int connection = 0;
		if (session.GameMode != 1 && session.GameMode != 2) { // 0xA8B238
			connection = IPXManagerClass::Instance.Connection_Index(NodeNameType::Array.Items[i]->HouseIndex); // 0x541040; +0x6F
		}
		// An unknown connection (-1) reads the 0x18 bytes before WaitTimings.
		PlayerTiming const none{};
		PlayerTiming const * timingAt = &WaitTimings[connection]; // 0xAFA278
		if constexpr (Fixes::Enabled) {
			// FIX AbortBarsUnknownConnection: the executable reads the
			// record of connection -1 (the 0x18 bytes before WaitTimings,
			// other data C++ cannot reproduce); this reads zeros.
			if (connection < 0 || connection >= 7) {
				timingAt = &none;
			}
		}
		PlayerTiming const & timing = *timingAt;
		unsigned elapsed = 0;
		if (i != 0) {
			elapsed = static_cast<unsigned>(WaitTicks) - static_cast<unsigned>(timing.RoundTrip); // 0xAFA418; +0x0C
		}
		// The colours packed in line (RGB_To_Int's shifts, 0x8A0DD0 ..).
		unsigned color = Drawing::RGB_To_Int(0, 200, 0);
		if (elapsed > 240) {
			color = Drawing::RGB_To_Int(200, 200, 0);
			if (elapsed > 480) {
				color = Drawing::RGB_To_Int(200, 0, 0);
				// Sixtieths of a second since the player was heard, unsigned
				// 32-bit throughout (the products wrap).
				unsigned const heard = (Platform_TimeGetTime() * 60u - timing.LastTime * 60u) / 1000u; // 0x7E1530; +0x14
				if (heard < 420) {
					color = Drawing::RGB_To_Int(0, 0, 200);
					elapsed = heard;
				}
			}
		}
		int percent = 100 - static_cast<int>(elapsed * 100u / 1200u); // the product wraps at 32 bits
		if (percent <= 0) {
			percent = 0;
		}
		int width = whole.Width * percent / 100;
		if (width < 6) {
			width = 6;
		}
		// The frame's bytes packed in line with logical shifts (the same bits
		// as RGB_To_Int's for components 0 .. 255).
		ColorStruct const frame = BarFrameColor; // 0xA8EAE4 .. 0xA8EAE6
		unsigned const frameColor = Drawing::RGB_To_Int(frame.R, frame.G, frame.B);
		Surface * const surface = DSurface::Alternate; // 0x887310
		RectangleStruct clip{};
		surface->DrawRectEx(surface->GetRect(&clip), &whole, frameColor); // slots 30 and 21
		RectangleStruct const bar{whole.X + 2, whole.Y + 2, width - 4, whole.Height - 4};
		RectangleStruct fillClip{};
		surface->FillRectEx(*surface->GetRect(&fillClip), bar, color & 0xFFFF); // slots 30 and 4
	}
}

// gamemd 0x64AE50 NetQueue::Abort_Dialog_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t NetQueue::Abort_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	int * const result = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474; DWL_USER
	// The value written through DWL_USER's pointer unchecked.
	auto set_result = [result](int value) {
		if constexpr (Fixes::Enabled) {
			// FIX AbortProcNoResult: the executable writes the result
			// through DWL_USER's pointer unchecked (a fault without one);
			// this writes nothing then.
			if (result == nullptr) {
				return;
			}
		}
		*result = value;
	};
	SessionClass const & session = SessionClass::Instance;
	switch (message) {
	case 0x2: // WM_DESTROY
		UI::RemoveModelessDialog(dialog); // 0x5D4ED0
		return 0;
	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog); // 0x621E90
		Paint_Bars(dialog);
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 0;
	case 0x14: // WM_ERASEBKGND
		return 1;
	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;
	case 0x111: { // WM_COMMAND
		int const id = static_cast<int>(wParam & 0xFFFF);
		if (id >= 0x640 && id <= 0x647) {
			// The node of each button (the inverse of NameIds).
			static int const Slots[8] = {0, 2, 1, 3, 4, 5, 6, 7};
			Propose_Kick(dialog, Slots[id - 0x640]); // 0x64AAE0
		} else if (id == 2) { // IDCANCEL: Abort
			set_result(2);
		}
		return 0;
	}
	case 0x113: { // WM_TIMER
		if (session.GameMode != 4 || wParam != 1 || WOL::NetUtil == nullptr) { // 0xA8B238; 0xAC1170
			return 0;
		}
		if (WOL::PingsAsked < 5) { // 0xB77780
			// The handle goes into the dialog argument's stack slot, never
			// read after.
			int handle = 0;
			WOL::NetUtil->RequestPing(WOL::GameresHost, 1000, &handle); // slot +0x18; 0xB77930
			++WOL::PingsAsked;
		}
		int const ticks = ++StallTicks; // 0xB04890
		if (WOL::Tournament != 0) { // 0xB779C4
			if (!unknown_B0488C && ticks > 5 && WOL::PingsAnswered == 0) { // 0xB77CE0
				unknown_B0488C = true;
				++unknown_B04884;
			} else if (!unknown_B0488D && ticks > 10 && WOL::PingsAnswered == 0) {
				unknown_B0488D = true;
				++unknown_B04888;
			}
			if (unknown_B04884 > 5 || unknown_B04888 > 2) {
				unknown_B04878 = true;
				set_result(2);
				return 0;
			}
		}
		Platform::Timer_Set(dialog, 1, 1000); // SetTimer, 0x7E1494
		return 0;
	}
	case 0x497: { // the box's start message (WM_USER + 0x97)
		UI::AddModelessDialog(dialog); // 0x5D4E70
		for (int i = 0; i < 8; ++i) {
			Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, NameIds[i]), 0); // 0x7E14A0
			Platform::Enable_Window(Platform::Get_Dialog_Item(dialog, BarIds[i]), 0);
		}
		for (int i = 0; i < 8; ++i) {
			void * const name = Platform::Get_Dialog_Item(dialog, NameIds[i]);
			void * const bar = Platform::Get_Dialog_Item(dialog, BarIds[i]);
			if (i < NodeNameType::Array.Count) { // read each turn
				Platform::Send_Message(name, 0x4B2, 0, reinterpret_cast<std::intptr_t>(NodeNameType::Array.Items[i])); // 0x7E14A4
				Platform::Enable_Window(name, 1);
				Platform::Enable_Window(bar, 1);
			} else {
				Platform::Destroy_Window(name); // 0x7E13F4
				Platform::Destroy_Window(bar);
			}
		}
		if (session.GameMode == 4) {
			WOL::PingsAsked = 0;
			WOL::PingsAnswered = 0;
			unknown_B0488C = false;
			unknown_B0488D = false;
			StallTicks = 0;
			unknown_B04878 = false;
			Platform::Timer_Set(dialog, 1, 1000);
		}
		WWMouseClass::Instance->ShowCursor(); // 0x887640, slot 4
		return 0;
	}
	default:
		if (message >= 0x132 && message <= 0x138) { // WM_CTLCOLORMSGBOX .. WM_CTLCOLORSTATIC
			return reinterpret_cast<std::intptr_t>(Platform::Get_Stock_Object(4)); // 0x7E1094; BLACK_BRUSH
		}
		return 0;
	}
}
