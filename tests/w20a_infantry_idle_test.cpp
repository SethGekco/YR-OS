// InfantryClass::UpdateIdleAction (slot 286, wave 20a), run by its
// qualified name on the wave 10a world. Expected values by hand from the
// disassembly: the span is IdleActionFrequency x 450 plus the draw's share
// of IdleActionFrequency x 1350 frames; with a frequency of 1 that is
// 450 + 1350 x draw / 0x7FFFFFFE, truncated (integer division here). With
// the frequency 0.3 the shortest span chops to 134.99999999999997 (the
// nearest product is 135.0), so a draw of 0 gives 134, and the facing's
// padding word over that double's slot is 0xFFFF. Which action is drawn
// is read from a copy of the scenario's generator, drawn in the order the
// disassembly draws.
// VERIFIES 0x51CDB0
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace W12n;

namespace {

World * world = nullptr;
HouseClass * me = nullptr;    // the player, a human
HouseClass * enemy = nullptr; // a computer house
HouseClass * houses[2] = {};

struct Soldier : FakeInfantry
{
	bool IsItTimeForIdleActionYet() const override { return Time; }
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		LastScatter = coords;
		LastScatterMission = ignoreMission;
		LastScatterDestination = ignoreDestination;
	}
	bool PlayAnim(Sequence index, bool force, bool randomStartFrame) override
	{
		Anims += std::to_string(static_cast<int>(index)) + (force ? "f" : "") + (randomStartFrame ? "r" : "") + ";";
		return true;
	}

	bool Time = true;
	int Scatters = 0;
	CoordStruct LastScatter{-1, -1, -1};
	bool LastScatterMission = false;
	bool LastScatterDestination = true;
	std::string Anims;
};

bool Same(Randomizer const & left, Randomizer const & right)
{
	return left.Next1 == right.Next1 && left.Next2 == right.Next2
		&& std::memcmp(left.Table, right.Table, sizeof left.Table) == 0;
}

void Fresh()
{
	world->Reset();
	HouseClass::CurrentPlayer = me;
	me->IsHumanPlayer = true;
	enemy->IsHumanPlayer = false;
	SessionClass::Instance.GameMode = 0;
	world->Rules.IdleActionFrequency = 1.0;
	Unsorted::CurrentFrame = 100;
}

Soldier * Trooper(HouseClass * owner)
{
	Soldier * const soldier = new Soldier; // never deleted
	soldier->Type = new InfantryTypeClass; // never deleted
	soldier->Type->Strength = 100;
	soldier->Owner = owner;
	soldier->Location = CoordStruct{1000, 2000, 0};
	soldier->Type->VoiceComment.AddItem(7);
	return soldier;
}

// Ready for the next call: a facing no draw gives, a stopped timer, no
// records.
void Ready(Soldier * soldier)
{
	soldier->PrimaryFacing.DesiredFacing = DirStruct{0x1234, 0x5678};
	soldier->PrimaryFacing.StartFacing = DirStruct{0x1234, 0x5678};
	soldier->PrimaryFacing.ROT.Raw = 0;
	soldier->IdleActionTimer.StartTime = -1;
	soldier->IdleActionTimer.TimeLeft = -9;
	soldier->Scatters = 0;
	soldier->Anims.clear();
}

void TestNotTime()
{
	Fresh();
	Soldier * const soldier = Trooper(me);
	Ready(soldier);
	soldier->Time = false;
	Randomizer const before = ScenarioClass::Instance->Random;
	Check("not time: false", !soldier->InfantryClass::UpdateIdleAction());
	Check("not time: the timer, the generator, the facing untouched",
		soldier->IdleActionTimer.StartTime == -1 && soldier->IdleActionTimer.TimeLeft == -9
			&& Same(before, ScenarioClass::Instance->Random) && soldier->PrimaryFacing.DesiredFacing.Raw == 0x1234
			&& soldier->Anims.empty() && soldier->Scatters == 0);
}

