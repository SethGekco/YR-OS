#include "ui/inputmanagerclass.h"

#include "audio/audiobuffer.h"
#include "library/delta2.h"
#include "library/library.h"

#include "copyprotection/copyprotection.h"
#include "game/globals.h"
#include "platform/com.h"
#include "platform/keyboard.h"
#include "ui/tooltipmanager.h"
#include "ui/sessionipb.h"
#include "ui/ui.h"
#include "messagelist/messagelistclass.h"
#include "platform/windowops.h"
#include "platform/windowtext.h"
#include "platform/wintimer.h"
#include "super/chronoscreeneffect.h"
#include "runtime/vectorbuilt.h"
#include "ui/wwmouseclass.h"

#include <cstdint>
#include <cstring>

InputManagerClass * InputManagerClass::Instance = nullptr; // 0x87F770
int KeyStateMode = 0;                   // 0xAA0444
short RecordedKeyStates[256] = {};      // 0xAA0168

namespace {

// (index + 1) modulo 256 as the executable computes it: `and 0x800000FF`
// and the fix-up for a negative value, a signed remainder (the increment
// wraps as in 32-bit arithmetic).
int Next_Position(int index)
{
	return static_cast<int>(static_cast<unsigned>(index) + 1u) % 256;
}

} // namespace

// gamemd 0x54F720 InputManagerClass::DoSomething()
void InputManagerClass::DoSomething()
{
	if (Next_Position(field_318) != field_314) { // +0x318, +0x314
		Message_Pump(); // 0x5D4D50
	}
	int const written = field_318;
	field_314 = written;
	// Always true.
	if (Next_Position(written) != written) {
		Message_Pump();
	}
	field_314 = field_318;
}

// gamemd 0x54EE60 InputManagerClass::InputManagerClass() (?)
InputManagerClass::InputManagerClass()
{
	// field_8 and the key words are not written by the original; the
	// initializers above clear them here.
	field_0 = 0;
	field_4 = 0;
	field_C = 0;
	field_10 = 0;
	field_314 = 0;
	field_318 = 0;
	for (unsigned char & state : Keycodes_b) { // +0x14, 0x40 dwords
		state = 0;
	}
}

// gamemd 0x54EE50 InputManagerClass::Empty() (?)
void InputManagerClass::Empty()
{
}

// gamemd 0x54EFC0 InputManagerClass::Is_Mouse_Key(unsigned short) (?)
bool InputManagerClass::Is_Mouse_Key(unsigned short key)
{
	unsigned const low = key & 0xFF; // and ecx, 0xFF, then the word compared
	return low == 1 || low == 4 || low == 2;
}

// gamemd 0x54EFF0 InputManagerClass::Is_Character_Key(unsigned short) (?)
bool InputManagerClass::Is_Character_Key(unsigned short key)
{
	return (key & 0xFF) == 10; // CL
}

// gamemd 0x54F3D0 InputManagerClass::Put_Character_Message(unsigned char) (?)
bool InputManagerClass::Put_Character_Message(unsigned char character)
{
	if (Unsorted::UserInputLocked) { // 0xA8ED9C
		return true;
	}
	// The room in line: 0x100 less the distance between the positions.
	int const difference = field_318 - field_314; // +0x318, +0x314
	if (0x100 - (difference < 0 ? -difference : difference) < 2) {
		return false;
	}
	Put_Key_Message(10, false); // 0x54F200
	// Put_Element in line, the write position read again.
	int const next = Next_Position(field_318); // +0x318
	if (next != field_314) {                   // +0x314
		Keycodes_w[field_318] = character;     // +0x114
		field_318 = next;
	}
	return true;
}

// gamemd 0x54F610 InputManagerClass::Get_Element() (?)
unsigned short InputManagerClass::Get_Element()
{
	int const read = field_314; // +0x314
	if (read == field_318) {    // +0x318
		return 0;
	}
	unsigned short const value = Keycodes_w[read]; // +0x114
	field_314 = Next_Position(read);
	return value;
}

