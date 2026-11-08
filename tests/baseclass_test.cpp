// VERIFIES 0x42F380 (BaseClass::FailedToPlaceNode). Expected values worked
// out by hand from the pseudocode.
#include "base/baseclass.h"

#include <cstdio>

int main()
{
	BaseClass base;
	BaseNodeClass node;
	node.Attempts = 2;
	int failures = 0;
	if (base.FailedToPlaceNode(nullptr) != 0) {
		std::printf("FAIL null node\n");
		++failures;
	}
	if (base.FailedToPlaceNode(&node) != 3 || node.Attempts != 3) {
		std::printf("FAIL count\n");
		++failures;
	}
	if (base.FailedToPlaceNode(&node) != 4) {
		std::printf("FAIL second count\n");
		++failures;
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
