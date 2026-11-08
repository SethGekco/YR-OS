// VERIFIES 0x65B4C0
// VERIFIES 0x65B4D0
// VERIFIES 0x65B4F0
// VERIFIES 0x65B510
// VERIFIES 0x65B4B0
// VERIFIES 0x65B4C0 (RadSiteClass::SetBaseCell), 0x65B4D0 (SetSpread),
// 0x65B4F0 (SetRadLevel), 0x65B510 (GetRadLevel). Expected values worked
// out by hand from the pseudocode.
#include "radsite/radsiteclass.h"
#include "rules/rulesclass.h"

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
	static RulesClass rules;
	rules.RadDurationMultiple = 3;
	RulesClass::Instance = &rules;

	RadSiteClass site{};
	CellStruct cell{12, -7};
	site.SetBaseCell(&cell);
	Check("base cell", site.BaseCell.X == 12 && site.BaseCell.Y == -7);

	site.SetSpread(4);
	Check("spread", site.Spread == 4 && site.SpreadInLeptons == 4 * 256 + 128);
	site.SetSpread(0);
	Check("spread 0 is half a cell", site.SpreadInLeptons == 128);

	site.SetRadLevel(100);
	Check("level and duration", site.RadLevel == 100 && site.RadDuration == 300 && site.RadTimeLeft == 300);
	Check("full level at start", site.GetRadLevel() == 100);
	site.RadTimeLeft = 150;
	Check("half way", site.GetRadLevel() == 50);
	site.RadTimeLeft = 1;
	Check("almost over truncates", site.GetRadLevel() == 0);
	site.RadTimeLeft = 299;
	Check("299 * 100 / 300", site.GetRadLevel() == 99);
	site.RadDuration = 0;
	Check("no duration", site.GetRadLevel() == 0);
	site.RadDuration = -5;
	Check("negative duration", site.GetRadLevel() == 0);

	rules.RadDurationMultiple = 0;
	site.SetRadLevel(50);
	Check("zero multiple", site.RadDuration == 0 && site.RadTimeLeft == 0 && site.GetRadLevel() == 0);

	site.SetSpread(6);
	Check("GetSpread", site.GetSpread() == 6);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
