// The art-name helpers of the image loaders. Expected values by hand from
// the disassembly at 0x5F96B0 / 0x5F9710 and the theater table's letter
// bytes (0x7E1BCE + 0x70 * n: T, A, U, D, N, L).
#include "library/library.h"
#include "object/imagename.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Becomes(char const * from, int theater, char const * to)
{
	char buffer[32];
	std::strcpy(buffer, from);
	ImageName_SetTheaterLetter(buffer, theater);
	return std::strcmp(buffer, to) == 0;
}

} // namespace

int main()
{
	// VERIFIES 0x5F96B0
	Check("GA in temperate", Becomes("GAPOWR", 0, "GTPOWR"));
	Check("GA in snow", Becomes("GAPOWR", 1, "GAPOWR"));
	Check("NT in snow", Becomes("NTWEAP", 1, "NAWEAP"));
	Check("urban", Becomes("CAOUTP", 2, "CUOUTP"));
	Check("desert", Becomes("YAGRND", 3, "YDGRND"));
	Check("new urban", Becomes("gapowr", 4, "gNpowr"));
	Check("lunar, mixed case", Becomes("nTweap", 5, "nLweap"));
	Check("lower case first, upper second", Becomes("cApile", 0, "cTpile"));
	Check("no theater: unchanged", Becomes("GAPOWR", -1, "GAPOWR"));
	Check("another first letter: unchanged", Becomes("TAPOWR", 0, "TAPOWR"));
	Check("another second letter: unchanged", Becomes("GGPOWR", 0, "GGPOWR"));
	Check("GU is not GA or GT", Becomes("GUPOWR", 3, "GUPOWR"));
	Check("'@' and '[' are not letters", Becomes("@APOWR", 0, "@APOWR") && Becomes("G[POWR", 0, "G[POWR"));
	Check("a theater outside the table changes nothing", Becomes("GAPOWR", 6, "GAPOWR") && Becomes("GAPOWR", -2, "GAPOWR"));
	Check("a one-letter name", Becomes("G", 0, "G"));
	// Library Alpha 1 (RockPatch 1.04b): any first letter; the second
	// letter's test and the theaters stay.
	Library::Select(Library::Id::Alpha1);
	Check("alpha1: RA in temperate", Becomes("RACNST", 0, "RTCNST"));
	Check("alpha1: TA in desert", Becomes("TAPOWR", 3, "TDPOWR"));
	Check("alpha1: GA as before", Becomes("GAPOWR", 2, "GUPOWR"));
	Check("alpha1: another second letter: unchanged", Becomes("RGCNST", 0, "RGCNST"));
	Check("alpha1: no theater: unchanged", Becomes("RACNST", -1, "RACNST"));
	Check("alpha1: a one-letter name", Becomes("R", 0, "R"));
	Library::Clear();
	Check("no library again: RA unchanged", Becomes("RACNST", 0, "RACNST"));

	// VERIFIES 0x5F9710
	char name[16] = "GAPOWR";
	ImageName_SetGenericLetter(name);
	Check("generic letter", std::strcmp(name, "GGPOWR") == 0);
	char two[4] = "x";
	ImageName_SetGenericLetter(two);
	Check("generic letter over the terminator", two[0] == 'x' && two[1] == 'G');

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
