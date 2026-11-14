// Three small SessionClass questions (wave 13b, upper range). Expected
// values by hand from the pseudocode: 0x69B700 idxSide unless its mark
// idxSide2 is -2; 0x69B720 PlayerColor unless its mark unknown_160 is -2;
// 0x69AE70 whether ScenarioFilename (+0x6A8) is "RandMap.Sed", case
// ignored.
// VERIFIES 0x69B700
// VERIFIES 0x69B720
// VERIFIES 0x69AE70
#include "session/sessionclass.h"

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

} // namespace

int main()
{
	SessionClass & session = SessionClass::Instance;
	session.idxSide = 3;
	session.idxSide2 = -1;
	Check("side: chosen", session.GetChosenSide() == 3);
	session.idxSide2 = -2;
	Check("side: random", session.GetChosenSide() == -2);
	session.idxSide2 = 7;
	Check("side: any other mark", session.GetChosenSide() == 3);

	session.PlayerColor = 5;
	session.unknown_160 = -1;
	Check("colour: chosen", session.GetChosenColor() == 5);
	session.unknown_160 = -2;
	Check("colour: random", session.GetChosenColor() == -2);
	session.unknown_160 = 0;
	Check("colour: any other mark", session.GetChosenColor() == 5);

	Check("map: empty name", !session.IsRandomMap());
	std::strcpy(session.ScenarioFilename, "RandMap.Sed");
	Check("map: RandMap.Sed", session.IsRandomMap());
	std::strcpy(session.ScenarioFilename, "RANDMAP.SED");
	Check("map: another case", session.IsRandomMap());
	std::strcpy(session.ScenarioFilename, "RandMap.Sed2");
	Check("map: a longer name", !session.IsRandomMap());
	std::strcpy(session.ScenarioFilename, "XMP01T4.MAP");
	Check("map: a map", !session.IsRandomMap());
	session.ScenarioFilename[0] = '\0';

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
