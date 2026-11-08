#include "radsite/radsiteclass.h"

#include "rules/rulesclass.h"

// gamemd 0x65B4C0 RadSiteClass::SetBaseCell(CellStruct const * cell)
void RadSiteClass::SetBaseCell(CellStruct const * cell)
{
	BaseCell = *cell;
}

// gamemd 0x65B4D0 RadSiteClass::SetSpread(int spread)
void RadSiteClass::SetSpread(int spread)
{
	Spread = spread;
	SpreadInLeptons = spread * 256 + 128;
}

// gamemd 0x65B4F0 RadSiteClass::SetRadLevel(int level)
void RadSiteClass::SetRadLevel(int level)
{
	RadLevel = level;
	int duration = RulesClass::Instance->RadDurationMultiple * level;
	RadDuration = duration;
	RadTimeLeft = duration;
}

// gamemd 0x65B510 RadSiteClass::GetRadLevel() const
int RadSiteClass::GetRadLevel() const
{
	if (RadDuration < 1) {
		return 0;
	}
	// The product can overflow for large levels and durations; kept as the
	// original's 32-bit arithmetic.
	return (RadTimeLeft * RadLevel) / RadDuration;
}

// gamemd 0x65B4B0 RadSiteClass::GetSpread()
int RadSiteClass::GetSpread() const
{
	return Spread;
}
