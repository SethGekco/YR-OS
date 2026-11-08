// VERIFIES 0x430210 (BeaconClass::BeaconClass), VERIFIES 0x430590
// (SetCoordAndHouse) and VERIFIES 0x430620 (SetText). Expected states
// worked out by hand from the pseudocode.
#include "beacon/beaconclass.h"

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

bool TextIs(BeaconClass const & beacon, char const * expected)
{
	int i = 0;
	for (; expected[i] != '\0'; ++i) {
		if (beacon.Text[i] != static_cast<WideChar>(expected[i])) {
			return false;
		}
	}
	return beacon.Text[i] == 0;
}

} // namespace

int main()
{
	BeaconClass beacon;
	Check("constructor: no position", beacon.Coord.X == 0 && beacon.Coord.Y == 0 && beacon.Coord.Z == 0);
	Check("constructor: flags clear, empty text", beacon.Bitfield == 0 && TextIs(beacon, ""));

	beacon.SetCoordAndHouse(CoordStruct{100, 200, 300}, 3);
	Check("position and house stored", beacon.Coord.X == 100 && beacon.Coord.Y == 200 && beacon.Coord.Z == 300
		&& beacon.HouseID == 3 && beacon.Bitfield == BeaconClass::HasHouse);
	beacon.SetCoordAndHouse(CoordStruct{0, 0, 0}, 8);
	Check("the zero position and a house of 8 change nothing", beacon.Coord.X == 100 && beacon.HouseID == 3);
	beacon.SetCoordAndHouse(CoordStruct{0, 0, 1}, -1);
	Check("one non-zero word counts as a position; a negative house is below 8", beacon.Coord.Z == 1 && beacon.Coord.X == 0
		&& beacon.HouseID == -1);

	WideChar const hello[] = {'h', 'e', 'l', 'l', 'o', 0};
	beacon.SetText(hello);
	Check("text copied", TextIs(beacon, "hello"));
	beacon.SetText(nullptr);
	Check("null text empties", TextIs(beacon, ""));
	WideChar longText[200];
	for (int i = 0; i < 199; ++i) {
		longText[i] = 'a';
	}
	longText[199] = 0;
	beacon.SetText(longText);
	int length = 0;
	while (beacon.Text[length] != 0 && length < 128) {
		++length;
	}
	Check("text cut at 127 characters", length == 127);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
