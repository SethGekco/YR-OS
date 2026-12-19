// The window procedure every owner-drawn dialog and control is subclassed
// with (wave 26; ui/ownerdraw.h): OwnerDraw::DefaultHandler.
#include "platform/systemcall.h"
#include "ui/ownerdraw.h"

#include "bitfont/bitfont.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/gdi.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "platform/wintimer.h"
#include "runtime/fixes.h"
#include "runtime/wstring.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"
#include "ui/ownerdrawshims.h"
#include "ui/sessionipb.h"
#include "ui/ui.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>

int OwnerDraw::PaintDepth = 0;                       // 0xAC48DC
int OwnerDraw::PaintLeft = 0xFFFFFF;                 // 0x83367C
int OwnerDraw::PaintTop = 0xFFFFFF;                  // 0x833680
int OwnerDraw::PaintRight = 0;                       // 0xAC48E0
int OwnerDraw::PaintBottom = 0;                      // 0xAC48E4
bool OwnerDraw::AboutToCallSetWindowPos = false;     // 0xAC48E8
void * OwnerDraw::ComboDropActiveDropHwnd = nullptr;   // 0xAC48C0
void * OwnerDraw::ComboDropActiveParentHwnd = nullptr; // 0xAC48C4
bool OwnerDraw::LastFocused = true;                  // 0x833678

namespace {

using OwnerDraw::CountedArray;

// Modelling: CollectChildHwndProc (0x622470) goes to EnumChildWindows with
// its list as the LPARAM; this gives it the callback's type.
int Collect_Child(void * window, std::intptr_t list)
{
	return OwnerDraw::CollectChildHwndProc(window, reinterpret_cast<OwnerDraw::ChildWindowList *>(list));
}

// Every child of `window` (EnumChildWindows 0x7E14E4 with
// CollectChildHwndProc) into `children` (count, capacity, items zero first).
void Collect_Children(void * window, OwnerDraw::ChildWindowList & children)
{
	children = OwnerDraw::ChildWindowList{0, 0, nullptr};
	Platform::Enum_Child_Windows(window, &Collect_Child, reinterpret_cast<std::intptr_t>(&children));
}

// The list's items freed (0x7C8B3D, also when null), its count cleared
// first.
void Free_Children(OwnerDraw::ChildWindowList & children)
{
	children.Count = 0;
	::operator delete(static_cast<void *>(children.Items));
}

// The active window stack's removal of `target` (inline twice: message
// 0x4A9 and WM_DESTROY). Count steps walk the stack: an item that is not
// `target` moves the index on, one that is is removed there (memmove
// 0x7CA090 of the items after it; the index clamped into the stack first)
// and the stack shrinks (Shrink inline: once Count * 3 is at most
// Capacity). The steps are counted against the shrinking Count, so the
// last of several copies of `target` can stay (quirk kept).
void Remove_From_Stack(CountedArray<void *> & stack, void * target)
{
	int index = 0;
	for (int step = 0; step < stack.Count; ++step) {
		// The executable reads the item only for an index within the
		// stack, which it always is here (index <= step < Count).
		if (stack.Items[index] != target) {
			++index;
			continue;
		}
		if (stack.Count == 0) {
			continue;
		}
		int at = index < 0 ? 0 : index;
		if (at >= stack.Count) {
			at = stack.Count - 1;
		}
		std::memmove(stack.Items + at, stack.Items + at + 1,
			static_cast<std::size_t>(stack.Count - (at + 1)) * sizeof(void *)); // 0x7CA090
		--stack.Count;
		if (stack.Count * 3 <= stack.Capacity) {
			stack.Shrink(); // inline
		}
	}
}

// wcscmp (0x7CA5D3) on 16-bit units: negative, 0 or positive.
int Wide_Compare(WideChar const * left, WideChar const * right)
{
	for (;; ++left, ++right) {
		if (*left != *right) {
			return *left < *right ? -1 : 1;
		}
		if (*left == 0) {
			return 0;
		}
	}
}

// wcsncpy (0x7CA422): at most `count` units of `from`, the rest of the
// `count` filled with zeros.
void Wide_Copy_N(WideChar * to, WideChar const * from, std::size_t count)
{
	std::size_t i = 0;
	for (; i < count && from[i] != 0; ++i) {
		to[i] = from[i];
	}
	for (; i < count; ++i) {
		to[i] = 0;
	}
}

// The copy of the tooltip's saved background (DSurface::Primary's slot 2)
// and the surfaces' Lock and Unlock around a copy of the screen: the
// painted rectangle `from` of DSurface::Alternate onto `to` of the Primary,
// each surface locked at its corner first and unlocked after (the
// Alternate first).
void Copy_Screen(RectangleStruct const & to, RectangleStruct const & from)
{
	DSurface::Primary->Lock(0, 0);   // slot 23 (+0x5C); 0x887308
	DSurface::Alternate->Lock(0, 0); // 0x887310
	DSurface::Primary->CopyFromPart(&to, DSurface::Alternate, &from, false, true); // slot 2 (+0x08)
	DSurface::Alternate->Unlock();   // slot 24 (+0x60)
	DSurface::Primary->Unlock();
}

} // namespace