// gamemd 0x54F6F0 InputManagerClass::Pump_Unless_Full() (?)
void InputManagerClass::Pump_Unless_Full()
{
	if (Next_Position(field_318) != field_314) {
		Message_Pump(); // 0x5D4D50, a tail jump
	}
}

// gamemd 0x54F6B0 InputManagerClass::Is_Buffer_Full() const (?)
bool InputManagerClass::Is_Buffer_Full() const
{
	return Next_Position(field_318) == field_314;
}

// gamemd 0x54F6D0 InputManagerClass::Is_Buffer_Empty() const (?)
bool InputManagerClass::Is_Buffer_Empty() const
{
	return field_314 == field_318;
}

// gamemd 0x54F650 InputManagerClass::Peek_Element() const (?)
unsigned short InputManagerClass::Peek_Element() const
{
	// The high half of EAX is the read position's high half (0 for a
	// position in the ring).
	if (field_314 == field_318) {
		return 0;
	}
	return Keycodes_w[field_314]; // +0x114
}

// gamemd 0x54F1C0 InputManagerClass::Put_Element(unsigned short) (?)
bool InputManagerClass::Put_Element(unsigned short value)
{
	int const next = Next_Position(field_318);
	if (next == field_314) {
		return false;
	}
	Keycodes_w[field_318] = value;
	field_318 = next;
	return true;
}

// gamemd 0x54F670 InputManagerClass::Put(unsigned short) (?)
bool InputManagerClass::Put(unsigned short value)
{
	// The same body as Put_Element at an address of its own.
	int const next = Next_Position(field_318);
	if (next == field_314) {
		return false;
	}
	Keycodes_w[field_318] = value;
	field_318 = next;
	return true;
}

// gamemd 0x54F000 InputManagerClass::Check() (?)
unsigned short InputManagerClass::Check()
{
	if (Next_Position(field_318) != field_314) {
		Message_Pump(); // 0x5D4D50
	}
	if (field_314 == field_318) {
		return 0;
	}
	return Keycodes_w[field_314];
}

namespace {

// The executable's inlined take: the word at the read position, which moves
// on; 0 (and nothing moved) for an empty queue. `written` is the write
// position as the caller read it once.
unsigned short Take(InputManagerClass & self, int written)
{
	if (self.field_314 == written) {
		return 0;
	}
	unsigned short const value = self.Keycodes_w[self.field_314];
	self.field_314 = Next_Position(self.field_314);
	return value;
}

bool Is_Mouse_Button(unsigned key)
{
	unsigned const low = key & 0xFF;
	return low == 1 || low == 4 || low == 2;
}

// The part Get and Get_Next share once a key waits: the key taken, then a
// mouse button's two words or key 10's character.
unsigned short Take_Key(InputManagerClass & self)
{
	int const written = self.field_318; // read once
	unsigned short const key = Take(self, written);
	if (Is_Mouse_Button(key)) {
		int const x = Take(self, written);
		self.field_0 = x;  // +0x00
		int const y = Take(self, written);
		self.field_C = x;  // +0x0C
		self.field_4 = y;  // +0x04
		self.field_10 = y; // +0x10
	} else if ((key & 0xFF) == 10) {
		// The word goes into the low half of field_8 only.
		unsigned short const character = Take(self, written);
		self.field_8 = static_cast<int>((static_cast<unsigned>(self.field_8) & 0xFFFF0000u) | character);
	}
	return key;
}

// The distance test the mouse code makes: 256 minus the absolute
// difference of the two positions.
int Room(InputManagerClass const & self)
{
	int const difference = self.field_318 - self.field_314;
	return 0x100 - (difference < 0 ? -difference : difference);
}

} // namespace

// gamemd 0x54F050 InputManagerClass::Get() (?)
unsigned short InputManagerClass::Get()
{
	// Check() inlined, until it answers a key.
	do {
		if (Next_Position(field_318) != field_314) {
			Message_Pump();
		}
	} while (field_314 == field_318 || Keycodes_w[field_314] == 0);
	unsigned short waiting;
	do {
		do {
			if (!Is_Buffer_Full()) {
				Message_Pump();
			}
		} while (field_314 == field_318);
		waiting = Peek_Element();
	} while (waiting == 0);
	return Take_Key(*this);
}

