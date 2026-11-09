#include "radsite/radsiteclass.h"

#include "types/technotypeclass.h"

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

#include "game/globals.h"

DynamicVectorClass<RadSiteClass *> RadSiteClass::Array;

// gamemd 0x65B1E0 RadSiteClass::RadSiteClass()
RadSiteClass::RadSiteClass()
	: AbstractClass()
{
	LightSource = nullptr;
	RadLevelTimer.StartTime = Unsorted::CurrentFrame;
	RadLevelTimer.TimeLeft = 0;
	RadLightTimer.TimeLeft = 0;
	RadLightTimer.StartTime = Unsorted::CurrentFrame;
	BaseCell = CellStruct{0, 0};
	Spread = 0;
	SpreadInLeptons = 0;
	RadLevel = 0;
	LevelSteps = 0;
	Intensity = 0;
	// Tint (+0x58..+0x63) is not written.
	IntensitySteps = 0;
	IntensityDecrement = 0;
	RadDuration = 0;
	RadTimeLeft = 0;
	// The original stores the four vtable pointers and appends to Array
	// with DynamicVectorClass::AddItem inlined.
	Array.AddItem(this);
}

// gamemd 0x65B470 RadSiteClass::GetClassID(ClassID *) const
long RadSiteClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x4104D740, 0x11D3D507, 0xA000388C, 0x44BE33C9.
	*id = ClassID{0x4104D740, 0xD507, 0x11D3, {0x8C, 0x38, 0x00, 0xA0, 0xC9, 0x33, 0xBE, 0x44}};
	return 0;
}

// gamemd 0x65B3B0 RadSiteClass::ComputeCRC(CRCEngine &) const
void RadSiteClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
}
