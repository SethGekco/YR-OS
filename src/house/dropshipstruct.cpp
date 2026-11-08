#include "house/dropshipstruct.h"

#include "game/globals.h"

// gamemd 0x4B69B0 DropshipStruct::DropshipStruct()
DropshipStruct::DropshipStruct()
{
	Timer.StartTime = Unsorted::CurrentFrame;
	Timer.TimeLeft = 0x7FFFFFFF;
	unknown_C = 0;
	Count = 0;
	TotalCost = 0;
}