// Every action, each seed's draws read from a copy of the generator.
void TestActions()
{
	Fresh();
	Soldier * const soldier = Trooper(me);
	bool seen[11] = {};
	int seenCount = 0;
	for (unsigned seed = 1; seed < 4000 && seenCount < 11; ++seed) {
		ScenarioClass::Instance->Random = Randomizer(seed);
		Randomizer twin = ScenarioClass::Instance->Random;
		long long const draw = twin.RandomRanged(0, 0x7FFFFFFE);
		int const pick = twin.RandomRanged(0, 10);
		int facing = -1;
		if (pick == 6 || pick == 8 || pick == 9 || pick == 10) {
			facing = twin.RandomRanged(0, 7);
		}
		Randomizer global = Randomizer::Global;
		Ready(soldier);
		bool const answer = soldier->InfantryClass::UpdateIdleAction();
		int const span = static_cast<int>(450 + 1350 * draw / 0x7FFFFFFE);
		char label[96];
		std::snprintf(label, sizeof label, "seed %u (pick %d): true, the timer started at %d", seed, pick, span);
		Check(label, answer && soldier->IdleActionTimer.StartTime == 100 && soldier->IdleActionTimer.TimeLeft == span);
		std::snprintf(label, sizeof label, "seed %u (pick %d): the scenario's draws", seed, pick);
		Check(label, Same(twin, ScenarioClass::Instance->Random));
		std::snprintf(label, sizeof label, "seed %u (pick %d): the action", seed, pick);
		bool acted = false;
		switch (pick) {
		case 1:
		case 2:
		case 7:
			global.RandomRanged(0, 2); // the voice draw: unselected, the player's, a comment
			acted = soldier->Anims == "10;" && Same(global, Randomizer::Global)
				&& soldier->PrimaryFacing.DesiredFacing.Raw == 0x1234;
			break;
		case 3:
		case 4:
		case 5:
			acted = soldier->Anims == "9;" && Same(global, Randomizer::Global)
				&& soldier->PrimaryFacing.DesiredFacing.Raw == 0x1234;
			break;
		case 6:
		case 8:
		case 9:
		case 10:
			acted = soldier->Anims.empty() && soldier->PrimaryFacing.DesiredFacing.Raw == (facing << 13)
				&& soldier->PrimaryFacing.DesiredFacing.Padding == 0 && soldier->PrimaryFacing.StartFacing.Raw == (facing << 13);
			break;
		default:
			acted = soldier->Anims.empty() && soldier->PrimaryFacing.DesiredFacing.Raw == 0x1234;
			break;
		}
		Check(label, acted && soldier->Scatters == 0); // a human's soldier, no cow: nobody runs
		if (!seen[pick]) {
			seen[pick] = true;
			++seenCount;
		}
	}
	Check("every action drawn", seenCount == 11);
}

// Finds a seed whose action draw (the second scenario draw) is `want`.
unsigned SeedFor(int want, bool cow, bool cowWanders)
{
	for (unsigned seed = 1; seed < 100000; ++seed) {
		Randomizer twin(seed);
		twin.RandomRanged(0, 0x7FFFFFFE);
		if (twin.RandomRanged(0, 10) != want) {
			continue;
		}
		if (cow && (twin.RandomRanged(0, 10) < 5) != cowWanders) {
			continue;
		}
		return seed;
	}
	return 0;
}

void TestVoice()
{
	Fresh();
	unsigned const seed = SeedFor(1, false, false);
	Soldier * const soldier = Trooper(me);
	auto run = [&] {
		ScenarioClass::Instance->Random = Randomizer(seed);
		Ready(soldier);
		Randomizer const global = Randomizer::Global;
		soldier->InfantryClass::UpdateIdleAction();
		return Same(global, Randomizer::Global);
	};
	soldier->IsSelected = true;
	Check("voice: selected, no global draw", run() && soldier->Anims == "10;");
	soldier->IsSelected = false;
	soldier->Type->VoiceComment.Clear();
	Check("voice: no comment, no global draw", run());
	soldier->Type->VoiceComment.AddItem(7);
	soldier->Owner = enemy;
	Check("voice: not the player's, no global draw", run());
	soldier->Owner = me;
	Check("voice: the player's, unselected, a comment: a global draw", !run());
}

