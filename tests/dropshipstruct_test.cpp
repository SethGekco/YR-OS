// VERIFIES 0x4B69B0 (DropshipStruct::DropshipStruct). Expected values are
// the constructor's stores read off the pseudocode.
#include "house/dropshipstruct.h"

#include "game/globals.h"

#include <cstdio>

int main()
{
	Unsorted::CurrentFrame = 77;
	DropshipStruct ship;
	bool const ok = ship.Timer.StartTime == 77 && ship.Timer.TimeLeft == 0x7FFFFFFF && ship.Timer.Clock == 0
		&& ship.unknown_C == 0 && ship.Count == 0 && ship.TotalCost == 0;
	if (!ok) {
		std::printf("FAIL DropshipStruct constructor\n");
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
