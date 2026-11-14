#include "ui/inputmanagerclass.h"

#include "copyprotection/copyprotection.h"
#include "game/globals.h"
#include "platform/com.h"
#include "platform/keyboard.h"
#include "runtime/pending.h"
#include "ui/tooltipmanager.h"
#include "ui/ui.h"
#include "messagelist/messagelistclass.h"
#include "platform/windowops.h"
#include "super/chronoscreeneffect.h"
#include "ui/wwmouseclass.h"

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
			Put_Element(static_cast<unsigned short>(wParam & 0xFF));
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
DynamicVectorClass<AcceleratorTracker> Accelerators;
bool (*MessageFilter)(Platform::Message * message) = nullptr; // 0xABFD34
int MessagePumpCount = 0;                                    // 0xAA0430

bool operator==(AcceleratorTracker const & left, AcceleratorTracker const & right)
{
	return left.Accelerator == right.Accelerator && left.Window == right.Window;
}

// pending 0x53E770 Peek_Message(MSG *, HWND, unsigned, unsigned, unsigned) (?)
int Peek_Message(Platform::Message * message, void * window, unsigned first, unsigned last, unsigned remove)
{
	return Pending::Call<int>(0x53E770, message, window, first, last, remove);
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