// gamemd 0x610CA0 OwnerDraw::DefaultHandler(HWND, UINT, WPARAM, LPARAM)
// gamemd 0x612860 OwnerDraw::DefaultHandler(HWND, UINT, WPARAM, LPARAM) (no function starts there: part of 0x610CA0)
std::intptr_t OPENYR_CALLBACK OwnerDraw::DefaultHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (message == 0x20) { // WM_SETCURSOR
		return 1;
	}
	if (ServiceIMEMessage(window, message, wParam, lParam)) { // 0x778030
		return GetIMEResult(); // 0x778120
	}
	// The window's owner-draw procedure (SubclassProcs, inline: 0xAC18C0,
	// KeyHash 0x624C80); 0 without one.
	std::uintptr_t procedure = 0; // [esp+0x20]
	if (std::uintptr_t const * const found = SubclassProcs.Find(window)) {
		procedure = *found;
	}
	// Its own procedure is looked up too (DialogProcs, inline: 0xAC1B48);
	// the answer is not used.
	(void)DialogProcs.Find(window);
	if (message == 0x105 && wParam == 9) { // WM_SYSKEYUP of VK_TAB
		Platform::Send_Message(Game::hWnd, 0x105, 9, lParam); // 0x7E14A4; 0xB73550
	}
	std::intptr_t result = 0; // [esp+0x10]
	int restoredTooltip = 0;  // [esp+0x6C]
	bool forward = true;      // [esp+0x14]
	int paintCount = 0;       // [esp+0x4C]

	// YRpp MessageProcessedGuard: the messages being handled, keyed by the
	// message and the window (a function-local static at 0xAC1858 built
	// here on the first call, guard bit 0 of 0xAC461C: 128 buckets,
	// Hash_Message_Key 0x600670, 0.2 and 0.8; its exit routine 0x612930,
	// the Dictionary destructor inline).
	// gamemd 0x612930 OwnerDraw::DefaultHandler guard exit routine (?)
	static Dictionary<MessageKey, bool> guard(0x80, &Hash_Message_Key);
	MessageKey const key{message, window}; // [esp+0x50]

	LTRBStruct start;      // [esp+0xBC]
	LTRBStruct windowRect; // [esp+0xAC]
	LTRBStruct area;       // [esp+0x7C] the window's display rectangle
	if constexpr (Fixes::Enabled) {
		// FIX DefaultHandlerRectsUnset: the executable reads its stack
		// (garbage C++ cannot reproduce) for the rectangles and the class
		// name when GetWindowRect, GetDisplayRect or GetClassNameA fails;
		// this makes them zero.
		start = LTRBStruct{};
		windowRect = LTRBStruct{};
		area = LTRBStruct{};
	}
	UI::GetDisplayRect(window, &start); // 0x775690
	Platform::Get_Window_Rect(window, &windowRect); // 0x7E13BC
	int const offsetX = windowRect.Left - start.Left; // [esp+0x74]
	int const offsetY = windowRect.Top - start.Top;   // [esp+0x78]

	// YRpp ActiveWindowStack (Count, Capacity, Items): a function-local
	// static at 0xAC1DE0, all zero on the first call (guard bit 1 of
	// 0xAC461C; its exit routine 0x612910, the CountedArray destructor
	// inline).
	// gamemd 0x612910 OwnerDraw::DefaultHandler stack exit routine (?)
	static CountedArray<void *> stack{0, 0, nullptr};
	if (stack.Count != 0) {
		void * top = nullptr;
		int const last = stack.Count - 1;
		if (last >= 0 && last < stack.Count) {
			top = stack.Items[last];
		}
		bool inside = false; // ebx: the top window, inside it, or no parent or id
		if (Platform::Get_Parent(window) == nullptr) { // 0x7E14EC
			inside = true;
		}
		if (Platform::Get_Window_Long(window, -12) <= 0) { // 0x7E1474; GWL_ID, signed
			inside = true;
		}
		for (void * at = window; at != nullptr; at = Platform::Get_Parent(at)) {
			if (at == top) {
				inside = true;
				break;
			}
		}
		bool passes = false; // edi
		if (message < 0x200 || message > 0x209) {
			passes = true;
		}
		if (message >= 0xA0 && message <= 0xA9) {
			passes = false;
		}
		if (message >= 0x100 && message <= 0x108) {
			passes = false;
		}
		if (message == 0x105 || message == 0x104 || message == 0x112 || message == 0x106) {
			passes = true;
		}
		if (message == 0x49B || message == 0x113 || message == 0x4AD) {
			passes = false;
		}
		if (!inside && !passes) {
			return 0;
		}
	}

	// Already being handled (the lookup inline, without the Count test):
	// dropped but for WM_COMMAND, WM_SYSKEYDOWN, WM_SYSKEYUP, WM_SYSCOMMAND
	// and WM_SYSCHAR.
	if (guard.Find(key) != nullptr && message != 0x111 && message != 0x104 && message != 0x105 && message != 0x112
		&& message != 0x106) {
		return 0;
	}
	bool removedValue = false; // [esp+0x1E]
	guard.Remove(key, &removedValue); // 0x625090
	// Insert inline: a node (operator new 0x10) holding true at the head
	// of its bucket, Count one more, Expand (0x6252F0) at a load of 0.8.
	guard.Insert(key, true);

	LTRBStruct client; // [esp+0xEC], not read
	Platform::Get_Client_Rect(window, &client); // 0x7E14C4
	UI::GetDisplayRect(window, &area);

	bool const painting = message == 0xF; // WM_PAINT; [esp+0x1F]
	if (painting && !DSurface::IsFocused) { // 0xA8ED80
		Platform::Validate_Rect(window, nullptr); // 0x7E1478
		guard.Remove(key, &removedValue);
		return 0;
	}
	if (DSurface::IsFocused && !LastFocused) {
		Platform::Invalidate_Rect(Game::hWnd, nullptr, 0); // 0x7E149C
	}
	LastFocused = DSurface::IsFocused;
	if (painting) {
		++PaintDepth;
		// The update rectangle moved by the display rectangle's corner;
		// nothing reads it after (quirk kept).
		LTRBStruct update;
		Platform::Get_Update_Rect(window, &update, 0); // 0x7E139C
		update.Left += area.Left;
		update.Right += area.Left;
		update.Top += area.Top;
		update.Bottom += area.Top;
		(void)update;
	}

	// The window's element (Dialogs, inline: 0xAC1B00, hash 0xAC1B18);
	// [esp+0x68], kept to the end.
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	OwnerDrawDialogElement * dialogElement = nullptr;
	void * dialog = nullptr;

	if (message == 0x4A0) {
		result = element != nullptr && element->LinkedWindow != nullptr ? 1 : 0;
		goto finish;
	}
	if (message == 0x49F) { // the device context's (lParam) state saved
		if (element == nullptr) {
			goto common;
		}
		void * const dc = reinterpret_cast<void *>(lParam);
		void * const old = Platform::Select_Object(dc, Platform::Get_Stock_Object(0xD)); // 0x7E105C; SYSTEM_FONT, 0x7E1094
		element->SavedObject = old; // +0x1E8
		Platform::Select_Object(dc, old);
		element->SetWord(0x1EC, Platform::Get_Bk_Mode(dc));                           // 0x7E1084
		element->SetWord(0x1F0, static_cast<int>(Platform::Get_Bk_Color(dc)));        // 0x7E1080
		element->SetWord(0x1F4, static_cast<int>(Platform::Get_Text_Color(dc)));      // 0x7E1088
		result = 1;
		goto finish;
	}
	if (message == 0x49E) { // and put back
		if (element == nullptr) {
			goto common;
		}
		void * const dc = reinterpret_cast<void *>(lParam);
		Platform::Select_Object(dc, element->SavedObject);                             // 0x7E105C
		Platform::Set_Bk_Mode(dc, element->Word(0x1EC));                               // 0x7E1074
		Platform::Set_Bk_Color(dc, static_cast<unsigned>(element->Word(0x1F0)));       // 0x7E107C
		Platform::Set_Text_Color(dc, static_cast<unsigned>(element->Word(0x1F4)));     // 0x7E106C
		result = 1;
		goto finish;
	}
	if (message == 0x49D) { // NeedsControlImage set, the old one answered
		if (element == nullptr) {
			goto common;
		}
		result = element->NeedsControlImage; // +0x20
		element->NeedsControlImage = static_cast<int>(lParam);
		if (element->LinkedWindow != nullptr && Dialogs.Count != 0) { // +0x0C; the lookup inline
			if (OwnerDrawDialogElement * const linked = Dialogs.Find(element->LinkedWindow)) {
				linked->NeedsControlImage = static_cast<int>(lParam);
			}
		}
		goto call;
	}
	if (message == 0x4A9) { // the window `wParam` (or this one) off the stack, back on top with lParam
		void * current = nullptr;
		int const last = stack.Count - 1;
		if (last >= 0 && last < stack.Count) {
			current = stack.Items[last];
		}
		result = reinterpret_cast<std::intptr_t>(current); // the old top
		void * const target = wParam != 0 ? reinterpret_cast<void *>(wParam) : window;
		Remove_From_Stack(stack, target);
		if (lParam != 0) {
			// Add inline: Grow (0x625990) when full, twice as the
			// executable asks (the second never grows); the items from
			// the end moved up (none: the place is the end).
			int const at = stack.Count;
			if (at >= stack.Capacity) {
				stack.Grow();
				if (stack.Count >= stack.Capacity) {
					stack.Grow();
				}
				if (at < stack.Count) {
					std::memmove(stack.Items + at + 1, stack.Items + at,
						static_cast<std::size_t>(stack.Count - at) * sizeof(void *)); // 0x7CA090
				}
			}
			// (The executable tests the place's address for null, a
			// placement new; it never is.)
			stack.Items[at] = target;
			++stack.Count;
			AboutToCallSetWindowPos = true;
			Platform::Set_Window_Pos(target, nullptr, 0, 0, 0, 0, 3); // 0x7E13F0; SWP_NOSIZE | SWP_NOMOVE
			AboutToCallSetWindowPos = false;
		}
		goto finish;
	}

