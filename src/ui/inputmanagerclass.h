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

	// The input manager (YRpp: InputManagerClass::Instance); null until
	// the start-up code makes it.
	static InputManagerClass * Instance; // 0x87F770

	int field_314 = 0; // +0x314  YRpp's name: the position read up to
	int field_318 = 0; // +0x318  YRpp's name: the position written up to
};

// (?) The Windows message pump (0x5D4D50, a cdecl function of no
// arguments): while the message-wait flag (0xB73550) is set, every waiting
// message goes to the tooltips, the registered dialogs and accelerators,
// or is translated and dispatched. Not converted: what it calls is not
// (0x53E730, 0x53E770, the upper range's ToolTipManager 0x724200, the
// Win32 calls); a pending seam (runtime/pending.h) whose test handler has
// the signature void(). Named by behavior.
void Message_Pump();