void TestRunning()
{
	Fresh();
	Soldier * const coward = Trooper(enemy);
	coward->Type->Fraidycat = true;
	coward->PanicDurationLeft = 51;
	ScenarioClass::Instance->Random = Randomizer(5u);
	Randomizer twin = ScenarioClass::Instance->Random;
	twin.RandomRanged(0, 0x7FFFFFFE);
	Ready(coward);
	Check("panicking fraidycat: true", coward->InfantryClass::UpdateIdleAction());
	Check("panicking fraidycat: scatters to nowhere ignoring the mission, nothing else drawn",
		coward->Scatters == 1 && coward->LastScatter.X == 0 && coward->LastScatter.Y == 0 && coward->LastScatter.Z == 0
			&& coward->LastScatterMission && !coward->LastScatterDestination
			&& Same(twin, ScenarioClass::Instance->Random) && coward->IdleActionTimer.StartTime == 100
			&& coward->Anims.empty() && coward->PrimaryFacing.DesiredFacing.Raw == 0x1234);

	unsigned const three = SeedFor(3, false, false);
	coward->PanicDurationLeft = 50;
	ScenarioClass::Instance->Random = Randomizer(three);
	Ready(coward);
	coward->InfantryClass::UpdateIdleAction();
	Check("fraidycat with 50 frames of panic: Idle1, no scatter", coward->Scatters == 0 && coward->Anims == "9;");
	coward->PanicDurationLeft = 51;
	coward->Owner = me;
	ScenarioClass::Instance->Random = Randomizer(three);
	Ready(coward);
	coward->InfantryClass::UpdateIdleAction();
	Check("a human's panicking fraidycat: Idle1, no scatter", coward->Scatters == 0 && coward->Anims == "9;");

	// Action 8: a turn, then a fraidycat of a house no human controls
	// runs off (whatever its panic).
	unsigned const eight = SeedFor(8, false, false);
	coward->Owner = enemy;
	coward->PanicDurationLeft = 0;
	ScenarioClass::Instance->Random = Randomizer(eight);
	Ready(coward);
	coward->InfantryClass::UpdateIdleAction();
	Check("action 8, a computer's fraidycat: turns and scatters", coward->Scatters == 1 && coward->LastScatterMission
		&& !coward->LastScatterDestination && coward->PrimaryFacing.DesiredFacing.Raw != 0x1234);
	coward->Owner = me;
	ScenarioClass::Instance->Random = Randomizer(eight);
	Ready(coward);
	coward->InfantryClass::UpdateIdleAction();
	Check("action 8, a human's fraidycat: turns only", coward->Scatters == 0 && coward->PrimaryFacing.DesiredFacing.Raw != 0x1234);
	coward->Owner = enemy;
	coward->Type->Fraidycat = false;
	ScenarioClass::Instance->Random = Randomizer(eight);
	Ready(coward);
	coward->InfantryClass::UpdateIdleAction();
	Check("action 8, a computer's soldier: turns only", coward->Scatters == 0);

	// A cow (its type named COW, any case): a third draw; under 5 it is
	// action 8, and a cow always runs then, a human's too.
	Soldier * const cow = Trooper(me);
	std::strcpy(cow->Type->ID, "cow");
	unsigned const wanders = SeedFor(1, true, true);
	ScenarioClass::Instance->Random = Randomizer(wanders);
	twin = ScenarioClass::Instance->Random;
	twin.RandomRanged(0, 0x7FFFFFFE);
	twin.RandomRanged(0, 10);
	twin.RandomRanged(0, 10);
	int const facing = twin.RandomRanged(0, 7);
	Ready(cow);
	cow->InfantryClass::UpdateIdleAction();
	Check("a wandering cow: action 8, turns and scatters", cow->Scatters == 1 && cow->Anims.empty()
		&& cow->PrimaryFacing.DesiredFacing.Raw == (facing << 13) && Same(twin, ScenarioClass::Instance->Random));
	unsigned const stays = SeedFor(1, true, false);
	ScenarioClass::Instance->Random = Randomizer(stays);
	Ready(cow);
	cow->InfantryClass::UpdateIdleAction();
	Check("a cow that stays: its own action (Idle2)", cow->Scatters == 0 && cow->Anims == "10;");

	// Library Alpha 2 (RockPatch 1.05): IsCow= gives another type the
	// cow's ways (the same draws as the cow's above).
	std::strcpy(cow->Type->ID, "W20ACALF");
	CCINIClass ini;
	ini.WriteString("W20ACALF", "IsCow", "yes");
	Library::Select(Library::Id::Alpha2);
	Library::Alpha2::Read_Infantry_Type(cow->Type, &ini);
	ScenarioClass::Instance->Random = Randomizer(wanders);
	twin = ScenarioClass::Instance->Random;
	Ready(cow);
	cow->InfantryClass::UpdateIdleAction();
	twin.RandomRanged(0, 0x7FFFFFFE);
	twin.RandomRanged(0, 10);
	twin.RandomRanged(0, 10);
	twin.RandomRanged(0, 7);
	Check("alpha2 IsCow: wanders as the cow", cow->Scatters == 1 && Same(twin, ScenarioClass::Instance->Random));
	Library::Clear();
	std::strcpy(cow->Type->ID, "cow");
}

