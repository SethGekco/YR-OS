// The whole game's checksum (0x67C6E0; wave 26, w26c15). Expected values
// by hand from the disassembly: the order of the 48 vectors (read off the
// loops' Items and Count words, YRpp naming each vector), each object's
// slot 13 once per round with the Count read anew, then the player's
// house index (skipped without a player), the frame and the selection's
// count. Each vector holds probes (an AbstractClass whose slot 13 feeds
// its own number and logs it), stored through the vector's own pointer
// type; the expected value is a twin engine fed the scenario's share
// (ScenarioClass::Compute_CRC, verified in w16u_scenariodefaults_test)
// and the same numbers in the order read off the disassembly.
// VERIFIES 0x67C6E0
#include "game/gamecrc.h"

#include "abstract/abstractclass.h"
#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "aitrigger/aitriggertypeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildinglight/buildinglightclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "empulse/empulseclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "lighting/lightsourceclass.h"
#include "map/waypointpathclass.h"
#include "object/objectclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "particle/particleclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "particle/particletypeclass.h"
#include "runtime/crc.h"
#include "scenario/scenarioclass.h"
#include "side/sideclass.h"
#include "smudge/smudgetypeclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "tube/tubeclass.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimclass.h"
#include "voxelanim/voxelanimtypeclass.h"

#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <type_traits>
#include <vector>

