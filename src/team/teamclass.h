#pragma once

class TeamTypeClass;

// A live team of units following a script. Only the field
// TeamTypeClass::FindFirstInstance reads is declared; names from YRpp's
// TeamClass.h. MERGE: the AbstractClass base (0x24 bytes) belongs to the
// 0x401000-0x5fffff conversion.
class TeamClass
{
public:
	// Items and Count of the DynamicVectorClass<TeamClass*> TeamClass::Array
	// at 0x8B40E8 (MERGE when the vector exists).
	static TeamClass ** ArrayItems;  // 0x8B40EC
	static int ArrayCount;           // 0x8B40F8

	TeamTypeClass * Type;  // +0x24
};
