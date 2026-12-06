#pragma once

#include "platform/window.h"
#include "runtime/vectorclass.h"

// The keyboard and mouse-button queue (YRpp InputManagerClass.h; one
// object, reached through the pointer at 0x87F770). The object is 0x320
// bytes in the executable (WinMain's allocation): five ints, 256 key bytes,
// 256 key words, the two positions (the field names are YRpp's) and a word
// only WinMain writes.
//
// The queue is a ring of 256 words (Keycodes_w) read at field_314 and
// written at field_318; a position moves on as (position + 1) modulo 256,
// a signed remainder. Each entry is a key number: a virtual-key code in the
// low byte, 0x100 shift, 0x200 control, 0x400 alt and 0x800 released. A
// mouse button (1 left, 2 right, 4 middle in the low byte) is followed by
// two words, the screen X and Y; key 10 (a typed character) by the
// character.
class InputManagerClass
{
public:
	// (?) Everything but field_8 cleared: the four ints, the key bytes
	// and the two positions (the key words are left as they are).
	InputManagerClass();

	// (?) The key at the read position without taking it (0 for an empty
	// queue), after the message pump (Message_Pump) has run unless the
	// queue is full. Named by behavior.
	unsigned short Check();

	// (?) The next key, taken: first the pump runs (unless the queue is
	// full) until the key at the read position is not 0, then again until
	// Peek_Element answers one that is not 0 (quirk kept: a key 0 at the
	// read position is never taken, the loop pumps on). A mouse button's
	// two words follow it out: X into field_0 and field_C, Y into field_4
	// and field_10 (0 for a word the queue does not hold). Key 10's word
	// goes to field_8. Named by behavior.
	unsigned short Get();

	// (?) Get without its first wait: the pump runs (unless the queue is
	// full) until the queue holds something, not empty, with a key that is
	// not 0 at the read position (quirk kept: a key 0 there keeps it
	// pumping). No caller in the executable. Named by behavior.
	unsigned short Get_Next();

	// (?) Appends `value` at the write position: false (nothing written)
	// when the queue is full. Two copies in the executable; the message
	// handler calls both. Named by behavior.
	bool Put_Element(unsigned short value);
	bool Put(unsigned short value);

	// (?) A key pressed (`released` false) or let go: nothing at all
	// (true) while the chrono screen effect runs (ChronoScreenEffect::
	// Active) or while user input is locked (Unsorted::UserInputLocked),
	// except Escape (0x1B). Otherwise the recorded key state is set
	// (Set_Key_State); a key that is not a mouse button (1, 2, 4) or 10
	// takes the shift, control and alt bits from the keys' states
	// (Get_Key_State_Sync of 0x10, 0x11, 0x12; alt with plain Tab, 9, is
	// dropped with true: Alt-Tab), the released bit is added and the key
	// appended: false only when the queue is full. Named by behavior.
	bool Put_Key_Message(unsigned short key, bool released);

	// (?) A mouse button `key` (1, 2 or 4; anything else is false) with the
	// screen position: true and nothing done while user input is locked;
	// otherwise, when 256 minus the distance between the positions (the
	// absolute difference, not the ring's free count: quirk kept) is more
	// than 2, the button through Put_Key_Message and the low words of `x`
	// and `y` after it (each only when the queue is not full): true; else
	// false. Named by behavior.
	bool Put_Mouse_Message(unsigned short key, int x, int y, bool released);

	// (?) The character key `key` types: 0 for a released key; 8 for
	// 0x24 and '\\' for 0x23; otherwise Windows' ToAscii of the whole
	// key word (MapVirtualKeyA for its scan code) with the key bytes, the
	// shift, control and alt entries (0x10, 0x11, 0x12) set to 0x80 for
	// the key's bits meanwhile and cleared after (cleared, not restored):
	// the character when ToAscii made exactly one, else 0. Only the low
	// byte of the answer is defined in the executable. Named by behavior.
	unsigned char To_ASCII(unsigned short key);