// The chopped span and the facing's padding words, at a frequency of 0.3.
void TestChopped()
{
	Fresh();
	world->Rules.IdleActionFrequency = 0.3;
	Soldier * const soldier = Trooper(me);
	ScenarioClass::Instance->Random = Randomizer(9u);
	ScenarioClass::Instance->Random.Disabled = true; // every draw its minimum: span draw 0, action 0
	Ready(soldier);
	soldier->InfantryClass::UpdateIdleAction();
	Check("0.3 x 450 chopped, a draw of 0: 134 frames, action 0 does nothing",
		soldier->IdleActionTimer.TimeLeft == 134 && soldier->Anims.empty() && soldier->Scatters == 0
			&& soldier->PrimaryFacing.DesiredFacing.Raw == 0x1234);
	ScenarioClass::Instance->Random.Disabled = false;

	struct {
		int pick;
		unsigned short padding;
		char const * label;
	} const cases[] = {
		{6, 0, "action 6: the padding word zero (a stack word never set)"},
		{8, 0xFFFF, "action 8: the padding word over the longest span (0x...FFFF....)"},
		{9, 0xFFFF, "action 9: the padding word over the shortest span"},
		{10, 0xFFFF, "action 10: the padding word over the shortest span"},
	};
	for (auto const & one : cases) {
		ScenarioClass::Instance->Random = Randomizer(SeedFor(one.pick, false, false));
		Ready(soldier);
		soldier->InfantryClass::UpdateIdleAction();
		Check(one.label, soldier->PrimaryFacing.DesiredFacing.Padding == one.padding
			&& soldier->PrimaryFacing.DesiredFacing.Raw % 0x2000 == 0);
	}
}

} // namespace

int main()
{
	RulesToTheEnd();
	world = new World;
	me = new HouseClass;    // never deleted
	enemy = new HouseClass; // never deleted
	me->ArrayIndex = 0;
	enemy->ArrayIndex = 1;
	me->Type = new HouseTypeClass;    // never deleted
	enemy->Type = new HouseTypeClass; // never deleted
	houses[0] = me;
	houses[1] = enemy;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;

	TestNotTime();
	TestActions();
	TestVoice();
	TestRunning();
	TestChopped();

	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
