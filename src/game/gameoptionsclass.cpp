#include "game/gameoptionsclass.h"

GameOptionsClass GameOptionsClass::Instance;

// gamemd 0x5FB2E0 GameOptionsClass::GetAnimSpeed(int)
int GameOptionsClass::GetAnimSpeed(int rate) const
{
	// The table at 0x832D0C: one row per rate 1 to 4, one column per game
	// speed 0 to 7 (the executable indexes from 0x832CEC with rate * 8).
	static int const Table[4][8] = {
		{2, 2, 1, 1, 1, 1, 1, 1},
		{3, 3, 3, 2, 2, 2, 1, 1},
		{5, 4, 4, 3, 3, 2, 2, 1},
		{7, 6, 5, 4, 4, 4, 3, 2},
	};
	if (rate == 0) {
		return 0;
	}
	if (rate < 5) {
		// Deliberate change: a negative rate or a game speed outside 0 to
		// 7 reads other data around the table in the original; here it
		// answers 0.
		if (rate < 0 || GameSpeed < 0 || GameSpeed > 7) {
			return 0;
		}
		return Table[rate - 1][GameSpeed];
	}
	// Signed division; a game speed of -1 divides by zero in the original
	// as well.
	return (rate << 3) / (GameSpeed + 1);
}
