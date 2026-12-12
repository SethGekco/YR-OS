// VERIFIES 0x48A4F0 (MapClass::SelectDamageAnimation)
// Expected values by hand, from the pseudocode and the disassembly: the
// splash step is min(damage, 35 * count - 1) / 35 and the explosion step
// min(damage, 25 * count - 1) / 25, both divisions toward zero; the floor
// of a flat cell is Level * 104. The EMEffect picks are compared with a
// second generator given the same seed (no hand value: the generator has
// its own test).
#include "runtime/fixes.h"
#include "fakes.h"
#include "w13a_lastingrules.h"

#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A 0x40000-entry map with cells only where the test puts them; the cell
// that stands for the ones off the map gets its coordinates back.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(4)
	{
		OldItems = MapClass::Instance.Cells.Items;
		OldCapacity = MapClass::Instance.Cells.Capacity;
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = OldItems;
		MapClass::Instance.Cells.Capacity = OldCapacity;
		MapClass::InvalidCell.MapCoords = OldInvalidCoords;
	}
	CellClass & Put(short x, short y, char level)
	{
		CellClass & cell = Storage[Used++]; // never more than the four made
		cell.MapCoords = CellStruct{x, y};
		cell.Level = level;
		Cells[y * 0x200 + x] = &cell;
		return cell;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
	CellClass ** OldItems;
	int OldCapacity;
	CellStruct OldInvalidCoords = MapClass::InvalidCell.MapCoords;
};

// Stand-ins for animation types: only their addresses are handed around.
char splashTags[3];
char blastTags[4];
char boltTag;

AnimTypeClass * Splash(int i) { return reinterpret_cast<AnimTypeClass *>(&splashTags[i]); }
AnimTypeClass * Blast(int i) { return reinterpret_cast<AnimTypeClass *>(&blastTags[i]); }
AnimTypeClass * Bolt() { return reinterpret_cast<AnimTypeClass *>(&boltTag); }