// gamemd 0x54EE90 InputManagerClass::Get_Next() (?)
unsigned short InputManagerClass::Get_Next()
{
	for (;;) {
		if (!Is_Buffer_Full()) {
			Message_Pump();
		}
		if (field_314 == field_318 || Is_Buffer_Empty() || Keycodes_w[field_314] == 0) {
			continue;
		}
		break;
	}
	return Take_Key(*this);
}

// gamemd 0x53EC40 Set_Key_State(unsigned, bool) (?)
void Set_Key_State(unsigned key, bool released)
{
	if (KeyStateMode != 0) { // 0xAA0444
		// neg dl / sbb / and 0x8000 / add 0xFFFF8000: 0 for a released key,
		// 0x8000 for a pressed one.
		RecordedKeyStates[key & 0xFF] = static_cast<short>(released ? 0 : 0x8000);
	}
}

// gamemd 0x53EC70 Get_Key_State_Sync(unsigned) (?)
short Get_Key_State_Sync(unsigned key)
{
	if (KeyStateMode == 0) {
		return Platform::Keyboard_GetKeyState(static_cast<int>(key)); // GetKeyState, 0x7E13A8
	}
	return RecordedKeyStates[key & 0xFF];
}

// gamemd 0x54F200 InputManagerClass::Put_Key_Message(unsigned short, bool) (?)
bool InputManagerClass::Put_Key_Message(unsigned short key, bool released)
{
	if (ChronoScreenEffect::Active()) { // 0x53BAD0
		return true;
	}
	if (Unsorted::UserInputLocked && key != 0x1B) { // 0xA8ED9C
		return true;
	}
	Set_Key_State(key, released); // 0x53EC40
	unsigned short const low = key & 0xFF;
	if (low != 1 && low != 4 && low != 2 && low != 10) {
		if ((Get_Key_State_Sync(0x10) & 0x8000) != 0) { // VK_SHIFT
			key |= 0x100;
		}
		if ((Get_Key_State_Sync(0x11) & 0x8000) != 0) { // VK_CONTROL
			key |= 0x200;
		}
		if ((Get_Key_State_Sync(0x12) & 0x8000) != 0) { // VK_MENU
			// The whole word is compared: Alt with plain Tab only.
			if (key == 9) {
				return true;
			}
			key |= 0x400;
		}
	}
	if (released) {
		key |= 0x800;
	}
	return Put_Element(key);
}

// gamemd 0x54F2F0 InputManagerClass::Put_Mouse_Message(unsigned short, int, int, bool) (?)
bool InputManagerClass::Put_Mouse_Message(unsigned short key, int x, int y, bool released)
{
	if (Unsorted::UserInputLocked) {
		return true;
	}
	if (Room(*this) > 2 && Is_Mouse_Button(key)) {
		Put_Key_Message(key, released); // 0x54F200
		// Put_Element inlined twice, the low words.
		Put_Element(static_cast<unsigned short>(x));
		Put_Element(static_cast<unsigned short>(y));
		return true;
	}
	return false;
}

