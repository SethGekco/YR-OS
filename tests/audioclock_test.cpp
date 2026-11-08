// VERIFIES 0x4093B0 (Game::AudioGetTime): the installed clock's answer, 0
// without one. Expected values worked out by hand from the pseudocode.
#include "game/game.h"

#include "game/globals.h"

#include <cstdio>

namespace {

unsigned long long Clock()
{
	return 0x1234567890ULL;
}

} // namespace

int main()
{
	Game::AudioGetTimeCallback = nullptr;
	int failures = 0;
	if (Game::AudioGetTime() != 0) {
		std::printf("FAIL no clock installed\n");
		++failures;
	}
	Game::AudioGetTimeCallback = &Clock;
	if (Game::AudioGetTime() != 0x1234567890ULL) {
		std::printf("FAIL the installed clock's 64-bit answer\n");
		++failures;
	}
	Game::AudioGetTimeCallback = nullptr;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