common: // 0x611610
	if (stack.Count != 0) {
		if (message == 0x46) { // WM_WINDOWPOSCHANGING of a window on the stack
			if (AboutToCallSetWindowPos) {
				goto call;
			}
			int index = 0;
			void * current = nullptr;
			for (; index < stack.Count; ++index) {
				if (index >= 0 && index < stack.Count) {
					current = stack.Items[index];
				}
				if (current == window) {
					break;
				}
			}
			if (index >= stack.Count) {
				goto call;
			}
			auto * const position = reinterpret_cast<WindowPos *>(lParam);
			if (index == stack.Count - 1 && position->InsertAfter != nullptr && (position->Flags & 4) == 0) {
				position->InsertAfter = nullptr; // HWND_TOP
			} else {
				position->Flags |= 0x204; // SWP_NOZORDER | SWP_NOOWNERZORDER
			}
			Platform::Invalidate_Rect(window, nullptr, 0); // 0x7E149C
			result = 0;
			goto finish;
		}
		if (message == 2) { // WM_DESTROY: the window off the stack
			Remove_From_Stack(stack, window);
		}
	}

	// The window the tooltip is up for going (WM_NCDESTROY, WM_SHOWWINDOW,
	// WM_KILLFOCUS): its background put back and freed, the tooltip gone.
	if (window == TooltipBlitState.OwnerHwnd && (message == 0x82 || message == 0x18 || message == 8)
		&& TooltipBlitState.Active != 0) { // 0xAC1DD4, 0xAC1DCC
		RestoreTooltipBackground(); // inlined: 0x610B50
		if (TooltipBlitState.BackingSurface != nullptr) {
			delete TooltipBlitState.BackingSurface; // slot 0 with 1
		}
		TooltipBlitState.BackingSurface = nullptr;
		TooltipBlitState.Active = 0;
		TooltipBlitState.BackgroundRestored = 0;
	}

	if (message == 0x14) { // WM_ERASEBKGND
		result = 1;
		goto finish;
	}
	if (message == 7) { // WM_SETFOCUS
		if (procedure == OwnerDrawButtonHandler || procedure == ListBoxHandler) {
			Platform::Set_Focus(reinterpret_cast<void *>(wParam)); // 0x7E13CC
		}
		if (element == nullptr) {
			goto paint;
		}
		if (element->HasFocus == 0) { // +0x38
			CancelIMEComposition(); // 0x777E00
			element->HasFocus = 1;
		}
	} else if (message == 8) { // WM_KILLFOCUS
		bool write = true;
		if constexpr (Fixes::Enabled) {
			// FIX DefaultHandlerKillFocusUnlisted: the executable clears
			// HasFocus through null for a window not in Dialogs; this
			// writes nothing then.
			write = element != nullptr;
		}
		if (write) {
			element->HasFocus = 0;
		}
	} else if (message == 0x18 && wParam == 0) { // WM_SHOWWINDOW, hidden
		if (element == nullptr) {
			goto paint;
		}
		element->SetWord(0x1FC, 0);
	}
	if (element != nullptr) {
		if (message == 0x49C) { // ControlImage set, the old one answered
			result = reinterpret_cast<std::intptr_t>(element->ControlImage); // +0x14
			element->ControlImage = reinterpret_cast<Surface *>(lParam);
			goto finish;
		}
		if (message == 0x4AA) {
			result = element->Value018; // +0x18
			element->Value018 = lParam;
			goto finish;
		}
		if (message == 0x49A) {
			result = element->PointProbe; // +0x24
			element->PointProbe = lParam;
			goto finish;
		}
		if (element->PointProbe != 0 && (message == 0x113 || (message >= 0x200 && message <= 0x209))) {
			LTRBStruct rect;
			if constexpr (Fixes::Enabled) {
				rect = LTRBStruct{}; // (see FIX DefaultHandlerRectsUnset)
			}
			Platform::Get_Window_Rect(window, &rect); // 0x7E13BC
			Platform::Window_From_Point(Point2D{rect.Left, rect.Top}); // 0x7E1468; the answer not used
		}
	}

	// The text messages the owner-drawn boxes answer themselves.
	if (message == 0xC) { // WM_SETTEXT
		forward = false;
	} else if (message == 0xD || message == 0x189) { // WM_GETTEXT, LB_GETTEXT
		forward = false;
		result = 0;
	} else if (message == 0x143 || message == 0x14C || message == 0x158 || message == 0x14D || message == 0x14A
		|| message == 0x148 || message == 0x180 || message == 0x18F || message == 0x1A2 || message == 0x18C
		|| message == 0x181) {
		// CB_ADDSTRING, CB_FINDSTRING, CB_FINDSTRINGEXACT, CB_SELECTSTRING,
		// CB_INSERTSTRING, CB_GETLBTEXT, LB_ADDSTRING, LB_FINDSTRING,
		// LB_FINDSTRINGEXACT, LB_SELECTSTRING, LB_INSERTSTRING
		forward = false;
		result = -1;
	}
	if (element == nullptr) {
		goto tooltip;
	}
	switch (message) {
	case 0x4CE: // whether the element has no text set by 0x4B4
		result = element->HasText == 0 ? 1 : 0; // +0x2C
		forward = false;
		goto paint;

	case 0x4B5: { // the text, narrow, into lParam (wParam bytes)
		auto * const buffer = reinterpret_cast<char *>(lParam);
		if (buffer == nullptr) {
			goto paint;
		}
		buffer[0] = 0;
		if (element->TextBuffer == nullptr) { // +0x28
			goto paint;
		}
		WideToCharString(buffer, element->TextBuffer, static_cast<int>(wParam)); // 0x735090
		if (wParam != 0) { // unsigned
			buffer[wParam - 1] = 0;
		}
		goto paint;
	}

	case 0x4B3: { // the text, wide, into lParam (wParam units)
		auto * const buffer = reinterpret_cast<WideChar *>(lParam);
		if (buffer == nullptr) {
			goto paint;
		}
		buffer[0] = 0;
		if (element->TextBuffer == nullptr) {
			goto paint;
		}
		Wide_Copy_N(buffer, element->TextBuffer, wParam); // wcsncpy 0x7CA422
		if (static_cast<int>(wParam) > 0) { // signed
			buffer[wParam - 1] = 0;
		}
		goto paint;
	}

	case 0x4EB:
		element->Value050 = lParam; // +0x50
		goto paint;

	case 0x4B4: { // the text set from narrow lParam (HasText set)
		if (element->TextBuffer != nullptr) {
			::operator delete(element->TextBuffer); // 0x7C8B3D
			element->TextBuffer = nullptr;
		}
		auto const * const text = reinterpret_cast<char const *>(lParam);
		if (text != nullptr && text[0] != 0) {
			std::size_t const length = std::strlen(text);
			auto * const copy = static_cast<WideChar *>(::operator new(length * 2 + 2)); // 0x7C8E17
			element->TextBuffer = copy;
			// swprintf(L"%hs") (0x7CA564; 0x835874). Modelling: each byte
			// widened as the runtime's mbtowc does in its single-byte
			// locale.
			for (std::size_t i = 0; i <= length; ++i) {
				copy[i] = static_cast<WideChar>(static_cast<unsigned char>(text[i]));
			}
		}
		element->HasText = 1;
		goto paint;
	}

	case 0x4D1: // NewEditAsciiOnly set from wParam, the old one answered
		result = element->NewEditAsciiOnly; // +0x30
		element->NewEditAsciiOnly = static_cast<int>(wParam);
		forward = false;
		goto paint;

	case 0x4B2: { // the text set from wide lParam (HasText cleared)
		WideChar const * const old = element->TextBuffer;
		auto const * const text = reinterpret_cast<WideChar const *>(lParam);
		bool const either = !(old == nullptr && text == nullptr);
		bool const added = old == nullptr && text != nullptr;
		bool const dropped = old != nullptr && text == nullptr;
		bool const changed = added || dropped || (either && Wide_Compare(old, text) != 0); // wcscmp 0x7CA5D3
		element->SetTextBuffer(text); // inlined: 0x623560
		element->HasText = 0;
		// A typewriter text that runs (StaticDrawMode 1, +0xA8) stops.
		if (changed && element->StaticDrawMode == 1 && element->StaticAnimationRunning()) {
			Platform::Timer_Kill(window, 0); // 0x7E148C
			element->SetStaticAnimationRunning(false);
			Platform::Send_Message(window, 0x4EE, 0, 0); // 0x7E14A4
		}
		goto paint;
	}

	default:
		break;
	}

