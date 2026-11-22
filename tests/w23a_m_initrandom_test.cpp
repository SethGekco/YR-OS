// VERIFIES 0x52FC20
//
// Game::InitRandom (0x52FC20): a loaded game, a recording being played
// back or a key-state mode reseed both generators from the stored seed; a
// new campaign or skirmish game first stirs the time into CryptRandom and
// takes FixedSeed or the tick count as the seed. Expected values by hand
// from the pseudocode: the straw's seed bytes are worked out bit by bit
// from the stand-in time below (see the comments at the checks); the
// generators are compared with Randomizer(seed) (0x65C6D0, its own test).
#include "game/game.h"
#include "game/globals.h"
#include "platform/datetime.h"
#include "runtime/randomizer.h"
#include "runtime/randomstraw.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "ui/dialogshims.h"
#include "ui/inputmanagerclass.h"
#include "wol/options.h"

#include <cstdio>
#include <cstring>
#include <memory>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int TimeCalls = 0;
int TickCalls = 0;
unsigned TickAnswer = 0;

void Time(Platform::SystemTime * time)
{
	++TimeCalls;
	time->Year = 2026;        // even: bit clear
	time->Month = 11;         // odd: bit set
	time->DayOfWeek = 6;      // even
	time->Day = 21;           // odd
	time->Hour = 13;          // odd
	time->Minute = 30;        // 11110
	time->Second = 45;        // 101101
	time->Milliseconds = 0x2A5; // low byte 0xA5
}

unsigned Tick()
{
	++TickCalls;
	return TickAnswer;
}

bool Same(Randomizer const & got, unsigned seed)
{
	Randomizer const expected(seed);
	return got.Disabled == expected.Disabled && got.Next1 == expected.Next1 && got.Next2 == expected.Next2
		&& std::memcmp(got.Table, expected.Table, sizeof(got.Table)) == 0;
}

void Clear_Straw()
{
	RandomStraw & straw = RandomStraw::CryptRandom;
	straw.SeedBits = 0;
	straw.Current = 0;
	for (HashRandom & random : straw.Random) {
		random.Seed = 0;
		random.Index = 0;
	}
}

// Both generators spoiled so that a reseed shows.
void Spoil(ScenarioClass & scenario)
{
	scenario.Random = Randomizer(999u);
	scenario.Random.Disabled = true;
	Randomizer::Global = Randomizer(998u);
	Randomizer::Global.Disabled = true;
}

void Setup(ScenarioClass & scenario, int mode, int loadGame, unsigned recording, int keyMode, unsigned fixed)
{
	SessionClass::Instance.GameMode = mode;
	SessionClass::Instance.LoadGame = loadGame;
	Unsorted::RecordingFlag = recording;
	KeyStateMode = keyMode;
	Game::FixedSeed = fixed;
	Unsorted::Seed = 0x55;
	TimeCalls = 0;
	TickCalls = 0;
	Clear_Straw();
	Spoil(scenario);
}

// Only the stored seed: no clock, no straw, Seed unchanged.
void Expect_Reseed_Only(ScenarioClass & scenario, char const * what)
{
	Game::InitRandom();
	char label[128];
	std::snprintf(label, sizeof(label), "%s: no clock", what);
	Check(label, TimeCalls == 0 && TickCalls == 0);
	std::snprintf(label, sizeof(label), "%s: seed kept", what);
	Check(label, Unsorted::Seed == 0x55);
	std::snprintf(label, sizeof(label), "%s: straw untouched", what);
	Check(label, RandomStraw::CryptRandom.SeedBits == 0 && RandomStraw::CryptRandom.Current == 0);
	std::snprintf(label, sizeof(label), "%s: scenario generator", what);
	Check(label, Same(scenario.Random, 0x55));
	std::snprintf(label, sizeof(label), "%s: global generator", what);
	Check(label, Same(Randomizer::Global, 0x55));
}

} // namespace

