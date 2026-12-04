// Two movie queries no caller reaches (wave 25b, middle range,
// movie/movie.h): whether the radar's movie list holds one (0x5BF520) and
// whether a VQA plays (0x5C00B0). Expected values by hand from the
// disassembly (the count tested signed above 0; the pointer against 0).
// VERIFIES 0x5BF520
// VERIFIES 0x5C00B0
#include "movie/movie.h"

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
	DynamicVectorClass<MovieHandle *> & movies = Game::InGameMovies;
	int const count = movies.Count;
	movies.Count = 0;
	Check("no movies", !Game::HasInGameMovies());
	movies.Count = 2;
	Check("two movies", Game::HasInGameMovies());
	movies.Count = -1;
	Check("a negative count is none", !Game::HasInGameMovies());
	movies.Count = count;

	void * const vqa = Game::CurrentVQA;
	int player = 0;
	Game::CurrentVQA = nullptr;
	Check("no VQA", !Game::IsVQAPlaying());
	Game::CurrentVQA = &player;
	Check("a VQA", Game::IsVQAPlaying());
	Game::CurrentVQA = vqa;

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
