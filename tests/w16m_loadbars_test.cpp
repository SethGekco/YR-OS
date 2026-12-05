// The multiplayer loading screen's bar pictures (wave 16b, middle range).
// Expected values by hand from the disassembly and the thirty names at
// 0x844B24. The picture cache is filled as in w14d_gdlgsupp_test (one
// bucket; the surfaces are stand-in addresses, never read).
#include "runtime/dictionary.h"
#include "scenario/scenarioclass.h"
#include "ui/loadscreenbars.h"
#include "ui/pcx.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using PictureDict = Dictionary<Wstring, PCX::Entry>;
PictureDict::Node * Bucket[1];
unsigned char Surfaces[3][10];

unsigned HashAll(Wstring const &)
{
	return 0;
}

BSurface * Stand_In(int side, int bar)
{
	return reinterpret_cast<BSurface *>(&Surfaces[side][bar]);
}

// VERIFIES 0x5CA110
void TestBars()
{
	PictureDict & dict = PCX::Instance.Pictures;
	dict.Table = Bucket;
	dict.TableSize = 1;
	dict.TableBits = 0;
	dict.HashFunction = &HashAll;
	char const sides[3] = {'a', 's', 'y'};
	std::vector<PictureDict::Node *> nodes;
	for (int side = 0; side < 3; ++side) {
		for (int bar = 0; bar < 10; ++bar) {
			char name[32];
			std::snprintf(name, sizeof name, "mp%cscrnlbar%02d.pcx", sides[side], bar + 1);
			auto * const node = new PictureDict::Node;
			node->Key = name;
			node->Value.Surface = Stand_In(side, bar);
			node->Next = Bucket[0];
			Bucket[0] = node;
			++dict.Count;
			nodes.push_back(node);
		}
	}

	ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	bool every = true;
	for (int side = 0; side < 3; ++side) {
		scenario.PlayerSideIndex = side;
		for (int bar = 0; bar < 10; ++bar) {
			every = every && LoadScreen::Bar_Picture(bar) == Stand_In(side, bar);
		}
	}
	Check("bars: each side's ten", every);
	scenario.PlayerSideIndex = 1;
	Check("bars: none past 9 or below 0", LoadScreen::Bar_Picture(10) == nullptr && LoadScreen::Bar_Picture(-1) == nullptr);
	scenario.PlayerSideIndex = 3;
	Check("bars: none for a fourth side", LoadScreen::Bar_Picture(0) == nullptr);
	scenario.PlayerSideIndex = -1;
	Check("bars: none for side -1", LoadScreen::Bar_Picture(0) == nullptr);

	// A picture not loaded: null.
	scenario.PlayerSideIndex = 2;
	PictureDict::Node * const first = Bucket[0]; // the last added: yuri 10
	Bucket[0] = first->Next;
	Check("bars: a picture not loaded", LoadScreen::Bar_Picture(9) == nullptr && LoadScreen::Bar_Picture(8) == Stand_In(2, 8));
	Bucket[0] = first;

	ScenarioClass::Instance = nullptr;
	dict.Table = nullptr;
	dict.TableSize = 0;
	dict.Count = 0;
	for (PictureDict::Node * node : nodes) {
		delete node;
	}
}

} // namespace

int main()
{
	TestBars();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
