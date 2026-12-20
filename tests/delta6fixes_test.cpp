// Library Delta 6 (Phobos 0.5): the small fixes' questions in
// delta6fixes.cpp that need no world (No_Threat is checked in
// technothreat_test).
#include "library/delta6.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"
#include "runtime/fpu.h"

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

// gamemd's share: the health's share of the old Strength (the x87's
// chopped divide, GetHealthPercentage) times the new, chopped, truncated.
int Gamemd(int health, int from, int to)
{
	double const ratio = FPU::Chop_Divide(static_cast<double>(health), static_cast<double>(from));
	return FPU::Ftol(FPU::Chop_Multiply(ratio, static_cast<double>(to)));
}

void TestShareHealth()
{
	// 333 of 1,000 is 0.333 chopped down, times 1,000 is 332.99...,
	// truncated 332.
	int const lost = Gamemd(333, 1000, 1000);
	Check("share: gamemd loses a point (the double sum)", lost == 332);
	Check("share, delta5: gamemd's", Library::Delta6::Share_Health(333, 1000, 1000, lost) == 332);
	Library::Select(Library::Id::Delta6);
	Check("share, delta6: the same Strength keeps the health", Library::Delta6::Share_Health(333, 1000, 1000, lost) == 333);
	Check("share, delta6: a bigger Strength", Library::Delta6::Share_Health(333, 1000, 3000, 0) == 999);
	Check("share, delta6: a smaller Strength, truncated", Library::Delta6::Share_Health(333, 1000, 500, 0) == 166);
	Check("share, delta6: at least 1", Library::Delta6::Share_Health(1, 1000, 10, 0) == 1);
	Check("share, delta6: full health", Library::Delta6::Share_Health(1000, 1000, 2500, 0) == 2500);
	Check("share, delta6: no Strength, gamemd's", Library::Delta6::Share_Health(5, 0, 100, 77) == 77);
	Check("share, delta6: big numbers do not overflow",
		Library::Delta6::Share_Health(2000000, 2000000, 2000000, 0) == 2000000);
	Library::Clear();
}

// ProneSpeed= and DamagedSpeed=: the multipliers read from the rules and
// the types (Prone_Speed is asked in Delta 6 only, by its caller).
void TestSpeed()
{
	InfantryTypeClass & crawler = *new InfantryTypeClass("D6SPCRAWL"); // kept
	InfantryTypeClass & walker = *new InfantryTypeClass("D6SPWALK");   // kept
	InfantryTypeClass & own = *new InfantryTypeClass("D6SPOWN");       // kept
	UnitTypeClass & tank = *new UnitTypeClass("D6SPTANK");             // kept
	UnitTypeClass & fast = *new UnitTypeClass("D6SPFAST");             // kept
	crawler.Crawls = true;
	walker.Crawls = false;
	own.Crawls = true;
	CCINIClass ini;
	ini.WriteString("D6SPOWN", "ProneSpeed", "0.5");
	ini.WriteString("D6SPCRAWL", "ProneSpeed", "");
	ini.WriteString("D6SPTANK", "DamagedSpeed", "0.5");
	ini.WriteString("D6SPFAST", "DamagedSpeed", "1.5");

	Check("damaged, delta5: gamemd's", Library::Delta6::Damaged_Speed(&tank, 0.75) == 0.75);
	Library::Select(Library::Id::Delta6);
	Check("prone: Crawls, 0.67, cut", Library::Delta6::Prone_Speed(&crawler, 10) == 6);
	Check("prone: not Crawls, 1.5", Library::Delta6::Prone_Speed(&walker, 10) == 15);
	Check("damaged: 0.75", Library::Delta6::Damaged_Speed(&tank, 0.75) == 0.75);
	Library::Delta6::Read_Speed_Techno(&crawler, &ini);
	Library::Delta6::Read_Speed_Techno(&own, &ini);
	Library::Delta6::Read_Speed_Techno(&tank, &ini);
	Library::Delta6::Read_Speed_Techno(&fast, &ini);
	Check("prone: its own", Library::Delta6::Prone_Speed(&own, 10) == 5);
	Check("prone: empty is not given", Library::Delta6::Prone_Speed(&crawler, 10) == 6);
	Check("damaged: its own", Library::Delta6::Damaged_Speed(&tank, 0.75) == 0.5);
	Check("damaged: no more than 1", Library::Delta6::Damaged_Speed(&fast, 0.75) == 1.0);
	ini.WriteString("General", "ProneSpeed.Crawls", "0.25");
	ini.WriteString("General", "ProneSpeed.NoCrawls", "2");
	ini.WriteString("General", "DamagedSpeed", "0.625");
	Library::Delta6::Read_Speed_Rules(&ini);
	Check("prone: the rules' Crawls", Library::Delta6::Prone_Speed(&crawler, 10) == 2);
	Check("prone: the rules' NoCrawls", Library::Delta6::Prone_Speed(&walker, 10) == 20);
	Check("prone: its own over the rules'", Library::Delta6::Prone_Speed(&own, 10) == 5);
	Check("damaged: the rules'", Library::Delta6::Damaged_Speed(&walker, 0.75) == 0.625);
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	Check("cleared: the defaults again", Library::Delta6::Prone_Speed(&own, 10) == 6
		&& Library::Delta6::Damaged_Speed(&tank, 0.75) == 0.75);
	Library::Clear();
}

} // namespace

int main()
{
	TestShareHealth();
	TestSpeed();
	return failures == 0 ? 0 : 1;
}