tooltip: // 0x611CBA: the tooltip control (0x695) of the parent told the window's text
	if (message == 0x200) { // WM_MOUSEMOVE
		void * const parent = Platform::Get_Parent(window); // 0x7E14EC
		void * const tip = Platform::Get_Dialog_Item(parent, 0x695); // 0x7E14A8
		if (tip != nullptr) {
			WideWstring text; // 0x7B66C0
			auto const packed = static_cast<std::uint32_t>(lParam);
			auto const position = static_cast<std::int32_t>((packed >> 16) << 16 | (packed & 0xFFFF));
			auto const value = static_cast<int>(Platform::Send_Message(window, 0x4E8, 0, position)); // 0x7E14A4
			text = GetTooltipText(parent, window, value); // 0x603F00 inline; 0x7B6720 twice, 0x7B68E0
			if (text.PeekBuffer()[0] == 0) { // wcscmp against u"" (0x7CA5D3; 0x887734)
				// GetTooltipText inline, the value -1.
				TooltipTextRequest request; // the text 0x7B66C0
				request.Control = window;
				request.Value = -1;
				Platform::Send_Message(parent, 0x4E9, 0, reinterpret_cast<std::intptr_t>(&request));
				text = WideWstring(request.Text); // 0x7B6720, 0x7B68E0
				if (text.PeekBuffer()[0] == 0) {
					char const * const label = GetTooltipStringLabel(parent, window); // 0x6040B0
					WideChar const * const found = label != nullptr
						? StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\ownrdraw.cpp", 0x7A5) // 0x734E60; 0x833730
						: u"";
					text = WideWstring(found); // 0x7B66D0
				}
			}
			Platform::Send_Message(tip, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text.PeekBuffer())); // 0x7B7140
		}
	}

