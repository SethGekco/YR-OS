// The units a multiplayer house starts its base with (wave 17a, shell pass).
// VERIFIES 0x5D7030
// VERIFIES 0x5CB440
// VERIFIES 0x5CAAC0
//
// Expected values by hand from the disassembly. UnitClass is concrete since
// wave 21a: the unit is made on the wave 10a ground but cannot be put down
// (Game::IsActive is off, so ObjectClass::Unlimbo refuses, at the base
// centre and at every cell ScenarioClass::PlaceNear tries), so it is
// deleted again and the answer is the one for "nothing made"; the answers
// before the making, the order of the tests and the siege's choice between
// its own yard and the base's units are pinned. The placing paths that
// succeed are not reached.
#include "w10a_world.h"
#include "w24l_standinlocomotor.h"

#include "mpgamemode/mpgamemodeclass.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

// The slots still pure, filled in so that a mode can be made.
template<class Base>
struct Playable : Base
{
	int FirstValidMapIndex() override { return 0; }
	int RandomHumanCountryIndex() override { return 0; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
};

struct Siege : Playable<MPSiegeClass>
{
	bool StartingPositionsToHouseBaseCells2(bool) override { return false; }
};

void Bases(bool on)
{
	SessionClass::Instance.Config.Bases = on; // 0xA8B258
}

void TestBase(HouseClass * house, UnitTypeClass * owned, UnitTypeClass * foreign)
{
	Playable<MPGameModeClass> mode;
	DynamicVectorClass<UnitTypeClass *> & units = RulesClass::Instance->BaseUnit;

	// Without bases: true at once (the list is not looked at).
	Bases(false);
	units.Clear();
	units.AddItem(owned);
	Check("base: no bases", mode.SpawnBaseUnits(house, 0));
	Check("base: no bases, a null house", mode.SpawnBaseUnits(nullptr, 0));

	// With bases: no type the country owns, false.
	Bases(true);
	units.Clear();
	Check("base: an empty list", !mode.SpawnBaseUnits(house, 0));
	units.AddItem(foreign);
	Check("base: nothing owned", !mode.SpawnBaseUnits(house, 0));

	// An owned type: the unit, made and deleted again (it cannot be put
	// down), false.
	units.AddItem(owned);
	int const made = UnitClass::Array.Count;
	Check("base: owned, cannot be put down", !mode.SpawnBaseUnits(house, 0));
	Check("base: the unit is deleted again", GameNewWorks<UnitClass> && UnitClass::Array.Count == made);
	units.Clear();
	Bases(false);
}

void TestUnholy(HouseClass * house, UnitTypeClass * owned)
{
	Playable<MPUnholyAllianceClass> mode;
	DynamicVectorClass<UnitTypeClass *> & units = RulesClass::Instance->BaseUnit;

	// Nothing listed: no failure, true (with bases off: not read).
	Bases(false);
	units.Clear();
	Check("unholy: an empty list", mode.SpawnBaseUnits(house, 0));
	Bases(true);
	Check("unholy: an empty list, bases on", mode.SpawnBaseUnits(house, 0));

	// A null entry fails, and so does a unit that cannot be made (each
	// entry made whether the country owns it or not).
	units.AddItem(nullptr);
	Check("unholy: a null entry", !mode.SpawnBaseUnits(house, 0));
	units.Clear();
	units.AddItem(owned);
	int const made = UnitClass::Array.Count;
	Check("unholy: cannot be put down", !mode.SpawnBaseUnits(house, 0));
	Check("unholy: the unit is deleted again", UnitClass::Array.Count == made);
	units.Clear();
	Bases(false);
}

void TestSiege(HouseClass * house, UnitTypeClass * owned)
{
	Siege mode;
	static NodeNameType nodes[2] = {};
	NodeNameType::Array.Clear();
	RulesClass::Instance->BaseUnit.Clear();
	RulesClass::Instance->BuildConst.Clear();

	// No node for the house: the base's units, but false even when they
	// were all right (bases off: the base answers true).
	Bases(false);
	Check("siege: no nodes", !mode.SpawnBaseUnits(house, 0));
	nodes[0].HouseIndex = 3;
	nodes[0].SpectatorFlag = 2;
	NodeNameType::Array.AddItem(&nodes[0]);
	Check("siege: another house's node", !mode.SpawnBaseUnits(house, 0));

	// An attacker (team 2) or an observer: the base's answer.
	nodes[1].HouseIndex = 5;
	nodes[1].SpectatorFlag = 2;
	NodeNameType::Array.AddItem(&nodes[1]);
	Check("siege: an attacker, no bases", mode.SpawnBaseUnits(house, 0));
	nodes[1].SpectatorFlag = 0xFFFFFFFFu;
	Check("siege: an observer, no bases", mode.SpawnBaseUnits(house, 0));
	nodes[1].SpectatorFlag = 0;
	Check("siege: team 0, no bases", mode.SpawnBaseUnits(house, 0));
	Bases(true);
	nodes[1].SpectatorFlag = 2;
	Check("siege: an attacker, bases, nothing listed", !mode.SpawnBaseUnits(house, 0));
	RulesClass::Instance->BaseUnit.AddItem(owned);
	Check("siege: an attacker, bases, cannot be put down", !mode.SpawnBaseUnits(house, 0));

	// The defender (team 1): a construction yard, whatever the bases
	// option; none buildable, false.
	Bases(false);
	nodes[1].SpectatorFlag = 1;
	Check("siege: the defender, no yard", !mode.SpawnBaseUnits(house, 0));
	// The first matching node counts: the house's node after another
	// house's defender.
	nodes[0].SpectatorFlag = 1;
	nodes[1].SpectatorFlag = 2;
	Check("siege: another house defends", mode.SpawnBaseUnits(house, 0));
	// Two nodes for the house: the first decides.
	nodes[0].HouseIndex = 5;
	Check("siege: the first node defends", !mode.SpawnBaseUnits(house, 0));
	nodes[0].SpectatorFlag = 2;
	nodes[1].SpectatorFlag = 1;
	Check("siege: the first node attacks", mode.SpawnBaseUnits(house, 0));

	NodeNameType::Array.Clear();
	RulesClass::Instance->BaseUnit.Clear();
	Bases(false);
}

} // namespace

int main()
{
	// The ground the made units fail to be put down on (it also sets
	// RulesClass::Instance and ScenarioClass::Instance).
	static W10a::World world;
	// The country's ParentCountry names no house type (-1): bit 31 of
	// OwnerFlags is the one tested (as the executable's shift does).
	auto * const country = new HouseTypeClass;
	auto * const house = new HouseClass;
	house->Type = country;
	house->ArrayIndex = 5;
	auto * const owned = new UnitTypeClass;
	owned->OwnerFlags = 0x80000000u;
	owned->ArrayIndex = 0; // so the house can count the unit (HouseClass::AddTracking 0x4FF700)
	auto * const foreign = new UnitTypeClass;
	foreign->OwnerFlags = 0x7FFFFFFFu;
	// The game registers its locomotor classes at start-up; the vehicle's
	// constructor makes the type's (Drive) and raises a COM error without
	// one, as the executable does (FIX UnitNewNoLocomotor).
	Platform_RegisterComClass(owned->Locomotor, MakeStandInLocomotor);

	TestBase(house, owned, foreign);
	TestUnholy(house, owned);
	TestSiege(house, owned);
	if (failures == 0) {
		std::printf("w17s_spawnbase_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