	// (?) The character a key types without the keyboard layout, for the
	// message editor: 0 for a released key; 8 (backspace), 13 (enter) and
	// 27 (escape) as they are; 10 answers field_8's low byte (0 for a
	// carriage return, 13) and clears field_8; 0x23 is '\\' and 0x24 is 8;
	// anything else 0. The answer is a byte. Named by behavior.
	unsigned char Key_Character(unsigned key);

	// (?) The key at the read position, 0 for an empty queue. Named by
	// behavior.
	unsigned short Peek_Element() const;

	// (?) The write position one behind the read position (modulo 256).
	// Named by behavior.
	bool Is_Buffer_Full() const;

	// (?) Both positions equal. Named by behavior.
	bool Is_Buffer_Empty() const;

	// (?) The window procedure's input part, for `message` to `window`:
	// - WM_KEYDOWN / WM_SYSKEYDOWN (0x100, 0x104): Put_Key_Message of
	//   `wParam`, pressed, unless it is Scroll Lock (0x91) or a repeat
	//   (`lParam` bit 30);
	// - WM_KEYUP / WM_SYSKEYUP (0x101, 0x105): released;
	// - WM_CHAR (0x102): while the message list edits a message
	//   (MessageListClass::IsEdit), input is not locked and 256 minus the
	//   distance is at least 2: key 10 and the character's low byte;
	// - the mouse buttons (0x201 to 0x209): the position is the low and
	//   high words of `lParam` (unsigned) moved to the screen
	//   (ClientToScreen; kept as they are when that fails) and through the
	//   mouse's func_44 when there is a mouse (WWMouseClass::Instance). Left
	//   down / up (1) and middle down / up (4): while input is not locked
	//   and 256 minus the distance is at least 3, the button through
	//   Put_Key_Message then X and Y (for the left button X only when the
	//   queue is not full: Put, then Put_Element; for the middle button
	//   Put_Element twice). A double click is a press and a release, each
	//   checked so. The right button (2) goes through Put_Mouse_Message;
	//   its double click is a press and a release.
	// Each of those is then handed to Windows' DefWindowProcA and the
	// answer is true; every other message, WM_DEADCHAR (0x103) included,
	// is false and is not handed on. Named by behavior.
	bool Message_Handler(void * window, unsigned message, unsigned wParam, long lParam);
	// YRpp's name. Lets the message pump (Message_Pump, 0x5D4D50) run
	// unless the ring is full (the write position one behind the read
	// position, modulo 256), stores the write position (read again: the
	// pump may have moved it) as the read position, then runs the pump
	// once more - always, as the write position plus one, modulo 256, is
	// never the write position - and stores it again.
	void DoSomething();

	// YRpp's name: whether key `key` (a virtual-key code; only its low
	// byte counts) is down. With the mouse buttons swapped (Windows'
	// SM_SWAPBUTTON metric is 1) keys 1 and 2 (the left and right
	// buttons) trade places. Then Get_Key_State: nonzero is down. A
	// member in the executable (thiscall, the callers load the instance
	// into ECX), but the body never reads it; static here, so a caller
	// before the instance exists is not a call through null.
	static bool IsKeyPressed(int key);

	// (?) Whether `key`'s low byte is a mouse button's (1, 4 or 2: left,
	// middle, right), the button words Put_Mouse_Message queues (a
	// __fastcall with the key in ECX). Named by behavior.
	static bool Is_Mouse_Key(unsigned short key);

	// (?) Whether `key`'s low byte is 10, the key that brings a character
	// along (a __fastcall with the key in CL). Named by behavior.
	static bool Is_Character_Key(unsigned short key);

	// (?) A typed character queued: true at once while the input is locked
	// (Unsorted::UserInputLocked, nothing queued); otherwise, with room
	// for two words (Room as Put_Mouse_Message reckons it), key 10 through
	// Put_Key_Message and the character after it (unless the queue is full
	// then), true; false without the room. Named by behavior.
	bool Put_Character_Message(unsigned char character);