void TestSelectDamageAnimation()
{
	Board board;
	board.Put(10, 10, 1);                                   // a flat cell one level up: floor 104
	board.Put(12, 10, 0).Flags = 0x100u;                    // a bridge head
	CoordStruct const low{10 * 256 + 128, 10 * 256 + 128, 104};
	CoordStruct const bridge{12 * 256 + 128, 10 * 256 + 128, 0};

	static RulesClass rules;
	RulesClass * const rulesBefore = RulesClass::Instance;
	RulesClass::Instance = &rules;
	static ScenarioClass scenario;
	ScenarioClass * const scenarioBefore = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	int const levelBefore = InitialValues::g_89e870;
	InitialValues::g_89e870 = 50; // not the 104 of Unsorted::LevelHeight, to tell the two apart

	for (int i = 0; i < 3; ++i) {
		rules.SplashList.AddItem(Splash(i));
	}
	static WarheadTypeClass lightning;
	rules.LightningWarhead = &lightning;
	rules.WeatherConBoltExplosion = Bolt();

	static WarheadTypeClass shell;
	for (int i = 0; i < 4; ++i) {
		shell.AnimList.AddItem(Blast(i));
	}
	shell.Conventional = true;

	// Nothing to show.
	Check("no damage", MapClass::SelectDamageAnimation(0, &shell, LandType::Water, low) == nullptr);
	Check("no warhead", MapClass::SelectDamageAnimation(50, nullptr, LandType::Water, low) == nullptr);

	// The splash: one step per 35 points, the last entry from 70 on
	// (35 * 3 - 1 = 104, 104 / 35 = 2).
	Check("splash: 1 is the first", MapClass::SelectDamageAnimation(1, &shell, LandType::Water, low) == Splash(0));
	Check("splash: 34 is the first", MapClass::SelectDamageAnimation(34, &shell, LandType::Water, low) == Splash(0));
	Check("splash: 35 is the second", MapClass::SelectDamageAnimation(35, &shell, LandType::Water, low) == Splash(1));
	Check("splash: 69 is the second", MapClass::SelectDamageAnimation(69, &shell, LandType::Water, low) == Splash(1));
	Check("splash: 70 is the third", MapClass::SelectDamageAnimation(70, &shell, LandType::Water, low) == Splash(2));
	Check("splash: 104 is the third", MapClass::SelectDamageAnimation(104, &shell, LandType::Water, low) == Splash(2));
	Check("splash: 5000 is the third", MapClass::SelectDamageAnimation(5000, &shell, LandType::Water, low) == Splash(2));
	Check("splash: -34 divides to the first", MapClass::SelectDamageAnimation(-34, &shell, LandType::Water, low) == Splash(0));
	// -35 reads before the list in the executable; FIX MapDamageAnimNegative
	// answers null.
	if constexpr (Fixes::Enabled) {
		Check("splash: -35 is before the list: null (fix)",
			MapClass::SelectDamageAnimation(-35, &shell, LandType::Water, low) == nullptr);
	}

	// The height: floor 104 plus two of the computed level heights (50),
	// strictly below.
	CoordStruct high = low;
	high.Z = 203;
	Check("splash: one below two levels up", MapClass::SelectDamageAnimation(40, &shell, LandType::Water, high) == Splash(1));
	high.Z = 204;
	Check("no splash two levels up", MapClass::SelectDamageAnimation(40, &shell, LandType::Water, high) == Blast(1));

	// The other three conditions.
	Check("no splash on clear ground", MapClass::SelectDamageAnimation(40, &shell, LandType::Clear, low) == Blast(1));
	Check("no splash on a beach", MapClass::SelectDamageAnimation(40, &shell, LandType::Beach, low) == Blast(1));
	Check("no splash on a bridge head", MapClass::SelectDamageAnimation(40, &shell, LandType::Water, bridge) == Blast(1));
	shell.Conventional = false;
	Check("no splash for an unconventional warhead", MapClass::SelectDamageAnimation(40, &shell, LandType::Water, low) == Blast(1));

	// A position off the map asks the stand-in cell, which is given the
	// position's cell numbers: only once the land and the warhead passed.
	CoordStruct const away{5 * 256 + 7, 6 * 256 + 9, 0};
	MapClass::InvalidCell.MapCoords = CellStruct{-1, -1};
	unsigned const invalidFlags = MapClass::InvalidCell.Flags;
	char const invalidLevel = MapClass::InvalidCell.Level;
	unsigned char const invalidSlope = MapClass::InvalidCell.SlopeIndex;
	MapClass::InvalidCell.Flags = 0;
	MapClass::InvalidCell.Level = 0;
	MapClass::InvalidCell.SlopeIndex = 0;
	Check("off the map, unconventional: the explosion", MapClass::SelectDamageAnimation(40, &shell, LandType::Water, away) == Blast(1));
	Check("off the map, unconventional: no cell was asked", MapClass::InvalidCell.MapCoords == (CellStruct{-1, -1}));
	shell.Conventional = true;
	Check("off the map, on land: the explosion", MapClass::SelectDamageAnimation(40, &shell, LandType::Road, away) == Blast(1));
	Check("off the map, on land: no cell was asked", MapClass::InvalidCell.MapCoords == (CellStruct{-1, -1}));
	Check("off the map, on water: the splash", MapClass::SelectDamageAnimation(40, &shell, LandType::Water, away) == Splash(1));
	Check("off the map, on water: the stand-in cell has the numbers", MapClass::InvalidCell.MapCoords == (CellStruct{5, 6}));
	MapClass::InvalidCell.Flags = invalidFlags;
	MapClass::InvalidCell.Level = invalidLevel;
	MapClass::InvalidCell.SlopeIndex = invalidSlope;

	// No splashes at all: nothing, whatever the warhead's own list holds.
	rules.SplashList.Clear();
	Check("an empty splash list gives null", MapClass::SelectDamageAnimation(40, &shell, LandType::Water, low) == nullptr);
	Check("an empty splash list does not matter on land", MapClass::SelectDamageAnimation(40, &shell, LandType::Clear, low) == Blast(1));
	for (int i = 0; i < 3; ++i) {
		rules.SplashList.AddItem(Splash(i));
	}

	// The lightning storm's warhead: its bolt explosion, list or no list;
	// the splash still comes first.
	Check("lightning: the bolt explosion", MapClass::SelectDamageAnimation(40, &lightning, LandType::Clear, low) == Bolt());
	Check("lightning on water, unconventional: the bolt explosion", MapClass::SelectDamageAnimation(40, &lightning, LandType::Water, low) == Bolt());
	lightning.Conventional = true;
	Check("lightning on water, conventional: the splash", MapClass::SelectDamageAnimation(40, &lightning, LandType::Water, low) == Splash(1));
	lightning.Conventional = false;
	rules.LightningWarhead = nullptr;
	Check("no longer the lightning warhead: its empty list gives null",
		MapClass::SelectDamageAnimation(40, &lightning, LandType::Clear, low) == nullptr);

	// The explosion: one step per 25 points, the last entry from 75 on
	// (25 * 4 - 1 = 99, 99 / 25 = 3).
	Check("blast: 1 is the first", MapClass::SelectDamageAnimation(1, &shell, LandType::Clear, low) == Blast(0));
	Check("blast: 24 is the first", MapClass::SelectDamageAnimation(24, &shell, LandType::Clear, low) == Blast(0));
	Check("blast: 25 is the second", MapClass::SelectDamageAnimation(25, &shell, LandType::Clear, low) == Blast(1));
	Check("blast: 74 is the third", MapClass::SelectDamageAnimation(74, &shell, LandType::Clear, low) == Blast(2));
	Check("blast: 75 is the fourth", MapClass::SelectDamageAnimation(75, &shell, LandType::Clear, low) == Blast(3));
	Check("blast: 99 is the fourth", MapClass::SelectDamageAnimation(99, &shell, LandType::Clear, low) == Blast(3));
	Check("blast: 100 is the fourth", MapClass::SelectDamageAnimation(100, &shell, LandType::Clear, low) == Blast(3));
	Check("blast: 100000 is the fourth", MapClass::SelectDamageAnimation(100000, &shell, LandType::Clear, low) == Blast(3));
	Check("blast: -24 divides to the first", MapClass::SelectDamageAnimation(-24, &shell, LandType::Clear, low) == Blast(0));
	if constexpr (Fixes::Enabled) {
		Check("blast: -25 is before the list: null (fix)",
			MapClass::SelectDamageAnimation(-25, &shell, LandType::Clear, low) == nullptr);
	}

	// The scenario's generator is left alone by all of the above.
	scenario.Random = Randomizer{4321u};
	Randomizer twin{4321u};
	MapClass::SelectDamageAnimation(60, &shell, LandType::Clear, low);
	MapClass::SelectDamageAnimation(60, &shell, LandType::Water, low);

	// An EMEffect warhead: any entry, by the scenario's generator, whatever
	// the damage.
	shell.EMEffect = true;
	bool same = true;
	bool spread[4] = {};
	for (int i = 0; i < 40; ++i) {
		int const expected = twin.RandomRanged(0, 3);
		AnimTypeClass * const got = MapClass::SelectDamageAnimation(i % 2 == 0 ? 1 : 5000, &shell, LandType::Clear, low);
		same = same && got == Blast(expected);
		spread[expected] = true;
	}
	Check("EM: the picks follow the scenario's generator, one draw each", same);
	Check("EM: forty picks reach all four entries", spread[0] && spread[1] && spread[2] && spread[3]);
	Check("EM: the splash still comes first", MapClass::SelectDamageAnimation(40, &shell, LandType::Water, low) == Splash(1));
	Check("EM: the splash drew nothing", scenario.Random.RandomRanged(0, 1000) == twin.RandomRanged(0, 1000));
	scenario.Random.Disabled = true;
	Check("EM: a disabled generator gives the first", MapClass::SelectDamageAnimation(90, &shell, LandType::Clear, low) == Blast(0));
	scenario.Random.Disabled = false;
	shell.AnimList.Clear();
	Check("EM: an empty list gives null", MapClass::SelectDamageAnimation(90, &shell, LandType::Clear, low) == nullptr);
	Check("EM: an empty list drew nothing", scenario.Random.RandomRanged(0, 1000) == twin.RandomRanged(0, 1000));

	rules.SplashList.Clear();
	rules.WeatherConBoltExplosion = nullptr;
	InitialValues::g_89e870 = levelBefore;
	ScenarioClass::Instance = scenarioBefore;
	RulesClass::Instance = rulesBefore;
}

} // namespace

int main()
{
	// Type destructors tell the rules (w13a_lastingrules.h).
	W13a::UseLastingRules();
	TestSelectDamageAnimation();
	W13a::UseLastingRules();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