// gamemd 0x54F450 InputManagerClass::To_ASCII(unsigned short) (?)
unsigned char InputManagerClass::To_ASCII(unsigned short key)
{
	if ((key & 0x800) != 0) {
		return 0;
	}
	unsigned const low = key & 0xFF;
	if (low == 0x24) {
		return 8;
	}
	if (low == 0x23) {
		return 0x5C;
	}
	if ((key & 0x100) != 0) {
		Keycodes_b[0x10] = 0x80; // +0x24
	}
	if ((key & 0x200) != 0) {
		Keycodes_b[0x11] = 0x80; // +0x25
	}
	if ((key & 0x400) != 0) {
		Keycodes_b[0x12] = 0x80; // +0x26
	}
	// The whole key word, bits and all, goes to both calls. The original's
	// character buffer is not initialized; only a byte ToAscii wrote is
	// read.
	unsigned const scan = Platform::Keyboard_MapVirtualKey(key, 0); // MapVirtualKeyA, 0x7E13E8
	unsigned short characters = 0;
	int const count = Platform::Keyboard_ToAscii(key, scan, Keycodes_b, &characters, 0); // ToAscii, 0x7E13E4
	if ((key & 0x100) != 0) {
		Keycodes_b[0x10] = 0;
	}
	if ((key & 0x200) != 0) {
		Keycodes_b[0x11] = 0;
	}
	if ((key & 0x400) != 0) {
		Keycodes_b[0x12] = 0;
	}
	return count == 1 ? static_cast<unsigned char>(characters) : 0;
}

// gamemd 0x54F530 InputManagerClass::Key_Character(unsigned) (?)
unsigned char InputManagerClass::Key_Character(unsigned key)
{
	if ((key & 0x800) != 0) {
		return 0;
	}
	// The byte table at 0x54F59C over keys 8 to 0x24.
	switch (key & 0xFF) {
	case 8:
	case 13:
	case 27:
		return static_cast<unsigned char>(key & 0xFF);
	case 10: {
		unsigned char character = static_cast<unsigned char>(field_8); // +0x08
		if (character == 13) {
			character = 0;
		}
		field_8 = static_cast<int>(static_cast<unsigned>(field_8) & 0xFFFF0000u); // the word cleared
		return character;
	}
	case 0x23:
		return 0x5C;
	case 0x24:
		return 8;
	default:
		return 0;
	}
}

// gamemd 0x54F790 InputManagerClass::Message_Handler(HWND, unsigned, WPARAM, LPARAM) (?)
bool InputManagerClass::Message_Handler(void * window, unsigned message, unsigned wParam, long lParam)
{
	// The position for the mouse messages, made before the message is
	// looked at.
	unsigned const bits = static_cast<unsigned>(lParam);
	Point2D point{static_cast<int>(bits & 0xFFFF), static_cast<int>(bits >> 16)};
	Platform::Client_To_Screen(window, &point); // ClientToScreen, 0x7E14B8; the answer is not looked at
	int x = point.X;
	int y = point.Y;
	if (WWMouseClass::Instance != nullptr) { // 0x887640
		WWMouseClass::Instance->func_44(&x, &y); // slot 17
	}
	// Unsorted::UserInputLocked (0xA8ED9C) is read anew at each use.
	switch (message) {
	case 0x100: // WM_KEYDOWN
	case 0x104: // WM_SYSKEYDOWN
		if (wParam != 0x91 && (bits & 0x40000000u) == 0) {
			Put_Key_Message(static_cast<unsigned short>(wParam), false);
		}
		break;
	case 0x101: // WM_KEYUP
	case 0x105: // WM_SYSKEYUP
		Put_Key_Message(static_cast<unsigned short>(wParam), true);
		break;
	case 0x102: // WM_CHAR
		if (MessageListClass::Instance.IsEdit && !Unsorted::UserInputLocked && Room(*this) >= 2) { // 0xA8BC79
			Put_Key_Message(10, false);
			// LIBRARY Delta2 (Phobos 0.2): the keyboard layout's character.
			Put_Element(Library::Points ? Library::Delta2::Typed_Char(wParam & 0xFF) : static_cast<unsigned short>(wParam & 0xFF));
		}
		break;
	case 0x201: // WM_LBUTTONDOWN
	case 0x202: // WM_LBUTTONUP
	case 0x203: // WM_LBUTTONDBLCLK
		for (int pass = 0; pass < 2; ++pass) {
			bool const released = message == 0x202 || (message == 0x203 && pass == 1);
			if (!Unsorted::UserInputLocked && Room(*this) >= 3) {
				Put_Key_Message(1, released);
				if (!Is_Buffer_Full()) {
					Put(static_cast<unsigned short>(x)); // 0x54F670
				}
				Put_Element(static_cast<unsigned short>(y)); // 0x54F1C0
			}
			if (message != 0x203) {
				break;
			}
		}
		break;
	case 0x204: // WM_RBUTTONDOWN
		Put_Mouse_Message(2, x, y, false);
		break;
	case 0x205: // WM_RBUTTONUP
		Put_Mouse_Message(2, x, y, true);
		break;
	case 0x206: // WM_RBUTTONDBLCLK
		Put_Mouse_Message(2, x, y, false);
		Put_Mouse_Message(2, x, y, true);
		break;
	case 0x207: // WM_MBUTTONDOWN
	case 0x208: // WM_MBUTTONUP
	case 0x209: // WM_MBUTTONDBLCLK
		for (int pass = 0; pass < 2; ++pass) {
			bool const released = message == 0x208 || (message == 0x209 && pass == 1);
			if (!Unsorted::UserInputLocked && Room(*this) >= 3) {
				Put_Key_Message(4, released);
				Put_Element(static_cast<unsigned short>(x));
				Put_Element(static_cast<unsigned short>(y));
			}
			if (message != 0x209) {
				break;
			}
		}
		break;
	default: // WM_DEADCHAR and every other message
		return false;
	}
	Platform_DefWindowProc(window, message, wParam, lParam); // DefWindowProcA, 0x7E1394
	return true;
}

