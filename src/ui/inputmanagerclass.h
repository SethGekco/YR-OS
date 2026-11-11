#pragma once

// The keyboard and mouse-button queue (YRpp InputManagerClass.h; one
// object, reached through the pointer at 0x87F770). Only what the converted
// code touches is declared: the two ring positions DoSomething compares.
// The object is 0x31C bytes in the executable: five ints, 256 key bytes,
// 256 key words, then the two positions (YRpp: field_314, field_318).
class InputManagerClass
{
public:
	// YRpp's name. Lets the message pump (0x5D4D50) run while the ring's
	// read position (+0x314) is not the write position (+0x318), then
	// stores the write position as the read position. Not converted: the
	// message pump is not (0x53E730, 0x53E770, 0x724200), so this is a
	// pending seam (runtime/pending.h); a test's handler has the signature
	// void(InputManagerClass *).
	void DoSomething();

	// The input manager (YRpp: InputManagerClass::Instance); null until
	// the start-up code makes it.
	static InputManagerClass * Instance; // 0x87F770

	int field_314 = 0; // +0x314  YRpp's name: the position read up to
	int field_318 = 0; // +0x318  YRpp's name: the position written up to
};
