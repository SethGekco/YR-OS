// VERIFIES 0x6C87F0
// VERIFIES 0x6C8820
// VERIFIES 0x732D00
// VERIFIES 0x6C87F0 (Game::RegisterGameStartTime), 0x6C8820
// (RegisterGameEndTime) and 0x732D00 (IsTypeSelecting). Expected values
// read off the pseudocode; the system timer is read before and after so
// the recorded values can be bounded.
#include "game/gametime.h"
#include "game/typeselecting.h"
#include "runtime/systemtimer.h"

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

} // namespace

int main()
{
	// The start word holds the clock's reading at start-up (the static
	// initializer 0x6C6AD0), at or before now.
	Check("not running at start", !Game::GameRunning && Game::GameStartTime <= SystemTimer::GetTime()
		&& Game::GameDuration == 0);
	unsigned const before = SystemTimer::GetTime();
	Game::RegisterGameStartTime();
	unsigned const after = SystemTimer::GetTime();
	Check("start recorded", Game::GameRunning && Game::GameStartTime >= before && Game::GameStartTime <= after);
	Game::GameDuration = 12345;
	unsigned const beforeEnd = SystemTimer::GetTime();
	Game::RegisterGameEndTime();
	unsigned const afterEnd = SystemTimer::GetTime();
	Check("end recorded", !Game::GameRunning
		&& Game::GameDuration <= afterEnd - Game::GameStartTime
		&& Game::GameDuration >= beforeEnd - Game::GameStartTime);
	// A start time in the future wraps the unsigned difference.
	Game::GameStartTime = SystemTimer::GetTime() + 1000;
	Game::RegisterGameEndTime();
	Check("duration wraps unsigned", Game::GameDuration > 0xFFFF0000u);

	Check("not type selecting", !Game::IsTypeSelecting());
	Game::TypeSelecting = true;
	Check("type selecting", Game::IsTypeSelecting());
	Game::TypeSelecting = false;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
