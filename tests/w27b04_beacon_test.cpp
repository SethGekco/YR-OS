// BeaconClass::VisibleToPlayer (0x4308B0). Expected values by hand from the
// disassembly: false unless bit 0 of the byte at +0x0C is set (nothing
// else read then); then the player (0xA83D4C) must be allied with the
// beacon's house index (+0x110; IsAlliedWith(int), 0x4F9A10), the house
// HouseClass::Array[index] (0xA8022C) allied with the player
// (IsAlliedWith(HouseClass const *), 0x4F9A50), and that house not
// Defeated (+0x1F5).
#include "beacon/beaconclass.h"
#include "house/houseclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	// VERIFIES 0x4308B0
	HouseClass player;
	HouseClass friendOne;
	HouseClass foe;
	player.ArrayIndex = 0;
	friendOne.ArrayIndex = 1;
	foe.ArrayIndex = 2;
	HouseClass * houses[3] = {&player, &friendOne, &foe};
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;

	BeaconClass beacon;
	beacon.HouseID = 1;
	// Without bit 0 nothing else is read: no player, no houses.
	HouseClass::CurrentPlayer = nullptr;
	HouseClass::ArrayItems = nullptr;
	beacon.Bitfield = 0xFE;
	Check("no house flag: false, nothing read", !beacon.VisibleToPlayer());

	HouseClass::CurrentPlayer = &player;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 3;
	beacon.Bitfield = 0x03;
	Check("the player not allied with the beacon's house: false", !beacon.VisibleToPlayer());
	player.Allies = 1u << 1;
	Check("the house not allied with the player: false", !beacon.VisibleToPlayer());
	friendOne.Allies = 1u << 0;
	Check("allied both ways: true", beacon.VisibleToPlayer());
	friendOne.Defeated = true;
	Check("the house defeated: false", !beacon.VisibleToPlayer());
	friendOne.Defeated = false;
	player.Allies = 0;
	Check("one way only (the house's): false", !beacon.VisibleToPlayer());
	player.Allies = 1u << 1;
	beacon.Bitfield = 0x01;
	Check("bit 0 alone suffices", beacon.VisibleToPlayer());

	// The player's own beacon: its own index and itself are allies.
	beacon.HouseID = 0;
	Check("the player's own beacon: true", beacon.VisibleToPlayer());
	player.Defeated = true;
	Check("the player's own beacon, the player defeated: false", !beacon.VisibleToPlayer());
	player.Defeated = false;

	// The house is looked up by index: an ally of the player at index 2 that
	// does not take the player back.
	beacon.HouseID = 2;
	player.Allies = 1u << 2;
	Check("index 2 not allied back: false", !beacon.VisibleToPlayer());
	foe.Allies = 1u << 0;
	Check("index 2 allied back: true", beacon.VisibleToPlayer());

	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	HouseClass::CurrentPlayer = savedPlayer;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