paint: // 0x611EA1
	if (!painting || element == nullptr) {
		if (!forward) {
			goto after;
		}
		goto call;
	}
	if (element->NeedsControlImage != 0) { // +0x20: the procedure asked for its picture (0x4A5)
		Platform::Validate_Rect(window, nullptr);
		result = Platform::Call_Window_Proc(procedure, window, 0x4A5, wParam, lParam); // 0x7E1488 (no test for 0)
		goto after;
	}
	{
		// The tooltip's background put back when the outermost paint
		// covers it.
		LTRBStruct const tipBox{TooltipBlitState.Rect.X, TooltipBlitState.Rect.Y,
			TooltipBlitState.Rect.Width + TooltipBlitState.Rect.X + 1,
			TooltipBlitState.Rect.Height + TooltipBlitState.Rect.Y + 1}; // [esp+0x58]
		LTRBStruct overlap;
		if (PaintDepth == 1 && Platform::Intersect_Rect(&overlap, &area, &tipBox) != 0 // 0x7E147C
			&& RestoreTooltipBackground()) { // inlined: 0x610B50
			restoredTooltip = 1;
		}
		// The painted rectangle grown by the window's.
		if (PaintLeft >= area.Left) {
			PaintLeft = area.Left;
		}
		if (PaintTop >= area.Top) {
			PaintTop = area.Top;
		}
		if (PaintRight <= area.Right) {
			PaintRight = area.Right;
		}
		if (PaintBottom <= area.Bottom) {
			PaintBottom = area.Bottom;
		}
		// The dialog: the window or its nearest parent with a dialog
		// procedure (DWL_DLGPROC, GetWindowLongA 4), and its element.
		dialog = window; // [esp+0x14]
		while (dialog != nullptr && Platform::Get_Window_Long(dialog, 4) == 0) {
			dialog = Platform::Get_Parent(dialog);
		}
		if (dialog != nullptr && Dialogs.Count != 0) {
			dialogElement = Dialogs.Find(dialog);
		}
		bool callProcedure = false;
		if (dialog == window) {
			// (`dialogElement` is `element` here.) A dialog paints at
			// least once.
			paintCount = dialogElement->Word(0x1FC);
			if (paintCount < 1) {
				paintCount = 1;
			}
			callProcedure = true;
		} else if (dialogElement != nullptr) {
			paintCount = dialogElement->Word(0x1FC);
			callProcedure = paintCount >= 1;
		}
		if (!callProcedure) {
			Platform::Validate_Rect(window, nullptr);
			result = 1;
		} else {
			result = Platform::Call_Window_Proc(procedure, window, message, wParam, lParam); // 0x7E1488 (no test for 0)
			if (dialogElement != nullptr) {
				dialogElement->SetWord(0x1FC, paintCount);
			}
			// Every child repainted but the combo boxes' drop windows (own
			// procedure ComboDropWindowHandler): the last of those after
			// the rest, or else the open drop window of this dialog when
			// it overlaps the window.
			ChildWindowList children;
			Collect_Children(window, children); // 0x7E14E4; 0x622470
			void * current = nullptr;
			void * drop = nullptr;
			for (int i = 0; i < children.Count; ++i) {
				if (i >= 0 && i < children.Count) {
					current = children.Items[i];
				}
				std::uintptr_t own = 0;
				if (std::uintptr_t const * const found = DialogProcs.Find(current)) { // inline (0xAC1B48)
					own = *found;
				}
				if (own != ComboDropWindowHandler) {
					Platform::Invalidate_Rect(current, nullptr, 0); // 0x7E149C
					Platform::Update_Window(current); // 0x7E146C
				} else {
					drop = current;
				}
			}
			if (drop != nullptr) {
				Platform::Invalidate_Rect(drop, nullptr, 0);
				Platform::Update_Window(drop);
			} else if (ComboDropActiveDropHwnd != nullptr && ComboDropActiveParentHwnd == dialog) {
				LTRBStruct dropBox; // [esp+0x8C]
				if constexpr (Fixes::Enabled) {
					dropBox = LTRBStruct{}; // (see FIX DefaultHandlerRectsUnset)
				}
				UI::GetDisplayRect(ComboDropActiveDropHwnd, &dropBox);
				LTRBStruct covered;
				if (Platform::Intersect_Rect(&covered, &area, &dropBox) != 0) {
					Platform::Invalidate_Rect(ComboDropActiveDropHwnd, nullptr, 0);
					Platform::Update_Window(ComboDropActiveDropHwnd);
				}
			}
			Free_Children(children);
		}
		// The first dialog above (GW_HWNDPREV) that overlaps the window
		// repainted, for the outermost paint or a dialog's own.
		if (paintCount > 0) {
			void * other = dialog;
			for (;;) {
				if (window != dialog && PaintDepth != 1) {
					break;
				}
				if (other == nullptr) {
					break;
				}
				other = Platform::Get_Window(other, 3); // 0x7E14C8; GW_HWNDPREV
				if (other == nullptr) {
					break;
				}
				if (Platform::Get_Window_Long(other, 4) == 0) {
					continue;
				}
				LTRBStruct box; // [esp+0xDC]
				if constexpr (Fixes::Enabled) {
					box = LTRBStruct{}; // (see FIX DefaultHandlerRectsUnset)
				}
				UI::GetDisplayRect(other, &box);
				LTRBStruct covered;
				if (Platform::Intersect_Rect(&covered, &area, &box) == 0) {
					continue;
				}
				Platform::Invalidate_Rect(other, nullptr, 0);
				Platform::Update_Window(other);
				break;
			}
		}
		goto after;
	}

