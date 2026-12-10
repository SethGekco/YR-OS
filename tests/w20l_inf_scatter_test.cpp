// InfantryClass slot 93, Scatter (wave 20b, lower range): where a soldier
// scatters to, run by its qualified name on the wave 10a world. Expected
// values by hand from the disassembly of 0x51D0D0: the way away from the
// given position is atan2(dy, -dx) turned into a raw facing ((angle -
// pi / 2) x -65536 / (2 pi)) and an eighth (((raw >> 12) + 1) >> 1): an
// attacker west of the soldier gives east (2), north gives south (4),
// east gives west (6), south gives north (0); a soldier off the centre of
// its cell goes away from the centre. The first neighbour tried is that
// eighth plus the scenario draw RandomRanged(0, 4) less 2 (read from a
// copy of the generator), then the next ones clockwise; one the soldier
// may not enter, one covered by a raised cell south-east of it (a cell
// two levels up at +1, +1) and a bridge head are passed over, the first
// enterable one being kept as the fallback. The neighbour offsets are the
// FacingType order: N (0, -1), NE (1, -1), E (1, 0), SE (1, 1), S (0, 1),
// SW (-1, 1), W (-1, 0), NW (-1, -1).
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

int const OffsetX[8] = {0, 1, 1, 1, 0, -1, -1, -1};
int const OffsetY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

struct Ask
{
	CellClass * Cell;
	int Facing;
	int Level;
	CellClass * Source;
	bool Alt;
};

// A soldier whose cell question (slot 107) is scripted: 7 for a blocked
// cell, else 0; every question recorded.
struct Soldier : FakeInfantry
{
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		Asked.push_back(Ask{destination, static_cast<int>(facing), level, source, alt});
		for (CellClass const * blocked : Blocked) {
			if (blocked == destination) {
				return 7;
			}
		}
		return 0;
	}
	mutable std::vector<Ask> Asked;
	std::vector<CellClass *> Blocked;
};

// The moving locomotor of the wave 12a tests, heading where the test
// says; Process counts.
struct Legs : Motor
{
	bool OPENYR_SYSTEM_CALL Process() override
	{
		++Processes;
		return true;
	}
	int Processes = 0;
};

HouseClass * human = nullptr;    // never deleted (a global house outlives the
HouseClass * computer = nullptr; // notification lists it would leave)
InfantryTypeClass * type = nullptr;
Soldier * soldier = nullptr;
Legs * motor = nullptr;

bool Same(Randomizer const & left, Randomizer const & right)
{
	return left.Next1 == right.Next1 && left.Next2 == right.Next2
		&& std::memcmp(left.Table, right.Table, sizeof left.Table) == 0;
}

// The draw the body makes, from a copy of the generator.
int Draw()
{
	Randomizer twin = ScenarioClass::Instance->Random;
	return twin.RandomRanged(0, 4);
}

Randomizer AfterDraw()
{
	Randomizer twin = ScenarioClass::Instance->Random;
	twin.RandomRanged(0, 4);
	return twin;
}

CellClass * Neighbour(int direction)
{
	return &world->At(5 + OffsetX[direction & 7], 5 + OffsetY[direction & 7]);
}

// A computer player's soldier at the centre of cell (5, 5), standing,
// guarding, heading nowhere else; the guard mission scatters.
void Fresh(unsigned seed = 77u)
{
	world->Reset();
	ScenarioClass::Instance->Random = Randomizer(seed);
	Place(*soldier, Centre(5, 5));
	soldier->Owner = computer;
	soldier->Locomotor = motor;
	soldier->CurrentMission = Mission::Guard;
	soldier->QueuedMission = Mission::None;
	soldier->SequenceAnim = Sequence::Ready;
	soldier->Target = nullptr;
	soldier->Destination = nullptr;
	soldier->Team = nullptr;
	soldier->OnBridge = false;
	soldier->DestinationsSet = 0;
	soldier->LastDestinationSet = nullptr;
	soldier->AnimsPlayed = 0;
	soldier->LastAnimPlayed = Sequence::Nothing;
	soldier->Asked.clear();
	soldier->Blocked.clear();
	type->Fraidycat = false;
	motor->Moving = false;
	motor->HeadScripted = true;
	motor->Heading = Centre(5, 5);
	motor->Processes = 0;
	MissionControlClass::Array[static_cast<int>(Mission::Guard)].Scatter = true;
	RulesClass::Instance->PlayerScatter = false;
}

