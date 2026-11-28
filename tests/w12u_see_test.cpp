// A techno looks around: TechnoClass::See (wave 12b, upper range).
// VERIFIES 0x70ADC0
//
// Expected values by hand from the disassembly. The reveal itself
// (MapClass::RevealArea1, verified elsewhere) is watched through the mark it
// takes off every cell it walks (CellClass IsPlot): the cells within the
// sight range of the centre, the corners of the spread table's square left
// out. The second argument is passed as 1 (RevealArea1's noUnshroud), so
// only that mark changes.
#include "runtime/fixes.h"
#include "w10a_world.h"

#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "session/sessionclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

unsigned const Plot = static_cast<unsigned>(CellFlag::IsPlot);

void Mark(World & world)
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).Flags |= Plot;
		}
	}
}

bool Walked(World & world, int x, int y)
{
	return (world.At(x, y).Flags & Plot) == 0;
}

// The reach seen from (7, 7): 0 for nothing walked, else the largest of
// 1, 2 and 3 whose cell straight east was walked.
int Reach(World & world)
{
	if (!Walked(world, 7, 7)) {
		return 0;
	}
	int reach = 0;
	for (int r = 1; r <= 3; ++r) {
		if (Walked(world, 7 + r, 7)) {
			reach = r;
		}
	}
	return reach;
}

struct Seer
{
	Seer()
	{
		country.MultiplayPassive = false;
		owner.Type = &country;
		unit.Type = &type;
		unit.Owner = &owner;
		unit.IsInPlayfield = true;
		unit.Location = CoordStruct{7 * 256 + 128, 7 * 256 + 128, 0};
		type.Sight = 2;
	}
	~Seer()
	{
		unit.Type = nullptr;
		unit.Owner = nullptr;
	}
	int Look(World & world, unsigned first = 0)
	{
		Mark(world);
		unit.See(first, 1);
		return Reach(world);
	}
	HouseTypeClass country;
	HouseClass owner;
	UnitTypeClass type;
	FakeUnit unit;
};

void TestSee(World & world)
{
	RulesClass & rules = *RulesClass::Instance;
	rules.LeptonsPerSightIncrease = 100;
	rules.VeteranSight = 0.0;
	Seer seer;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &seer.owner;

	CheckIs("sight 2: two cells", seer.Look(world), 2);
	Check("sight 2: a cell two across and one down too", Walked(world, 9, 8) && !Walked(world, 9, 9));
	CheckIs("on the ground: no increase", seer.unit.SightIncrease, 0);

	seer.unit.IsInPlayfield = false;
	CheckIs("off the playfield: nothing", seer.Look(world), 0);
	seer.unit.IsInPlayfield = true;

	seer.country.MultiplayPassive = true;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	CheckIs("passive country in a campaign: sees", seer.Look(world), 2);
	SessionClass::Instance.GameMode = 1;
	CheckIs("passive country in a skirmish: nothing", seer.Look(world), 0);
	SessionClass::Instance.GameMode = savedMode;
	seer.country.MultiplayPassive = false;

	seer.type.Sight = 0;
	CheckIs("no sight: nothing", seer.Look(world), 0);
	seer.type.Sight = 1;
	CheckIs("sight 1", seer.Look(world), 1);

	// Height: 10 leptons over 1 per step gives 100 steps of 1 %: sight
	// 1 * (100 * 0.01 + 1.0) = 2 (the product chops to 1.0 exactly).
	rules.LeptonsPerSightIncrease = 1;
	seer.unit.Location.Z = 10;
	CheckIs("raised: sight doubled", seer.Look(world), 2);
	CheckIs("raised: the increase kept", seer.unit.SightIncrease, 100);
	// 13 leptons: 130 steps, kept as a signed byte (-126): sight
	// 1 * (-1.26 + 1.0), truncated to 0.
	seer.unit.Location.Z = 13;
	CheckIs("raised past a byte: wraps, nothing", seer.Look(world), 0);
	CheckIs("raised past a byte: the increase wrapped", seer.unit.SightIncrease, -126);
	seer.unit.Location.Z = 0;
	rules.LeptonsPerSightIncrease = 100;

	// Veterans: [General] VeteranSight 0.5 halves the sight of one with
	// the ability (2 to 1; 1 to 0).
	rules.VeteranSight = 0.5;
	seer.type.Sight = 2;
	seer.unit.Veterancy = VeterancyStruct(1.0f);
	CheckIs("veteran without the ability", seer.Look(world), 2);
	seer.type.VeteranAbilities.Flags[5] = true;
	CheckIs("veteran with SIGHT: halved", seer.Look(world), 1);
	seer.type.Sight = 1;
	CheckIs("veteran with SIGHT, sight 1: nothing", seer.Look(world), 0);
	seer.type.Sight = 2;
	rules.VeteranSight = 0.0;
	CheckIs("veteran, VeteranSight 0: unchanged", seer.Look(world), 2);
	rules.VeteranSight = 0.5;
	seer.type.VeteranAbilities.Flags[5] = false;
	seer.type.EliteAbilities.Flags[5] = true;
	CheckIs("veteran with only the elite SIGHT: unchanged", seer.Look(world), 2);
	seer.unit.Veterancy = VeterancyStruct(2.0f);
	CheckIs("elite with the elite SIGHT: halved", seer.Look(world), 1);
	seer.type.EliteAbilities.Flags[5] = false;
	seer.type.VeteranAbilities.Flags[5] = true;
	CheckIs("elite with the veteran SIGHT: halved", seer.Look(world), 1);
	seer.unit.Veterancy = VeterancyStruct(0.5f);
	CheckIs("rookie: unchanged", seer.Look(world), 2);
	seer.type.VeteranAbilities.Flags[5] = false;
	rules.VeteranSight = 0.0;

	// Another house's techno reveals nothing for the player.
	// (A house index of its own: two houses at -1 count as allied, and
	// the rules' AllyReveal, the constructor's true, would let it see.)
	HouseClass other;
	other.Type = &seer.country;
	other.ArrayIndex = 5;
	HouseClass::CurrentPlayer = &other;
	CheckIs("another house: nothing", seer.Look(world), 0);
	other.Type = nullptr;

	HouseClass::CurrentPlayer = savedPlayer;
	if constexpr (Fixes::Enabled) {
		// FIX SeeZeroSightStep: a rule of 0, no height step (the
		// executable divides by it, an integer divide fault).
		rules.LeptonsPerSightIncrease = 0;
		seer.unit.Location.Z = 50;
		HouseClass::CurrentPlayer = &seer.owner;
		CheckIs("no LeptonsPerSightIncrease: no increase", seer.Look(world), 2);
		CheckIs("no LeptonsPerSightIncrease: 0 kept", seer.unit.SightIncrease, 0);
		HouseClass::CurrentPlayer = savedPlayer;
	}
	seer.owner.Type = nullptr;
}

} // namespace

int main()
{
	static World world;
	TestSee(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