// gamemd 0x53EC90 Get_Key_State(unsigned) (?)
short Get_Key_State(unsigned key)
{
	if (KeyStateMode == 0) { // 0xAA0444
		// GetAsyncKeyState takes the whole register.
		return Platform::Keyboard_GetAsyncKeyState(static_cast<int>(key));
	}
	return RecordedKeyStates[key & 0xFF]; // 0xAA0168
}

// gamemd 0x54F5C0 InputManagerClass::IsKeyPressed(int)
bool InputManagerClass::IsKeyPressed(int key)
{
	unsigned code = static_cast<unsigned>(key) & 0xFF;
	if ((code == 1 || code == 2) && Platform::Keyboard_GetSwapButtonMetric() == 1) { // GetSystemMetrics(SM_SWAPBUTTON)
		code = code == 1 ? 2 : 1;
	}
	return Get_Key_State(code & 0xFFFF) != 0; // 0x53EC90
}

// The static constructor builds the empty vector (vtable 0x7EECCC; no
// items, IsInitialized set, growth 10); its atexit destructor is 0x5D4D10.
// gamemd 0x5D4CD0 Accelerators initializer (?)
// gamemd 0x5D4D10 Accelerators exit routine (?)
DynamicVectorClass<AcceleratorTracker> Accelerators;

char ModelessDialogTitle[100] = {}; // 0xABFCD0

// gamemd 0x5D4F20 Find_Modeless_Dialog(char const *) (?)
void * Find_Modeless_Dialog(char const * title)
{
	for (int i = 0; i < UI::ModelessDialogs.Count; ++i) { // 0xABFCA0
		Platform::Get_Window_Text(UI::ModelessDialogs.Items[i], ModelessDialogTitle, 99); // 0x7E150C; 0xABFC94
		if (std::strcmp(ModelessDialogTitle, title) == 0) { // in line
			return UI::ModelessDialogs.Items[i];
		}
	}
	return nullptr;
}

// gamemd 0x5D4FA0 Add_Accelerator(HWND, HACCEL) (?)
void Add_Accelerator(void * window, void * accelerator)
{
	// AddItem in line: when full, a vector that owns no storage of its own
	// with some (IsAllocated, 0xABFCC5) or without a growth step does not
	// grow; else SetCapacity (slot 2) by the step, and a failure adds
	// nothing.
	Accelerators.AddItem(AcceleratorTracker{accelerator, window});
}