// Nothing happened: no question, no destination, no mission, no draw.
bool Nothing(Randomizer const & before)
{
	return soldier->Asked.empty() && soldier->DestinationsSet == 0 && soldier->QueuedMission == Mission::None
		&& Same(before, ScenarioClass::Instance->Random);
}

// Told to move to the neighbour in `direction`.
bool MovedTo(int direction)
{
	return soldier->QueuedMission == Mission::Move && soldier->DestinationsSet == 1
		&& soldier->LastDestinationSet == Neighbour(direction);
}

CoordStruct const West{Centre(5, 5).X - 512, Centre(5, 5).Y, 0};
CoordStruct const North{Centre(5, 5).X, Centre(5, 5).Y - 512, 0};
CoordStruct const East{Centre(5, 5).X + 512, Centre(5, 5).Y, 0};
CoordStruct const South{Centre(5, 5).X, Centre(5, 5).Y + 512, 0};

void TestAway()
{
	struct
	{
		char const * what;
		CoordStruct from;
		int eighth;
	} const cases[] = {{"from the west: east", West, 2}, {"from the north: south", North, 4},
		{"from the east: west", East, 6}, {"from the south: north", South, 0}};
	for (unsigned seed : {77u, 1u, 4242u}) {
		for (auto const & c : cases) {
			Fresh(seed);
			int const draw = Draw();
			Randomizer const after = AfterDraw();
			int const first = (c.eighth + draw - 2) & 7;
			soldier->InfantryClass::Scatter(c.from, true, false);
			// VERIFIES 0x51D0D0
			Check(c.what, MovedTo(first) && Same(after, ScenarioClass::Instance->Random));
			Check("the first cell asked: that facing, the soldier's level, no source, alt",
				soldier->Asked.size() == 1 && soldier->Asked[0].Cell == Neighbour(first)
					&& soldier->Asked[0].Facing == first && soldier->Asked[0].Level == 0
					&& soldier->Asked[0].Source == nullptr && soldier->Asked[0].Alt);
			Check("not processed", motor->Processes == 0);
		}
	}
}

void TestPassedOver()
{
	// A cell it may not enter: the next one clockwise.
	Fresh();
	int const first = (2 + Draw() - 2) & 7;
	soldier->Blocked.push_back(Neighbour(first));
	soldier->InfantryClass::Scatter(West, true, false);
	Check("blocked: the next one", MovedTo(first + 1) && soldier->Asked.size() == 2
		&& soldier->Asked[1].Cell == Neighbour(first + 1) && soldier->Asked[1].Facing == ((first + 1) & 7));
	// All blocked: nowhere.
	Fresh();
	for (int i = 0; i < 8; ++i) {
		soldier->Blocked.push_back(Neighbour(i));
	}
	soldier->InfantryClass::Scatter(West, true, false);
	Check("all blocked: no move", soldier->Asked.size() == 8 && soldier->DestinationsSet == 0
		&& soldier->QueuedMission == Mission::None);
	// A bridge head: the next one; when all are, the first enterable.
	Fresh();
	int const bridged = (2 + Draw() - 2) & 7;
	Neighbour(bridged)->Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
	soldier->InfantryClass::Scatter(West, true, false);
	Check("bridge head: the next one", MovedTo(bridged + 1));
	Fresh();
	int const fallback = (2 + Draw() - 2) & 7;
	for (int i = 0; i < 8; ++i) {
		Neighbour(i)->Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
	}
	soldier->InfantryClass::Scatter(West, true, false);
	Check("all bridge heads: the first enterable", MovedTo(fallback) && soldier->Asked.size() == 8);
	Fresh();
	int const second = (2 + Draw() - 2) & 7;
	for (int i = 0; i < 8; ++i) {
		Neighbour(i)->Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
	}
	soldier->Blocked.push_back(Neighbour(second));
	soldier->InfantryClass::Scatter(West, true, false);
	Check("all bridge heads, the first blocked: the second", MovedTo(second + 1));
	// Covered by a cell two levels up south-east of it: the next one.
	Fresh();
	int const covered = (2 + Draw() - 2) & 7;
	world->At(5 + OffsetX[covered] + 1, 5 + OffsetY[covered] + 1).Level = 2;
	soldier->InfantryClass::Scatter(West, true, false);
	Check("covered: the next one", MovedTo(covered + 1));
}

