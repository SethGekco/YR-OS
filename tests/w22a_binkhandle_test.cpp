// The BinkMovieHandle destructor's body (0x5C0600; wave 22a foundation):
// the player at +0x10 deleted when there is one (BinkPlayer's destructor
// closes its Bink movie), nothing otherwise. Expected values by hand from
// the pseudocode.
// VERIFIES 0x5C0600
#include "movie/binkmoviehandle.h"
#include "movie/binkplayer.h"
#include "platform/bink.h"
#include "runtime/fixes.h"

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

	// No player: the executable reads its movie through null; with the
	// fix nothing deleted, nothing closed.
	if constexpr (Fixes::Enabled) {
		{
			BinkMovieHandle handle(nullptr);
			Check("no player: no size (fix)", handle.Width == 0 && handle.Height == 0);
		}
		Check("no player: nothing closed (fix)", Closed.empty());
	}

	// A player whose file did not open, given a movie by hand: the size
	// is the movie's, the destructor deletes the player, and the player's
	// destructor closes the movie.
	static Platform::BinkMovie movie{};
	movie.Width = 640;
	movie.Height = 400;
	BinkPlayer * const player = new BinkPlayer("W22ANONE.BIK");
	player->Movie = &movie;
	{
		BinkMovieHandle handle(player);
		Check("player kept, the movie's size", handle.Player == player && handle.Width == 640 && handle.Height == 400);
	}
	Check("player deleted: its movie closed", Closed.size() == 1 && Closed[0] == &movie);

	Platform::BinkCloseHandler = nullptr;
	if (failures == 0) {
		std::printf("w22a binkhandle: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
