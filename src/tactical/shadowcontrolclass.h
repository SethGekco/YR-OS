#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

// (?) A record of ten words, 0x28 bytes: the RTTI names the class only
// through its vector's vtable (DynamicVectorClass<ShadowControlClass*>,
// 0x7F42DC). The one code that makes such records, Add below, has no
// caller in the executable, and nothing reads them; the words are named
// by place. The four at +0x14 are copied as one piece (through a pointer
// to them, as a RectangleStruct's copy).
class ShadowControlClass
{
public:
	// (?) A new record of the ten words (operator new 0x7C8E17, 0x28
	// bytes; when that fails the record is null) appended to Array
	// (DynamicVectorClass::AddItem in line: a full list grows by its
	// increment through SetCapacity, slot 2, only when the storage is its
	// own or it has none; the record is dropped otherwise). A __stdcall
	// of ten words at 0x6D6AF0 with no caller: named by behavior.
	static void Add(int word00, int word04, int word08, int word0C, int word10, RectangleStruct rect14, int word24);

	// (?) The records Add makes, at 0xB0CDE8: its initializer (0x6D1B10)
	// makes it empty and its exit routine (0x6D1B50: the vector's
	// destructor in line, behind a once-only guard bit) destroys it. Named
	// by behavior.
	static DynamicVectorClass<ShadowControlClass *> Array; // 0xB0CDE8

	int Word00;            // +0x00
	int Word04;            // +0x04
	int Word08;            // +0x08
	int Word0C;            // +0x0C
	int Word10;            // +0x10
	RectangleStruct Rect14; // +0x14
	int Word24;            // +0x24
};