void TestGates()
{
	// A human's deployed soldier stays.
	Fresh();
	soldier->Owner = human;
	soldier->SequenceAnim = Sequence::Deployed;
	Randomizer before = ScenarioClass::Instance->Random;
	soldier->InfantryClass::Scatter(West, true, false);
	Check("human's deployed: stays", Nothing(before) && soldier->AnimsPlayed == 0);
	// Told with both flags it undeploys (not forced) and scatters.
	Fresh();
	soldier->Owner = human;
	soldier->SequenceAnim = Sequence::Deployed;
	int first = (2 + Draw() - 2) & 7;
	soldier->InfantryClass::Scatter(West, true, true);
	Check("deployed, both flags: Undeploy, then scatters", soldier->AnimsPlayed == 1
		&& soldier->LastAnimPlayed == Sequence::Undeploy && !soldier->LastAnimForced && !soldier->LastAnimRandomStart
		&& MovedTo(first));
	// A computer's deployed soldier scatters (Deployed may be cut short).
	Fresh();
	soldier->SequenceAnim = Sequence::Deployed;
	first = (2 + Draw() - 2) & 7;
	soldier->InfantryClass::Scatter(West, true, false);
	Check("computer's deployed: scatters, no undeploy", soldier->AnimsPlayed == 0 && MovedTo(first));

	// No locomotor: the executable raises E_POINTER (0x7DC720); FIX
	// InfantryNullLocomotor does nothing.
	if constexpr (Fixes::Enabled) {
		Fresh();
		soldier->Locomotor = nullptr;
		before = ScenarioClass::Instance->Random;
		soldier->InfantryClass::Scatter(West, true, false);
		Check("no locomotor: nothing (fix)", Nothing(before));
		soldier->Locomotor = motor;
	}

	// On the move the mission counts: a guard mission that does not
	// scatter keeps it.
	Fresh();
	motor->Moving = true;
	MissionControlClass::Array[static_cast<int>(Mission::Guard)].Scatter = false;
	before = ScenarioClass::Instance->Random;
	soldier->InfantryClass::Scatter(West, true, false);
	Check("moving, the mission does not scatter: nothing", Nothing(before));
	Fresh();
	MissionControlClass::Array[static_cast<int>(Mission::Guard)].Scatter = false;
	first = (2 + Draw() - 2) & 7;
	soldier->InfantryClass::Scatter(West, true, false);
	Check("standing, mission ignored: scatters", MovedTo(first));

	// The mission not ignored: it must scatter, and the soldier must be a
	// Fraidycat.
	Fresh();
	type->Fraidycat = true;
	MissionControlClass::Array[static_cast<int>(Mission::Guard)].Scatter = false;
	before = ScenarioClass::Instance->Random;
	soldier->InfantryClass::Scatter(West, false, false);
	Check("the mission does not scatter: nothing", Nothing(before));
	Fresh();
	type->Fraidycat = true;
	first = (2 + Draw() - 2) & 7;
	soldier->InfantryClass::Scatter(West, false, false);
	Check("a computer's fraidycat: scatters", MovedTo(first));
	Fresh();
	before = ScenarioClass::Instance->Random;
	soldier->InfantryClass::Scatter(West, false, false);
	Check("not a fraidycat: nothing", Nothing(before));
	// A human's fraidycat outside a team only with PlayerScatter or the
	// destination ignored.
	Fresh();
	type->Fraidycat = true;
	soldier->Owner = human;
	before = ScenarioClass::Instance->Random;
	soldier->InfantryClass::Scatter(West, false, false);
	Check("a human's fraidycat: nothing", Nothing(before));
	Fresh();
	type->Fraidycat = true;
	soldier->Owner = human;
	RulesClass::Instance->PlayerScatter = true;
	first = (2 + Draw() - 2) & 7;
	soldier->InfantryClass::Scatter(West, false, false);
	Check("a human's fraidycat, PlayerScatter: scatters", MovedTo(first));
	Fresh();
	type->Fraidycat = true;
	soldier->Owner = human;
	first = (2 + Draw() - 2) & 7;
	soldier->InfantryClass::Scatter(West, false, true);
	Check("a human's fraidycat, destination ignored: scatters", MovedTo(first));

	// A sequence that may not be cut short: nothing; Undeploy is let
	// through.
	Fresh();
	soldier->SequenceAnim = Sequence::Down;
	before = ScenarioClass::Instance->Random;
	soldier->InfantryClass::Scatter(West, true, false);
	Check("going down: nothing", Nothing(before));
	Fresh();
	soldier->SequenceAnim = Sequence::Undeploy;
	first = (2 + Draw() - 2) & 7;
	soldier->InfantryClass::Scatter(West, true, false);
	Check("undeploying: scatters", MovedTo(first));
}

