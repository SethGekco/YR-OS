#include "platform/systemcall.h"
#include "ui/ownerdraw.h"

#include "game/globals.h"
#include "platform/com.h"
#include "platform/ime.h"
#include "platform/imestatus.h"
#include "platform/window.h"
#include "runtime/fixes.h"
#include "ui/webbrowser.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>

// The owner-drawn dialogs' input method and window list helpers (wave 14a,
// dialog pass).

WideChar OwnerDraw::IMECompositionString[0x101] = {}; // 0xB73318
int OwnerDraw::IMECompositionStringLength = 0;        // 0xB73564
int OwnerDraw::IMECompositionCursorPos = 0;           // 0xB73568
int OwnerDraw::IMEComposing = 0;                      // 0xB7356C
WideChar OwnerDraw::IMEResultString[0x116] = {};      // 0xB730EC

void * Unsorted::hIMC = nullptr; // 0xB7355C

WebBrowser * WebBrowser::Instance = nullptr; // 0xB72D0C

namespace {

// _mbsnbcnt (0x7CBB8D): the bytes of the first `count` characters of
// `text` (fewer at its terminator). The runtime reads lead bytes from the
// code page's table; this port's code page has none (one byte, one
// character), so it is the smaller of `count` and the length.
unsigned Mbs_Byte_Count(char const * text, unsigned count)
{
	unsigned bytes = 0;
	while (bytes < count && text[bytes] != '\0') {
		++bytes;
	}
	return bytes;
}

// wcslen (0x7CA405) on 16-bit units.
int Wide_Length(WideChar const * text)
{
	int length = 0;
	while (text[length] != 0) {
		++length;
	}
	return length;
}

} // namespace

// gamemd 0x777E00 OwnerDraw::CancelIMEComposition()
void OwnerDraw::CancelIMEComposition()
{
	IMECompositionString[0] = 0;
	IMECompositionStringLength = 0;
	IMECompositionCursorPos = 0;
	IMEComposing = 0;
	IMEResultString[0] = 0;
	if (Unsorted::hIMC != nullptr) {
		Platform::Ime_Notify(Unsorted::hIMC, 0x15, 4, 0); // ImmNotifyIME NI_COMPOSITIONSTR, CPS_CANCEL
	}
}

// gamemd 0x777EA0 OwnerDraw::UpdateIMECompositionString()
void OwnerDraw::UpdateIMECompositionString()
{
	IMECompositionString[0] = 0;
	IMECompositionStringLength = 0;
	IMECompositionCursorPos = 0;
	if (Unsorted::hIMC == nullptr) {
		return;
	}
	char bytes[0x204];
	long const count = Platform::Ime_Get_Composition_String(Unsorted::hIMC, 8, bytes, 0x200); // GCS_COMPSTR
	if (count <= 0) {
		return;
	}
	// FIX ImeCompositionBound: the executable ends the text at the count
	// IMM32 answers unchecked, past its buffer for an answer longer than
	// the 0x200 bytes it was given (IMM32 never gives one); this cuts it
	// there.
	bytes[!Fixes::Enabled || count < 0x200 ? count : 0x200] = '\0';
	int const widened = Platform::Multi_Byte_To_Wide(bytes, -1, IMECompositionString, 0x100); // CP_ACP
	IMECompositionString[0x100] = 0;
	int length;
	if (widened < 0) {
		length = 0; // MultiByteToWideChar answers 0, not less, on failure: kept as found
	} else {
		IMECompositionCursorPos
			= static_cast<int>(Platform::Ime_Get_Composition_String(Unsorted::hIMC, 0x80, nullptr, 0) & 0xFFFF); // GCS_CURSORPOS
		length = Wide_Length(IMECompositionString);
	}
	int const cursor = static_cast<int>(Mbs_Byte_Count(bytes, static_cast<unsigned>(IMECompositionCursorPos)));
	IMECompositionCursorPos = cursor;
	IMECompositionString[length] = 0;
	IMECompositionStringLength = length;
	if (cursor > length) {
		IMECompositionCursorPos = length;
	} else if (cursor < 0) {
		IMECompositionCursorPos = 0;
	}
}

