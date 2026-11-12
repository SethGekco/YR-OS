#pragma once

// The keyboard and mouse-button queue (YRpp InputManagerClass.h; one
// object, reached through the pointer at 0x87F770). Only what the converted
// code touches is declared: the two ring positions DoSomething compares.
// The object is 0x31C bytes in the executable: five ints, 256 key bytes,
// 256 key words, then the two positions (YRpp: field_314, field_318).
class InputManagerClass
{
public:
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

	// The input manager (YRpp: InputManagerClass::Instance); null until
	// the start-up code makes it.
	static InputManagerClass * Instance; // 0x87F770

	int field_314 = 0; // +0x314  YRpp's name: the position read up to
	int field_318 = 0; // +0x318  YRpp's name: the position written up to
};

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

// (?) The Windows message pump (0x5D4D50, a cdecl function of no
// arguments): while the message-wait flag (0xB73550) is set, every waiting
// message goes to the tooltips, the registered dialogs and accelerators,
// or is translated and dispatched. Not converted: what it calls is not
// (0x53E730, 0x53E770, the upper range's ToolTipManager 0x724200, the
// Win32 calls); a pending seam (runtime/pending.h) whose test handler has
// the signature void(). Named by behavior.
void Message_Pump();