void TestFromNowhere()
{
	// From the zero position: the nearest free place around where it is
	// going, for its speed type (Foot, 0). The foot cost of clear ground
	// is 0 on this world, so there is none: the neighbours, starting away
	// from the centre of its cell, or the way it faces at the centre.
	struct
	{
		char const * what;
		CoordStruct at;
		int eighth;
	} const cases[] = {{"east of the centre: east", {5 * 256 + 192, 5 * 256 + 128, 0}, 2},
		{"north of the centre: north", {5 * 256 + 128, 5 * 256 + 64, 0}, 0},
		{"south-west of the centre: south-west", {5 * 256 + 64, 5 * 256 + 192, 0}, 5},
		{"at the centre: its facing (south)", Centre(5, 5), 4}};
	for (auto const & c : cases) {
		Fresh();
		soldier->Location = c.at;
		soldier->PrimaryFacing.SetCurrent(Dir(0x8000));
		int const first = (c.eighth + Draw() - 2) & 7;
		Randomizer const after = AfterDraw();
		soldier->InfantryClass::Scatter(CoordStruct{0, 0, 0}, true, false);
		Check(c.what, MovedTo(first) && motor->Processes == 0 && Same(after, ScenarioClass::Instance->Random));
	}
	// Walkable ground: the place found is the destination, at once
	// processed, with no mission queued and no neighbour asked. The cell
	// it is heading for is free: that cell.
	float const saved = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = 1.0f;
	Fresh();
	motor->Heading = Centre(6, 6);
	Randomizer const after = AfterDraw();
	soldier->InfantryClass::Scatter(CoordStruct{0, 0, 0}, true, false);
	Check("walkable: the place found, processed", soldier->DestinationsSet == 1
		&& soldier->LastDestinationSet == &world->At(6, 6) && motor->Processes == 1);
	Check("walkable: no mission, no neighbour, one draw", soldier->QueuedMission == Mission::None
		&& soldier->Asked.empty() && Same(after, ScenarioClass::Instance->Random));
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = saved;
}

} // namespace

int main()
{
	RulesToTheEnd();
	world = new World; // never freed, as the other tests on this world
	SessionClass::Instance.GameMode = 0;
	HouseTypeClass * const country = new HouseTypeClass; // never deleted
	human = new HouseClass;
	human->Type = country;
	human->ArrayIndex = 0;
	human->IsHumanPlayer = true;
	computer = new HouseClass;
	computer->Type = country;
	computer->ArrayIndex = 1;
	computer->IsHumanPlayer = false;
	MissionControlClass const savedGuard = MissionControlClass::Array[static_cast<int>(Mission::Guard)];
	type = new InfantryTypeClass;       // never deleted
	type->Strength = 100;
	soldier = new Soldier;              // never deleted
	soldier->Type = type;
	motor = new Legs;                   // never deleted

	TestAway();
	TestPassedOver();
	TestGates();
	TestFromNowhere();

	MissionControlClass::Array[static_cast<int>(Mission::Guard)] = savedGuard;
	world->Reset();
	if (failures == 0) {
		std::printf("w20l_inf_scatter: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
