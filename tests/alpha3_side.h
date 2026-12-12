#pragma once

// Library Alpha 3's fourth side (src/library/alpha3.h) for the tests of
// the functions that ask it: the library chosen and the rules' fourth-side
// keys read, as RulesClass::Read_General's library step reads them. A null
// value leaves its key out.

#include "ini/cciniclass.h"
#include "library/alpha3.h"
#include "library/library.h"

namespace Alpha3Side {

inline void Choose(char const * crew, char const * divisor, char const * counts, char const * defenses)
{
	Library::Clear();
	Library::Select(Library::Id::Alpha3);
	CCINIClass ini;
	if (crew != nullptr) {
		ini.WriteString("General", "FourthCrew", crew);
	}
	if (divisor != nullptr) {
		ini.WriteString("General", "FourthSurvivorDivisor", divisor);
	}
	if (counts != nullptr) {
		ini.WriteString("General", "FourthBaseDefenseCounts", counts);
	}
	if (defenses != nullptr) {
		ini.WriteString("AI", "FourthBaseDefenses", defenses);
	}
	Library::Read_General(&ini);
}

} // namespace Alpha3Side
