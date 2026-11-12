// VERIFIES 0x69B760 (SessionClass::SetSide)
// VERIFIES 0x69B7E0 (SessionClass::SetColor)
// Expected values worked out by hand from the disassembly. The random
// picks are compared with a second generator of the same seed drawing the
// same ranges (the scenario's Randomizer, pinned), skipping by hand the
// colours the lobby players and the computer players hold.
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <set>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestSide(SessionClass & session, ScenarioClass & scenario)
{
	session.SetSide(3, true);
	Check("side: a chosen side, marked -1", session.Side == 3 && session.Side2 == -1 && session.idxSide == 3
		&& session.idxSide2 == -1);
	session.SetSide(-2, false);
	Check("side: random without a draw is 0, marked -2", session.Side == 0 && session.Side2 == -2
		&& session.idxSide == 0 && session.idxSide2 == -2);
	for (unsigned seed : {1u, 77u, 4242u}) {
		scenario.Random = Randomizer(seed);
		Randomizer twin(seed);
		session.SetSide(-2, true);
		int const expected = twin.RandomRanged(0, 9);
		Check("side: random draws 0 to 9 from the scenario's generator", session.Side == expected
			&& session.Side2 == -2 && session.idxSide == expected && session.idxSide2 == -2
			&& scenario.Random.Random() == twin.Random());
	}
}

void TestColor(SessionClass & session, ScenarioClass & scenario)
{
	session.SetColor(5, true);
	Check("colour: a chosen colour, marked -1", session.Color == 5 && session.Color2 == -1
		&& session.PlayerColor == 5 && session.unknown_160 == -1);
	session.SetColor(-2, false);
	Check("colour: random without a draw is 0, marked -2", session.Color == 0 && session.Color2 == -2
		&& session.PlayerColor == 0 && session.unknown_160 == -2);

	// The lobby: colour 1 chosen; colour 4 with InitialColor -2 (still
	// held: only InitialColor -2 with Color -1 counts as random); a random
	// player (-2, holds nothing). The computer players: colour 6 and
	// colour 0 (the slots not in use hold -1 here).
	static NodeNameType nodes[3] = {};
	nodes[0].Color = 1;
	nodes[0].InitialColor = -1;
	nodes[1].Color = 4;
	nodes[1].InitialColor = -2;
	nodes[2].Color = -1;
	nodes[2].InitialColor = -2;
	NodeNameType * items[3] = {&nodes[0], &nodes[1], &nodes[2]};
	NodeNameType ** const savedItems = NodeNameType::Array.Items;
	int const savedCount = NodeNameType::Array.Count;
	NodeNameType::Array.Items = items;
	NodeNameType::Array.Count = 3;
	for (int & slot : session.Config.AISlots.Colors) {
		slot = -1;
	}
	session.Config.AISlots.Colors[2] = 6;
	session.Config.AISlots.Colors[7] = 0;
	std::set<int> const held{1, 4, 6, 0};

	int redrawn = 0;
	for (unsigned seed = 1; seed <= 40; ++seed) {
		scenario.Random = Randomizer(seed);
		Randomizer twin(seed);
		int expected;
		int draws = 0;
		do {
			expected = twin.RandomRanged(0, 7);
			++draws;
		} while (held.count(expected) != 0);
		redrawn += draws > 1 ? 1 : 0;
		session.SetColor(-2, true);
		Check("colour: random draws 0 to 7 until a free one", session.Color == expected && session.Color2 == -2
			&& session.PlayerColor == expected && session.unknown_160 == -2
			&& scenario.Random.Random() == twin.Random());
	}
	Check("colour: some seeds draw a held colour first", redrawn > 0);

	NodeNameType::Array.Items = savedItems;
	NodeNameType::Array.Count = savedCount;
}

} // namespace

int main()
{
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	SessionClass & session = SessionClass::Instance;

	TestSide(session, scenario);
	TestColor(session, scenario);

	ScenarioClass::Instance = savedScenario;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
