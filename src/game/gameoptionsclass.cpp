#include "game/gameoptionsclass.h"

#include "movie/movie.h"
#include "text/stricmp.h"

GameOptionsClass GameOptionsClass::Instance;

namespace {

// The place of `name` in a table ended by a null Filename (_stricmp), or
// -1.
int MovieIndex(MovieUnlockableInfo const * table, char const * name)
{
	for (int index = 0; table[index].Filename != nullptr; ++index) {
		if (Game_stricmp(name, table[index].Filename) == 0) { // 0x7C8D20
			return index;
		}
	}
	return -1;
}

} // namespace

// gamemd 0x5FBF80 GameOptionsClass::UnlockMovie(const char *) (?)
void GameOptionsClass::UnlockMovie(char const * name)
{
	int const soviet = MovieIndex(MovieUnlockableInfo::Soviet, name); // 0x832CA0
	if (LastUnlockedSovMovie < soviet) { // +0x4C
		LastUnlockedSovMovie = soviet;
	}
	int const allied = MovieIndex(MovieUnlockableInfo::Allied, name); // 0x832C30
	if (LastUnlockedAllMovie < allied) { // +0x50
		LastUnlockedAllMovie = allied;
	}
}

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