// gamemd 0x5D5010 Remove_Accelerator(HACCEL) (?)
void Remove_Accelerator(void * accelerator)
{
	int i = 0;
	for (; i < Accelerators.Count; ++i) { // 0xABFCC8
		if (Accelerators.Items[i].Accelerator == accelerator) { // 0xABFCBC
			break;
		}
	}
	if (i >= Accelerators.Count) {
		return;
	}
	--Accelerators.Count;
	for (; i < Accelerators.Count; ++i) {
		Accelerators.Items[i] = Accelerators.Items[i + 1];
	}
}
bool (*MessageFilter)(Platform::Message * message) = nullptr; // 0xABFD34
int MessagePumpCount = 0;                                    // 0xAA0430

bool operator==(AcceleratorTracker const & left, AcceleratorTracker const & right)
{
	return left.Accelerator == right.Accelerator && left.Window == right.Window;
}

namespace {

// A message as the executable's MSG, 7 words (0x1C bytes): hwnd, message,
// wParam, lParam, time, pt.x, pt.y.
void Message_Words(Platform::Message const & message, std::int32_t * words)
{
	words[0] = static_cast<std::int32_t>(reinterpret_cast<std::intptr_t>(message.Window));
	words[1] = static_cast<std::int32_t>(message.Id);
	words[2] = static_cast<std::int32_t>(message.WParam);
	words[3] = static_cast<std::int32_t>(message.LParam);
	words[4] = static_cast<std::int32_t>(message.Time);
	words[5] = message.X;
	words[6] = message.Y;
}

void Words_Message(std::int32_t const * words, Platform::Message & message)
{
	message.Window = reinterpret_cast<void *>(static_cast<std::intptr_t>(words[0]));
	message.Id = static_cast<unsigned>(words[1]);
	message.WParam = static_cast<std::uint32_t>(words[2]);
	message.LParam = words[3];
	message.Time = static_cast<unsigned>(words[4]);
	message.X = words[5];
	message.Y = words[6];
}

} // namespace