// gamemd 0x778030 OwnerDraw::ServiceIMEMessage(HWND, UINT, WPARAM, LPARAM)
bool OwnerDraw::ServiceIMEMessage(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	switch (message) {
	case 0x10D: // WM_IME_STARTCOMPOSITION
		UpdateIMECompositionString(); // 0x777EA0
		IMEResultString[0] = 0;       // 0xB730EC, a word
		IMEComposing = 1;             // 0xB7356C
		break;
	case 0x10E: // WM_IME_ENDCOMPOSITION
		UpdateIMECompositionString();
		IMEComposing = 0;
		break;
	case 0x10F: // WM_IME_COMPOSITION
		UpdateIMECompositionString();
		break;
	case 0x281: // WM_IME_SETCONTEXT
	case 0x282: // WM_IME_NOTIFY
	case 0x285: // WM_IME_SELECT
	case 0x290: // WM_IME_KEYDOWN
	case 0x291: // WM_IME_KEYUP
		break;
	default:
		return false;
	}
	IMEResult = static_cast<int>(Platform_DefWindowProc(window, message, static_cast<unsigned long>(wParam),
		static_cast<long>(lParam))); // 0x7E1394; 0xB73570
	return true;
}

// gamemd 0x778170 OwnerDraw::IMEStub() (?)
void OwnerDraw::IMEStub()
{
}

// gamemd 0x778180 OwnerDraw::EnableIME() (?)
void OwnerDraw::EnableIME()
{
	if (Unsorted::hIMC != nullptr) { // 0xB7355C
		Platform::Ime_Associate_Context(Game::hWnd, Unsorted::hIMC); // 0xB73550; ImmAssociateContext 0x7C8A1C
	}
}

// gamemd 0x7781A0 OwnerDraw::DisableIME() (?)
void OwnerDraw::DisableIME()
{
	Platform::Ime_Associate_Context(Game::hWnd, nullptr); // 0xB73550; ImmAssociateContext 0x7C8A1C
}

// gamemd 0x7781B0 OwnerDraw::ConvertIMECharToWide(UINT, LPARAM)
WideChar OwnerDraw::ConvertIMECharToWide(unsigned code, long)
{
	char text[4];
	text[0] = static_cast<char>(code >> 8);
	if (text[0] == '\0') {
		text[0] = static_cast<char>(code);
		text[1] = '\0';
	} else {
		text[1] = static_cast<char>(code);
		text[2] = '\0';
	}
	// The original's answer is the whole dword the unit was written to;
	// its high word is never written (callers take the low word).
	WideChar unit = 0;
	int const units = Platform::Multi_Byte_To_Wide(text, static_cast<int>(std::strlen(text)), &unit, 1);
	return units == 1 ? unit : WideChar(0);
}

// gamemd 0x774070 OwnerDraw::IsWebBrowserVisible()
bool OwnerDraw::IsWebBrowserVisible()
{
	WebBrowser const * const browser = WebBrowser::Instance;
	return browser != nullptr && browser->Browser != nullptr && browser->IsShown; // +0x8, +0x40C
}

namespace {

// The growth of 0x622470, in line there (twice): twice the count, at
// least 10, zeroed, the old items copied over and their storage freed.
void Grow(OwnerDraw::ChildWindowList * list)
{
	int capacity = list->Count * 2;
	if (capacity < 10) {
		capacity = 10;
	}
	void ** const items = static_cast<void **>(::operator new(static_cast<size_t>(capacity) * sizeof(void *))); // 0x7C8E17
	std::memset(items, 0, static_cast<size_t>(capacity) * sizeof(void *));
	if (list->Items != nullptr) {
		std::memcpy(items, list->Items, static_cast<size_t>(list->Count) * sizeof(void *));
	}
	::operator delete(list->Items); // 0x7C8B3D
	list->Items = items;
	list->Capacity = capacity;
}

} // namespace

