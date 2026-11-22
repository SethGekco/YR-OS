// The BinkMovieHandle destructor's body (0x5C0600; wave 22a foundation):
// the player at +0x10 deleted when there is one (BinkPlayer's destructor
// closes its Bink movie), nothing otherwise. Expected values by hand from
// the pseudocode.
// VERIFIES 0x5C0600
#include "movie/binkmoviehandle.h"
#include "movie/binkplayer.h"
#include "platform/bink.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::vector<Platform::BinkMovie *> Closed;

void RecordClose(Platform::BinkMovie * movie)
{
	Closed.push_back(movie);
}

} // namespace

int main()
{
	Platform::BinkCloseHandler = RecordClose;

	// No player: nothing deleted, nothing closed.
	{
		BinkMovieHandle handle(nullptr);
		Check("no player: no size", handle.Width == 0 && handle.Height == 0);
	}
	Check("no player: nothing closed", Closed.empty());

	// A player whose file did not open, given a movie by hand: the
	// destructor deletes it, and the player's destructor closes the movie.
	static Platform::BinkMovie movie{};
	BinkPlayer * const player = new BinkPlayer("W22ANONE.BIK");
	player->Movie = nullptr;
	{
		BinkMovieHandle handle(player);
		player->Movie = &movie;
		Check("player kept", handle.Player == player);
	}
	Check("player deleted: its movie closed", Closed.size() == 1 && Closed[0] == &movie);

	Platform::BinkCloseHandler = nullptr;
	if (failures == 0) {
		std::printf("w22a binkhandle: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