// gamemd 0x53E770 Peek_Message(MSG *, HWND, unsigned, unsigned, unsigned) (?)
int Peek_Message(Platform::Message * message, void * window, unsigned first, unsigned last, unsigned remove)
{
	using namespace SessionIpb;
	// (The critical section 0xAA0400 the executable takes around the
	// cursor's moves, and 0xAA0418 around stopping, are left out: one
	// thread here.)
	// A POINT; playback reads a recorded cursor into it. (Not set before in
	// the original when not recording: a record cut short would leave
	// stack bytes; 0 here.)
	std::int32_t point[2] = {0, 0};
	if (KeyStateMode == 1 && WWMouseClass::Instance != nullptr) { // 0xAA0444; 0x887640
		// Recording: the cursor, made relative to the mouse's confining
		// rectangle (slot 17), is recorded when it moved.
		Point2D screen{0, 0};
		Platform::Get_Cursor_Pos(&screen); // 0x7E13C0
		point[0] = screen.X;
		point[1] = screen.Y;
		CursorX = screen.X; // 0xAA0434
		CursorY = screen.Y; // 0xAA0438
		WWMouseClass::Instance->func_44(&CursorX, &CursorY); // slot 17
		if (CursorX != LastCursorX || CursorY != LastCursorY) { // 0xAA043C, 0xAA0440
			std::int32_t record[5];
			record[0] = Unsorted::CurrentFrame; // 0xA8ED84
			record[1] = MessagePumpCount;       // 0xAA0430
			record[2] = 1;
			WWMouseClass::Instance->SetCoords(Point2D{CursorX, CursorY}); // slot 14
			record[3] = CursorX;
			record[4] = CursorY;
			LastCursorX = CursorX;
			LastCursorY = CursorY;
			WriteCursor->CopyBytes(record, 0x14); // 0xAA0460; 0x408EE0
		}
	}

	for (;;) {
		if (KeyStateMode != 2) {
			int const found = Platform::Peek_Window_Message(message, window, first, last, remove); // PeekMessageA, 0x7E1484
			if (KeyStateMode != 1 || found == 0) {
				return found;
			}
			// Recording: a message of a registered window is recorded with
			// the window's index (SessionIpb::Window_Index, inline). Any
			// other is taken off the queue and the next one read: it is
			// never handed out (a quirk).
			int const index = Window_Index(message->Window);
			if (index >= 0) {
				std::int32_t record[10];
				record[0] = Unsorted::CurrentFrame;
				record[1] = MessagePumpCount;
				record[2] = 0;
				Message_Words(*message, record + 3);
				record[3] = index;
				WriteCursor->CopyBytes(record, 0x28);
				return found;
			}
			if (remove == 0) {
				Platform::Peek_Window_Message(message, window, first, last, 1); // PM_REMOVE
			}
			continue;
		}

		// Playback: the messages waiting are taken off the queue; Escape
		// pressed stops the playback (SessionIpb::Stop, inline), a paint
		// is dispatched, the rest are dropped.
		bool stopped = false;
		while (Platform::Peek_Window_Message(message, nullptr, 0, 0, 1) != 0) {
			if (message->Id == 0x100 && message->WParam == 0x1B) { // WM_KEYDOWN, VK_ESCAPE
				Stop();
				stopped = true;
				break;
			}
			if (message->Id == 0xF) { // WM_PAINT
				Platform_DispatchMessage(message); // 0x7E14C0
			}
		}
		if (stopped) {
			continue;
		}
		// The next record: its header is read once at least 12 bytes are
		// in the buffer; while fewer are (and the file has more) the
		// executable spins here waiting for the streamer thread. With
		// nothing left and the file at its end the playback stops.
		for (;;) {
			if (RecordPending == 0) { // 0xAA0478
				int const left = ReadCursor->Left(); // 0xAA0464; 0x409320
				if (left == 0) {
					if (EndOfFile != 0) { // 0xAA046C
						break;
					}
					continue;
				}
				if (static_cast<unsigned>(left) < 12u) {
					continue;
				}
				ReadCursor->CopyBytes(&NextRecord, 12); // 0xAA0368
				RecordPending = 1;
			}
			// Not before the pump count it was recorded at.
			if (static_cast<unsigned>(NextRecord.PumpCount) > static_cast<unsigned>(MessagePumpCount)) { // 0xAA036C
				return 0;
			}
			RecordPending = 0;
			if (NextRecord.Kind == 1) { // 0xAA0370
				ReadCursor->CopyBytes(point, 8);
				CursorX = point[0];
				CursorY = point[1];
				if (WWMouseClass::Instance != nullptr) {
					WWMouseClass::Instance->SetCoords(Point2D{point[0], point[1]}); // slot 14
				}
				continue;
			}
			std::int32_t words[7];
			ReadCursor->CopyBytes(words, 0x1C);
			Words_Message(words, *message);
			// The window from its index (SessionIpb::Index_Window, inline);
			// a message of a window no longer there is dropped.
			message->Window = Index_Window(words[0]);
			if (message->Window != nullptr) {
				return 1; // not recording: the answer as it stands
			}
		}
		Stop();
	}
}

// gamemd 0x53E730 Get_Message(MSG *, HWND, unsigned, unsigned) (?)
int Get_Message(Platform::Message * message, void * window, unsigned first, unsigned last)
{
	int found;
	do {
		found = Peek_Message(message, window, first, last, 1); // PM_REMOVE
	} while (found == 0);
	if (message->Id == 0x12) { // +0x04, WM_QUIT
		return 0;
	}
	return found;
}