	// (?) The word at the read position taken (the position up a step);
	// 0 when the queue is empty. Named by behavior.
	unsigned short Get_Element();

	// (?) The message pump (Message_Pump, 0x5D4D50) runs once unless the
	// queue is full. Named by behavior.
	void Pump_Unless_Full();

	// (?) 0x54EE50: an empty function (a lone `ret`, no caller, between
	// the initializer 0x54EE30 and the constructor). Named by behavior.
	static void Empty();

	// The input manager (YRpp: InputManagerClass::Instance); null until
	// the start-up code makes it.
	static InputManagerClass * Instance; // 0x87F770

	int field_0 = 0;                    // +0x00  the last mouse key's X (Get)
	int field_4 = 0;                    // +0x04  its Y
	int field_8 = 0;                    // +0x08  the low word: the character after key 10
	int field_C = 0;                    // +0x0C  X again
	int field_10 = 0;                   // +0x10  Y again
	unsigned char Keycodes_b[256] = {}; // +0x14  the key states To_ASCII hands ToAscii
	unsigned short Keycodes_w[256] = {};// +0x114 the queue
	int field_314 = 0; // +0x314  YRpp's name: the position read up to
	int field_318 = 0; // +0x318  YRpp's name: the position written up to
	// (?) Set to 1 by WinMain (0x6BB9A0), which allocates the object with
	// 0x320 bytes; the constructor (0x54EE60) leaves it, and nothing else
	// reads or writes it. Named by offset.
	int unknown_31C = 0; // +0x31C
};

// (?) Records key `key`'s state (only its low byte counts) while
// KeyStateMode is not 0: RecordedKeyStates gets 0x8000 (down) for a key
// pressed and 0 for one `released`. Nothing otherwise. A __fastcall (key in
// ECX, flag in DL). Named by behavior.
void Set_Key_State(unsigned key, bool released);

// (?) The state word of key `key` (in ECX) as Windows' GetKeyState (the
// state of the message being handled, not the asynchronous one) answers
// it while KeyStateMode is 0, else RecordedKeyStates at the key's low
// byte. Named by behavior.
short Get_Key_State_Sync(unsigned key);

// (?) How the key-state look-up answers (0xAA0444): 0 asks Windows
// (GetAsyncKeyState); 1 and 2, which the input code around 0x53E000 sets
// and clears, read RecordedKeyStates instead. Named by behavior. Zero at
// start (uninitialized storage).
extern int KeyStateMode; // 0xAA0444

// (?) The key-state words the look-up answers while KeyStateMode is not 0
// (0xAA0168, 256 words), filled by the input code around 0x53E000. Named
// by behavior.
extern short RecordedKeyStates[256]; // 0xAA0168

// (?) The state word of key `key` (passed in ECX; no stack arguments):
// Windows' GetAsyncKeyState of it while KeyStateMode is 0, else
// RecordedKeyStates at the key's low byte. Named by behavior.
short Get_Key_State(unsigned key);

// (?) An accelerator table and the window it translates keys for: the
// element of Accelerators (8 bytes; the name is the executable's RTTI
// name of the vector's element, the field names are by behavior).
struct AcceleratorTracker
{
	void * Accelerator = nullptr; // +0x00 HACCEL
	void * Window = nullptr;      // +0x04 HWND
};

// Both fields equal (the vector's FindItemIndex compares elements so).
bool operator==(AcceleratorTracker const & left, AcceleratorTracker const & right);

// The vector's SetCapacity members the executable has for this element
// (0x5D5410, 0x5D55A0) build every element of the new storage as zeroes,
// a caller's buffer as well as a new block (the template's body leaves new
// storage raw). Defined in ui/inputmanagerclass.cpp.
template<>
bool VectorClass<AcceleratorTracker>::SetCapacity(int capacity, AcceleratorTracker * items);
template<>
bool DynamicVectorClass<AcceleratorTracker>::SetCapacity(int capacity, AcceleratorTracker * items);

