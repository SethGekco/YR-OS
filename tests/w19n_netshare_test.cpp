// The house counts the network event code asks (wave 19a, network pass):
// the human players still in the game and the sides still fighting, a
// group of allies (allied both ways) counted once, with the quirk that a
// house counts when its first ally comes after it in the house list. Five
// houses: 0 human, 1 human but defeated, 2 a computer, 3 of a passive
// country, 4 human. Expected values by hand from the disassembly.
// VERIFIES 0x5E2BA0
// VERIFIES 0x5E2BE0
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "session/netsharehouses.h"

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

HouseClass * Houses[5] = {};

void Ally(int a, int b)
{
	Houses[a]->Allies |= 1u << b;
	Houses[b]->Allies |= 1u << a;
}

void No_Allies()
{
	for (HouseClass * house : Houses) {
		house->Allies = 0;
	}
}

void TestHumans()
{
	Check("humans: two", NetShare::Count_Human_Players(nullptr) == 2);
	Check("humans: one but the one asked about", NetShare::Count_Human_Players(Houses[0]) == 1);
	Check("humans: a computer excluded changes nothing", NetShare::Count_Human_Players(Houses[2]) == 2);
	Houses[4]->Defeated = true;
	Check("humans: one defeated more", NetShare::Count_Human_Players(nullptr) == 1);
	Houses[4]->Defeated = false;
	HouseClass * const saved = Houses[0];
	Houses[0] = nullptr;
	Check("humans: an empty entry passed over", NetShare::Count_Human_Players(nullptr) == 1);
	Houses[0] = saved;
}

void TestSides()
{
	No_Allies();
	Check("sides: three fighting, none allied", NetShare::Count_Sides(nullptr) == 3);
	Check("sides: one left out", NetShare::Count_Sides(Houses[2]) == 2);

	Ally(0, 4);
	Check("sides: two allies count once", NetShare::Count_Sides(nullptr) == 2);
	Check("sides: the ally left out", NetShare::Count_Sides(Houses[4]) == 2);

	// One way only: not a group.
	Houses[2]->Allies |= 1u << 0;
	Check("sides: an alliance one way only", NetShare::Count_Sides(nullptr) == 2);

	// A chain: 0 and 2 both allied with 4, not with each other. 0 and 2
	// each count (their first ally, 4, comes after them), 4 does not.
	No_Allies();
	Ally(0, 4);
	Ally(2, 4);
	Check("sides: a chain counts its two ends", NetShare::Count_Sides(nullptr) == 2);
	// The same chain with the middle first: 0 allied with 2 and 4, 2 and
	// 4 not allied. 0 counts (its first ally 2 is after it); 2's first ally
	// is 0, before it; 4's too: one side.
	No_Allies();
	Ally(0, 2);
	Ally(0, 4);
	Check("sides: a chain from the first house", NetShare::Count_Sides(nullptr) == 1);

	// A defeated or passive house is no ally.
	No_Allies();
	Ally(0, 1);
	Ally(0, 3);
	Check("sides: allies out of the fight do not join", NetShare::Count_Sides(nullptr) == 3);
	No_Allies();

	int const count = HouseClass::ArrayCount;
	HouseClass::ArrayCount = 0;
	Check("sides: no houses", NetShare::Count_Sides(nullptr) == 0);
	HouseClass::ArrayCount = count;
}

} // namespace

int main()
{
	auto * const country = new HouseTypeClass; // left alive (see w17n_mainloop_test)
	auto * const passive = new HouseTypeClass;
	passive->MultiplayPassive = true;
	for (int i = 0; i < 5; ++i) {
		Houses[i] = new HouseClass; // left alive
		Houses[i]->ArrayIndex = i;
		Houses[i]->Type = i == 3 ? passive : country;
	}
	Houses[0]->IsHumanPlayer = true;
	Houses[1]->IsHumanPlayer = true;
	Houses[1]->Defeated = true;
	Houses[4]->IsHumanPlayer = true;
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = Houses;
	HouseClass::ArrayCount = 5;

	TestHumans();
	TestSides();

	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
