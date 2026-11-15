#include "session/netsharehouses.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"

// gamemd 0x5E2BA0 NetShare::Count_Human_Players(HouseClass const *) (?)
int NetShare::Count_Human_Players(HouseClass const * except)
{
	int count = 0;
	for (int i = 0; i < HouseClass::ArrayCount; ++i) { // 0xA80238
		HouseClass const * const house = HouseClass::ArrayItems[i]; // 0xA8022C
		if (house != nullptr && house->IsHumanPlayer && !house->Defeated && house != except) { // +0x1EC, +0x1F5
			++count;
		}
	}
	return count;
}

// gamemd 0x5E2BE0 NetShare::Count_Sides(HouseClass const *) (?)
int NetShare::Count_Sides(HouseClass const * except)
{
	auto const fighting = [except](HouseClass const * house) {
		return house != nullptr && !house->Defeated && !house->Type->MultiplayPassive && house != except; // +0x1F5, +0x34 +0x1A6
	};
	int sides = 0;
	int const count = HouseClass::ArrayCount;
	if (count < 1) {
		return 0;
	}
	for (int i = 0; i < count; ++i) {
		HouseClass const * const house = HouseClass::ArrayItems[i];
		if (!fighting(house)) {
			continue;
		}
		bool allied = false;
		for (int j = 0; j < HouseClass::ArrayCount; ++j) {
			HouseClass const * const other = HouseClass::ArrayItems[j];
			if (j == i || !fighting(other)) {
				continue;
			}
			if (house->IsAlliedWith(other) && other->IsAlliedWith(house)) { // 0x4F9A50 both ways
				if (i < j && !allied) {
					++sides;
				}
				allied = true;
			}
		}
		if (!allied) {
			++sides;
		}
	}
	return sides;
}
