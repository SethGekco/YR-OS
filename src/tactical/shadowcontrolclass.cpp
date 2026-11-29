#include "tactical/shadowcontrolclass.h"

#include <new>

// gamemd 0x6D1B10 ShadowControlClass::Array initializer (?)
DynamicVectorClass<ShadowControlClass *> ShadowControlClass::Array;

// Not a ledger function (0x6D6AF0, no caller): converted from the
// disassembly.
void ShadowControlClass::Add(int word00, int word04, int word08, int word0C, int word10, RectangleStruct rect14, int word24)
{
	ShadowControlClass * record = static_cast<ShadowControlClass *>(::operator new(sizeof(ShadowControlClass), std::nothrow)); // 0x7C8E17, 0x28 bytes
	if (record != nullptr) {
		record->Word00 = word00;
		record->Word04 = word04;
		record->Word08 = word08;
		record->Word0C = word0C;
		record->Word10 = word10;
		record->Rect14 = rect14;
		record->Word24 = word24;
	}
	Array.AddItem(record);
}