// gamemd 0x5D4D50 Message_Pump() (?)
void Message_Pump()
{
	if (Game::hWnd == nullptr) { // 0xB73550
		return;
	}
	++MessagePumpCount;
	// The MSG on the stack is not initialized in the original; the reader
	// fills it before anything looks at it.
	Platform::Message message;
	int waiting = Peek_Message(&message, nullptr, 0, 0, 0);
	while (waiting != 0) {
		if (Get_Message(&message, nullptr, 0, 0) == 0) {
			return;
		}
		CopyProtection::DispatchLauncherMessage(&message); // 0x49F740
		if (ToolTipManager::GameInstance != nullptr) { // 0x887368
			// MERGE: the tooltips take the same MSG under their own type;
			// they read only the message and wParam.
			ToolTipManager::WindowMessage const copy{message.Window, message.Id,
				static_cast<unsigned>(message.WParam), static_cast<long>(message.LParam), message.Time,
				Point2D{message.X, message.Y}};
			ToolTipManager::GameInstance->ProcessMessage(&copy); // 0x724200
		}
		bool taken = false;
		// The counts are read again on every round.
		for (int i = 0; !taken && i < UI::ModelessDialogs.Count; ++i) {
			taken = Platform_IsDialogMessage(UI::ModelessDialogs.Items[i], &message) != 0;
		}
		for (int i = 0; !taken && i < Accelerators.Count; ++i) {
			AcceleratorTracker const & tracker = Accelerators.Items[i];
			taken = Platform_TranslateAccelerator(tracker.Window, tracker.Accelerator, &message) != 0;
		}
		if (!taken && (MessageFilter == nullptr || !MessageFilter(&message))) {
			Platform_TranslateMessage(&message);
			Platform_DispatchMessage(&message);
		}
		waiting = Peek_Message(&message, nullptr, 0, 0, 0);
	}
}

// The vector functions the executable holds for AcceleratorTracker: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x5D5780 VectorClass<AcceleratorTracker>::~VectorClass() (deleting)
// gamemd 0x5D57D0 DynamicVectorClass<AcceleratorTracker>::~DynamicVectorClass() (deleting)
template VectorClass<AcceleratorTracker>::~VectorClass();
// gamemd 0x5D53B0 VectorClass<AcceleratorTracker>::operator==(VectorClass<AcceleratorTracker> const &) const
template bool VectorClass<AcceleratorTracker>::operator==(VectorClass<AcceleratorTracker> const &) const;
// SetCapacity is not the template's: every element of the new storage,
// a caller's buffer included, is built as zeroes (both words) before the
// old items are copied over (runtime/vectorbuilt.h).
// gamemd 0x5D5410 VectorClass<AcceleratorTracker>::SetCapacity(int, AcceleratorTracker *)
template<>
bool VectorClass<AcceleratorTracker>::SetCapacity(int capacity, AcceleratorTracker * items)
{
	return Vector_SetCapacityBuilt(*this, capacity, items);
}
// gamemd 0x5D55A0 DynamicVectorClass<AcceleratorTracker>::SetCapacity(int, AcceleratorTracker *)
template<>
bool DynamicVectorClass<AcceleratorTracker>::SetCapacity(int capacity, AcceleratorTracker * items)
{
	return DynamicVector_SetCapacityBuilt(*this, capacity, items);
}
// gamemd 0x5D5500 VectorClass<AcceleratorTracker>::Clear()
template void VectorClass<AcceleratorTracker>::Clear();
// gamemd 0x5D50E0 DynamicVectorClass<AcceleratorTracker>::Clear()
template void DynamicVectorClass<AcceleratorTracker>::Clear();
// gamemd 0x5D5530 VectorClass<AcceleratorTracker>::FindItemIndex(AcceleratorTracker const &) const
template int VectorClass<AcceleratorTracker>::FindItemIndex(AcceleratorTracker const &) const;
// gamemd 0x5D56A0 DynamicVectorClass<AcceleratorTracker>::FindItemIndex(AcceleratorTracker const &) const
template int DynamicVectorClass<AcceleratorTracker>::FindItemIndex(AcceleratorTracker const &) const;
// gamemd 0x5D5580 VectorClass<AcceleratorTracker>::GetItemIndex(AcceleratorTracker const *) const
// gamemd 0x5D5110 VectorClass<AcceleratorTracker>::GetItemIndex(AcceleratorTracker const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<AcceleratorTracker>::GetItemIndex(AcceleratorTracker const *) const;
// gamemd 0x5D5130 VectorClass<AcceleratorTracker>::GetItem(int) const
template AcceleratorTracker VectorClass<AcceleratorTracker>::GetItem(int) const;
