// VERIFIES 0x4C1E10 (EBolt::EBolt). Expected values are the constructor's
// stores read off the pseudocode.
#include "ebolt/ebolt.h"

#include <cstdio>

int main()
{
	EBolt bolt;
	bool const ok = bolt.Point1.X == 0 && bolt.Point1.Y == 0 && bolt.Point1.Z == 0
		&& bolt.Point2.X == 0 && bolt.Point2.Y == 0 && bolt.Point2.Z == 0
		&& bolt.unknown_18 == 0 && bolt.Random == 0 && bolt.Owner == nullptr && bolt.WeaponSlot == 0
		&& bolt.Lifetime == 0x10000 && !bolt.AlternateColor;
	if (!ok) {
		std::printf("FAIL EBolt constructor\n");
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