// gamemd 0x622470 OwnerDraw::CollectChildHwndProc(HWND, LPARAM)
int OPENYR_CALLBACK OwnerDraw::CollectChildHwndProc(void * window, ChildWindowList * list)
{
	if (list == nullptr) {
		return 1;
	}
	int const index = list->Count;
	if (list->Count >= list->Capacity) {
		Grow(list);
	}
	// Quirk kept: the test and the growth come twice (an insert at the end
	// in line); the second can never grow again.
	if (list->Count >= list->Capacity) {
		Grow(list);
	}
	if (index < list->Count) {
		std::memmove(&list->Items[index + 1], &list->Items[index],
			static_cast<size_t>(list->Count - index) * sizeof(void *)); // 0x7CA090, never taken
	}
	list->Items[index] = window;
	++list->Count;
	return 1;
}

// ---- Wave 26 (w26b13): the rest of the input method helpers.

// gamemd 0x777E40 OwnerDraw::AppendIMECandidate(HIMC, unsigned, char *, size_t) (?)
void OwnerDraw::AppendIMECandidate(void * context, unsigned index, char * buffer, std::size_t size)
{
	if (context == nullptr) {
		return;
	}
	unsigned const bytes = Platform::Ime_Get_Candidate_List(context, index, nullptr, 0); // 0x7C8A2E
	if (bytes == 0) {
		return;
	}
	unsigned char * const block = static_cast<unsigned char *>(std::malloc(bytes)); // 0x7C9430
	if (block == nullptr) {
		return;
	}
	if constexpr (Fixes::Enabled) {
		// FIX IMECandidateListRead: the executable reads the list from a
		// block it never fills and takes the selected entry's offset for
		// the text's address; this fills the block and reads the text at
		// the offset from it.
		Platform::Ime_Get_Candidate_List(context, index, block, bytes);
	}
	std::uint32_t count;     // +0x08 dwCount
	std::uint32_t selection; // +0x0C dwSelection
	std::memcpy(&count, block + 0x8, sizeof(count));
	std::memcpy(&selection, block + 0xC, sizeof(selection));
	if (count != 0 && selection < count) {
		std::uint32_t offset; // +0x18 dwOffset[selection]
		std::memcpy(&offset, block + 0x18 + static_cast<std::size_t>(selection) * 4, sizeof(offset));
		char const * text = reinterpret_cast<char const *>(static_cast<std::uintptr_t>(offset));
		if constexpr (Fixes::Enabled) {
			text = reinterpret_cast<char const *>(block + offset);
		}
		std::strncat(buffer, text, size); // 0x7CB550
		buffer[size - 1] = 0;
	}
	std::free(block); // 0x7C93E8
}

// gamemd 0x777F90 OwnerDraw::SendIMEResult(HWND) (?)
void OwnerDraw::SendIMEResult(void * window)
{
	if (Unsorted::hIMC == nullptr) { // 0xB7355C
		return;
	}
	char text[0x204];
	long const length = Platform::Ime_Get_Composition_String(Unsorted::hIMC, 0x800, text, 0x200); // GCS_RESULTSTR; 0x7C8A34
	if (length <= 0) {
		return;
	}
	text[length] = 0;
	WideChar wide[0x102];
	int count = Platform::Multi_Byte_To_Wide(text, static_cast<int>(std::strlen(text)), wide, 0x100); // 0x7E11C4
	if (count < 0) {
		count = 0;
	}
	wide[count] = 0;
	for (int i = 0; i < count; ++i) {
		unsigned const unit = static_cast<unsigned short>(wide[i]);
		Platform::Send_Message(window, 0x4D9, unit, static_cast<std::intptr_t>(unit)); // 0x7E14A4
	}
}

// gamemd 0x778130 OwnerDraw::CloseIME() (?)
void OwnerDraw::CloseIME()
{
	if (Unsorted::hIMC != nullptr) {
		Platform::Ime_Set_Open_Status(Unsorted::hIMC, 0); // 0x7C8A3A
	}
}

// gamemd 0x778150 OwnerDraw::OpenIME() (?)
void OwnerDraw::OpenIME()
{
	if (Unsorted::hIMC != nullptr) {
		Platform::Ime_Set_Open_Status(Unsorted::hIMC, 1);
	}
}
