#pragma once

class HouseClass;

// A live map trigger. Only the field the converted method reads is declared;
// names from YRpp's TriggerClass.h. Converted from gamemd 0x726910.
// MERGE: the AbstractClass base (0x24 bytes) belongs to the
// 0x401000-0x5fffff conversion.
class TriggerClass
{
public:
	// (?) The trigger's owning house; used by actions whose house argument is
	// 8997 ("the trigger's house"). Named by behavior.
	HouseClass * GetHouse() const;

	HouseClass * House;  // +0x2C
};