call: // 0x612318
	if (procedure != 0) {
		result = Platform::Call_Window_Proc(procedure, window, message, wParam, lParam); // 0x7E1488
	}

after: // 0x61234F
	if (message == 0x82) { // WM_NCDESTROY: the window's picture and entries freed
		if (OwnerDrawDialogElement * const gone = Dialogs.Find(window)) { // inline
			if (gone->CacheSurface != nullptr) { // +0x10
				delete gone->CacheSurface; // slot 0 with 1
				gone->CacheSurface = nullptr;
				--CacheSurfaceCount; // 0xAC48B4
			}
		}
		std::uintptr_t removedProcedure = 0; // [esp+0x3C]
		DialogProcs.Remove(window, &removedProcedure); // 0x6249A0 (0xAC1B48)
		{
			OwnerDrawDialogElement removed; // the constructor inline, the destructor 0x6233A0
			Dialogs.Remove(window, &removed); // 0x624CA0
		}
		SubclassProcs.Remove(window, &removedProcedure); // 0x6249A0 (0xAC18C0)
		std::intptr_t const info = Platform::Get_Window_Long(window, -21); // 0x7E1474; GWL_USERDATA
		if (info != 0) {
			::operator delete(reinterpret_cast<void *>(info)); // 0x7C8B3D
		}
		Platform::Set_Window_Long(window, -21, 0); // 0x7E1470
		SessionIpb::UnregisterHwnd(window); // 0x53E420
	}