namespace {

int failures = 0;

void Check(bool ok, char const * what)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

std::vector<int> fed;

// An object whose slot 13 feeds its number (and logs it); `then` runs
// after, once.
class Probe : public AbstractClass
{
public:
	explicit Probe(int number) : Number(number) {}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	void ComputeCRC(CRCEngine & crc) const override
	{
		crc(Number);
		fed.push_back(Number);
		if (Then) {
			auto const then = Then;
			Then = nullptr;
			then();
		}
	}
	int Number;
	mutable std::function<void()> Then;
};

// The probe stored in `vector` through the vector's own pointer type (the
// loop calls slot 13 through it).
template<class Vector>
void Put(Vector & vector, Probe & probe)
{
	using Pointer = std::remove_cv_t<std::remove_reference_t<decltype(vector.Items[0])>>;
	vector.AddItem(reinterpret_cast<Pointer>(&probe));
}

// Every vector, in the executable's order, as a call on each.
template<class Visit>
void EachVector(Visit && visit)
{
	visit(HouseTypeClass::Array);
	visit(HouseClass::Array);
	visit(UnitTypeClass::Array);
	visit(UnitClass::Array);
	visit(InfantryTypeClass::Array);
	visit(InfantryClass::Array);
	visit(BuildingTypeClass::Array);
	visit(BuildingClass::Array);
	visit(AircraftTypeClass::Array);
	visit(AircraftClass::Array);
	visit(AITriggerTypeClass::Array);
	visit(AnimClass::Array);
	visit(AnimTypeClass::Array);
	visit(TaskForceClass::Array);
	visit(TeamTypeClass::Array);
	visit(TeamClass::Array);
	visit(ScriptTypeClass::Array);
	visit(ScriptClass::Array);
	visit(TagTypeClass::Array);
	visit(TagClass::Array);
	visit(TriggerTypeClass::Array);
	visit(TriggerClass::Array);
	visit(TActionClass::Array);
	visit(TEventClass::Array);
	visit(FactoryClass::Array);
	visit(VoxelAnimTypeClass::Array);
	visit(VoxelAnimClass::Array);
	visit(WarheadTypeClass::Array);
	visit(WeaponTypeClass::Array);
	visit(ParticleTypeClass::Array);
	visit(ParticleClass::Array);
	visit(ParticleSystemClass::Array);
	visit(ParticleSystemTypeClass::Array);
	visit(BulletTypeClass::Array);
	visit(BulletClass::Array);
	visit(WaypointPathClass::Array);
	visit(SmudgeTypeClass::Array);
	visit(OverlayTypeClass::Array);
	visit(LightSourceClass::Array);
	visit(BuildingLightClass::Array);
	visit(TubeClass::Array);
	visit(SideClass::Array);
	visit(TiberiumClass::Array);
	visit(EMPulseClass::Array);
	visit(SuperWeaponTypeClass::Array);
	visit(SuperClass::Array);
	visit(TerrainTypeClass::Array);
	visit(TerrainClass::Array);
}

unsigned Twin(ScenarioClass const & scenario, std::vector<int> const & numbers, bool player, int index, int frame,
	int selected)
{
	CRCEngine e;
	scenario.Compute_CRC(e);
	for (int number : numbers) {
		e(number);
	}
	if (player) {
		e(index);
	}
	e(frame);
	e(selected);
	return e();
}

void TestCRC()
{
	static ScenarioClass scenario;
	std::strcpy(scenario.UIName, "Name:A01"); // staged bytes before the first word
	scenario.ElapsedTimer.StartTime = -1;    // stopped: no clock
	scenario.ElapsedTimer.TimeLeft = 77;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 4321;
	static HouseClass house;
	house.ArrayIndex = 6;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &house;

	int empty = 0;
	int vectors = 0;
	EachVector([&](auto & vector) {
		++vectors;
		empty += vector.Count == 0 ? 1 : 0;
	});
	Check(vectors == 48 && empty == 48, "48 vectors, all empty at the start");

	// Nothing in the vectors: the scenario, the player's index, the frame
	// and the selection's count.
	CRCEngine const bare = Game::Compute_Game_CRC();
	CRCEngine copy = bare;
	Check(copy() == Twin(scenario, {}, true, 6, 4321, 0), "empty: scenario, player, frame, selection");

	// One probe per vector, numbered in the executable's order; two in the
	// first and the last; the selection 3 long.
	static std::deque<Probe> probes; // never moved
	int number = 0;
	EachVector([&](auto & vector) {
		++number;
		probes.emplace_back(number);
		Put(vector, probes.back());
		if (number == 1 || number == 48) {
			probes.emplace_back(100 + number);
			Put(vector, probes.back());
		}
	});
	ObjectClass::CurrentObjects.AddItem(nullptr);
	ObjectClass::CurrentObjects.AddItem(nullptr);
	ObjectClass::CurrentObjects.AddItem(nullptr);
	std::vector<int> order;
	for (int i = 1; i <= 48; ++i) {
		order.push_back(i);
		if (i == 1 || i == 48) {
			order.push_back(100 + i);
		}
	}
	fed.clear();
	CRCEngine full = Game::Compute_Game_CRC();
	Check(fed == order, "every object once, the vectors in the executable's order");
	Check(full() == Twin(scenario, order, true, 6, 4321, 3), "full: the twin's value");
	Check(full() != Twin(scenario, order, true, 6, 4321, 2) && full() != Twin(scenario, order, false, 6, 4321, 3),
		"full: the selection's count and the player's index count");
	// Order matters: two neighbouring vectors swapped give another value.
	std::vector<int> swapped = order;
	std::swap(swapped[2], swapped[3]);
	Check(full() != Twin(scenario, swapped, true, 6, 4321, 3), "full: the order is in the value");

	// No player: no index fed.
	HouseClass::CurrentPlayer = nullptr;
	fed.clear();
	CRCEngine alone = Game::Compute_Game_CRC();
	Check(fed == order && alone() == Twin(scenario, order, false, 0, 4321, 3), "no player: no index");
	HouseClass::CurrentPlayer = &house;

	// The Count is read anew each round: an object the last vector's first
	// probe adds while it is fed is fed in the same pass.
	Probe late(200);
	Probe * first48 = nullptr;
	for (Probe & probe : probes) {
		first48 = probe.Number == 48 ? &probe : first48;
	}
	first48->Then = [&] { Put(TerrainClass::Array, late); };
	fed.clear();
	CRCEngine grown = Game::Compute_Game_CRC();
	std::vector<int> longer = order;
	longer.push_back(200);
	Check(fed == longer && grown() == Twin(scenario, longer, true, 6, 4321, 3), "the Count read anew: the late object fed");

	EachVector([](auto & vector) { vector.Clear(); });
	ObjectClass::CurrentObjects.Clear();
	HouseClass::CurrentPlayer = savedPlayer;
	Unsorted::CurrentFrame = savedFrame;
	ScenarioClass::Instance = savedScenario;
}

} // namespace

int main()
{
	TestCRC();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w26c15_gamecrc: ok\n");
	return 0;
}