// (?) The accelerator tables the message pump offers each message to
// (TranslateAcceleratorA), after the modeless dialogs. Named by behavior.
extern DynamicVectorClass<AcceleratorTracker> Accelerators; // 0xABFCB8

// (?) The first of UI::ModelessDialogs whose title (GetWindowTextA into
// ModelessDialogTitle, at most 99 bytes) is `title` (strcmp in line);
// null for none (0x5D4F20; the title in ECX; no caller). Named by
// behavior.
void * Find_Modeless_Dialog(char const * title);
extern char ModelessDialogTitle[100]; // 0xABFCD0

// (?) `accelerator` added to Accelerators for `window` (0x5D4FA0; the
// window in ECX, the table in EDX; no caller): AddItem in line, nothing
// when the vector may not grow. Named by behavior.
void Add_Accelerator(void * window, void * accelerator);

// (?) The first entry of Accelerators whose table is `accelerator` taken
// out, the later ones moved down (0x5D5010; the table in ECX; no caller).
// Named by behavior.
void Remove_Accelerator(void * accelerator);

// (?) A filter the message pump asks last (a __fastcall taking the message
// in ECX): true keeps the message from being translated and dispatched.
// Null at start (none). Named by behavior.
extern bool (*MessageFilter)(Platform::Message * message); // 0xABFD34

// (?) How many times the message pump has run with a window (0xAA0430; the
// input recorder at 0x53E770 stamps what it records with it). Named by
// behavior.
extern int MessagePumpCount; // 0xAA0430

// (?) The input recorder's PeekMessageA (a __fastcall: `message` in ECX,
// `window` in EDX, then first, last and the remove flags), see
// ui/sessionipb.h. While KeyStateMode is 0 it is PeekMessageA
// (Platform::Peek_Window_Message). Recording (1): first, with a mouse, the
// cursor (GetCursorPos made relative by the mouse's slot 17) is recorded
// when it moved (a 20-byte record: frame, MessagePumpCount, kind 1, x, y;
// the mouse is put there, slot 14); then a message found for a registered
// window is recorded (40 bytes: frame, MessagePumpCount, kind 0, the
// window's index, the MSG's other six words) and answered, one for any
// other window is taken off the queue and the next one read (a quirk: it
// is never handed out). Playback (2): the messages waiting are taken off
// the queue (Escape pressed stops the playback, WM_PAINT is dispatched,
// the rest are dropped); then the records are read from the buffer: 0
// while the next record's pump count is still ahead of MessagePumpCount, a
// cursor record moves the cursor (CursorX, CursorY, the mouse's slot 14)
// and the next is read, a message record is answered (1) with its window
// from the index (one no longer registered is dropped). With nothing left
// to read and the file at its end the playback stops; with less than a
// header and more to come the original spins waiting for the streamer
// thread. Named by behavior.
int Peek_Message(Platform::Message * message, void * window, unsigned first, unsigned last, unsigned remove);

// (?) GetMessageA through the recorder: Peek_Message with the remove flag
// 1 until it answers a message (busy waiting, as the original does), then
// that answer, or 0 for WM_QUIT (0x12). A __fastcall (`message` in ECX,
// `window` in EDX). Named by behavior.
int Get_Message(Platform::Message * message, void * window, unsigned first, unsigned last);

// (?) The Windows message pump (a cdecl function of no arguments): nothing
// while there is no window (Game::hWnd); else MessagePumpCount goes up and,
// while a message waits (Peek_Message without removing it), the message is
// taken (Get_Message; WM_QUIT ends the pump with the message taken), shown
// to the launcher (CopyProtection::DispatchLauncherMessage) and to the
// game's tooltips (when there are any), then offered to each modeless
// dialog (IsDialogMessageA) and accelerator table (TranslateAcceleratorA),
// the first that takes it ending its handling; then, unless MessageFilter
// takes it, translated and dispatched. Named by behavior.
void Message_Pump();