int main()
{
	auto scenario = std::make_unique<ScenarioClass>();
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = scenario.get();
	int const savedMode = SessionClass::Instance.GameMode;
	int const savedLoad = SessionClass::Instance.LoadGame;
	unsigned const savedRecording = Unsorted::RecordingFlag;
	int const savedKey = KeyStateMode;
	int const savedSeed = Unsorted::Seed;
	Platform::SystemTimeHandler = Time;
	Platform::TickCountHandler = Tick;

	// A loaded game (0xA8B8B8), a recording flag 2, a key-state mode: the
	// stored seed, whatever the game mode.
	Setup(*scenario, 0, 1, 0, 0, 0);
	Expect_Reseed_Only(*scenario, "loaded game");
	Setup(*scenario, 5, 0, 2, 0, 0);
	Expect_Reseed_Only(*scenario, "recording flag 2");
	Setup(*scenario, 0, 0, 0, 2, 0);
	Expect_Reseed_Only(*scenario, "key-state mode");
	// A new LAN or Internet game: the stored seed too (no clock).
	Setup(*scenario, static_cast<int>(GameMode::LAN), 0, 0, 0, 0);
	Expect_Reseed_Only(*scenario, "LAN");
	Setup(*scenario, static_cast<int>(GameMode::Internet), 0, 1, 0, 0);
	Expect_Reseed_Only(*scenario, "Internet, recording flag 1");

	// A new campaign game without FixedSeed: the clock into the straw,
	// four straw bytes, then the tick count as the seed.
	Setup(*scenario, static_cast<int>(GameMode::Campaign), 0, 1, 0, 0);
	TickAnswer = 0x12345678u;
	Game::InitRandom();
	Check("campaign: clock and tick asked once", TimeCalls == 1 && TickCalls == 1);
	Check("campaign: seed is the tick count", Unsorted::Seed == 0x12345678);
	Check("campaign: scenario generator", Same(scenario->Random, 0x12345678u));
	Check("campaign: global generator", Same(Randomizer::Global, 0x12345678u));
	// 8 bits of the milliseconds' low byte, 5 of the seconds, 5 of the
	// minutes, then hour, day, day of week, month, year: 23 bits.
	Check("campaign: 23 seed bits", RandomStraw::CryptRandom.SeedBits == 23);
	unsigned char const * const bytes = reinterpret_cast<unsigned char const *>(RandomStraw::CryptRandom.Random);
	// Byte 0: 0xA5 as is. Byte 1: seconds 45, 22, 11, 5, 2 give bits
	// 1,0,1,1,0 (0x0D); minutes 30, 15, 7 give bits 5..7 = 0,1,1 (0xC0).
	// Byte 2: minutes 3, 1 give 1,1; hour 13: 1; day 21: 1; day of week 6:
	// 0; month 11: 1; year 2026: 0 -> 0b0101111 = 0x2F. Then the four
	// straw bytes (one number each of generators 0 to 3) advanced their
	// counters.
	Check("campaign: straw byte 0", bytes[0] == 0xA5);
	Check("campaign: straw byte 1", bytes[1] == 0xCD);
	Check("campaign: straw byte 2", bytes[2] == 0x2F);
	Check("campaign: straw bytes 3..7 untouched", bytes[3] == 0 && RandomStraw::CryptRandom.Random[0].Index == 1);
	Check("campaign: four straw numbers", RandomStraw::CryptRandom.Current == 4
		&& RandomStraw::CryptRandom.Random[3].Index == 1 && RandomStraw::CryptRandom.Random[4].Index == 0);

	// A new skirmish game with FixedSeed (0xA8ED98): the clock still goes
	// into the straw, no straw bytes are taken and no tick count is asked.
	Setup(*scenario, static_cast<int>(GameMode::Skirmish), 0, 0, 0, 0x777u);
	Game::InitRandom();
	Check("fixed: clock once, no tick", TimeCalls == 1 && TickCalls == 0);
	Check("fixed: seed is FixedSeed", Unsorted::Seed == 0x777);
	Check("fixed: 23 seed bits, no straw numbers", RandomStraw::CryptRandom.SeedBits == 23
		&& RandomStraw::CryptRandom.Current == 0 && RandomStraw::CryptRandom.Random[0].Index == 0);
	Check("fixed: scenario generator", Same(scenario->Random, 0x777u));
	Check("fixed: global generator", Same(Randomizer::Global, 0x777u));

	// FixedSeed only matters on the clock path: a LAN game keeps Seed.
	Setup(*scenario, static_cast<int>(GameMode::LAN), 0, 0, 0, 0x777u);
	Expect_Reseed_Only(*scenario, "LAN with FixedSeed");

	Platform::SystemTimeHandler = nullptr;
	Platform::TickCountHandler = nullptr;
	Game::FixedSeed = 0;
	Clear_Straw();
	SessionClass::Instance.GameMode = savedMode;
	SessionClass::Instance.LoadGame = savedLoad;
	Unsorted::RecordingFlag = savedRecording;
	KeyStateMode = savedKey;
	Unsorted::Seed = savedSeed;
	ScenarioClass::Instance = savedScenario;

	if (failures == 0) {
		std::printf("w23a_m_initrandom: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
