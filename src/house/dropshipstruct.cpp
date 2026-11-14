#include "house/dropshipstruct.h"

#include "game/globals.h"
#include "swizzle/swizzlemanagerclass.h"

// gamemd 0x4B69B0 DropshipStruct::DropshipStruct()
DropshipStruct::DropshipStruct()
{
	Timer.StartTime = Unsorted::CurrentFrame;
	Timer.TimeLeft = 0x7FFFFFFF;
	unknown_C = 0;
	Count = 0;
	TotalCost = 0;
}

// gamemd 0x4B69D0 DropshipStruct::~DropshipStruct()
DropshipStruct::~DropshipStruct()
{
}

// gamemd 0x4B6BB0 DropshipStruct::Swizzle_Types() (?)
void DropshipStruct::Swizzle_Types()
{
	// Deliberate guard: a Count above five stops at the fifth type (the
	// original goes on into TotalCost and the next drop ship).
	for (int i = 0; i < Count && i < 5; ++i) { // +0x10
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Types[i])); // +0x14; 0xB0C110, 0x6CF240
	}
}