finish: // 0x6124BD
	guard.Remove(key, &removedValue); // inline: KeyHash 0x625390, operator== 0x600680, Shrink 0x6258E0
	if (element != nullptr && painting) {
		if (Platform::Get_Window_Long(window, 4) != 0 && PaintDepth > 1) {
			element->SetWord(0x1FC, 2);
		}
		--PaintDepth;
		if (PaintDepth == 0) {
			// The outermost paint: what it painted copied onto the screen.
			if (element->NeedsControlImage == 0 && paintCount >= 1 && !IsWebBrowserVisible()) { // 0x774070
				int const left = PaintLeft;
				int const top = PaintTop;
				RectangleStruct from{left, top, PaintRight - left, PaintBottom - top}; // [esp+0x58]
				RectangleStruct to{left, top, PaintRight - left, PaintBottom - top};   // [esp+0x2C]
				if (element->Word(0x1FC) == 1) {
					// The first paint of a dialog: its open animation, the
					// rectangle read again, then every child told (0x4AF).
					element->SetWord(0x1FC, 2);
					if (Platform::Get_Window_Long(window, 4) != 0 && RunOpenAnimationIfNeeded(window)) { // 0x608260
						element->SetWord(0x1FC, 3);
					}
					RectangleStruct const again{PaintLeft, PaintTop, PaintRight - PaintLeft,
						PaintBottom - PaintTop}; // [esp+0x8C]
					to = RectangleStruct{PaintLeft + offsetX, PaintTop + offsetY, again.Width, again.Height};
					Copy_Screen(to, again);
					ChildWindowList children;
					Collect_Children(window, children);
					void * child = nullptr;
					for (int i = 0; i < children.Count; ++i) {
						if (i >= 0 && i < children.Count) {
							child = children.Items[i];
						}
						Platform::Send_Message(child, 0x4AF, 0, 0); // 0x7E14A4
					}
					Free_Children(children);
				} else {
					to.X = left + offsetX;
					to.Y = top + offsetY;
					char name[0x80]; // [esp+0x2FC]
					if constexpr (Fixes::Enabled) {
						name[0] = 0; // (see FIX DefaultHandlerRectsUnset)
					}
					Platform::Get_Class_Name(window, name, 0x80); // 0x7E14DC
					if (std::strcmp(name, "ComboBox") == 0) { // inline; 0x83370C
						Inset_Rect(&from, -1, -1); // 0x72AA10
						Inset_Rect(&to, -1, -1);
					}
					Copy_Screen(to, from);
				}
			}
			PaintRight = 0;
			PaintLeft = 0xFFFFFF;
			PaintTop = 0xFFFFFF;
			PaintBottom = 0;
		}
	}
	if (restoredTooltip != 0) {
		DrawTooltip(true); // 0x610950
	}
	if (message == 0x110) { // WM_INITDIALOG
		return 0;
	}
	return result;
}
