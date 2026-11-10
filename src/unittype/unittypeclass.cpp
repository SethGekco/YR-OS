#include "unittype/unittypeclass.h"

DynamicVectorClass<UnitTypeClass *> UnitTypeClass::Array;

#include "game/initialvalues.h"
#include "rules/rulesclass.h"

// gamemd 0x747590 UnitTypeClass::vt_entry_78(CoordStruct *) const
CoordStruct * UnitTypeClass::vt_entry_78(CoordStruct * result) const
{
	// MaxDimension minus a quarter of it, the quarter rounded toward zero
	// (the sign-biased sar of a signed division by 4), capped at 60.
	int size = MaxDimension;
	size -= size / 4;
	if (size > 59) {
		size = 60;
	}
	*result = CoordStruct{size, size, size};
	return result;
}

// gamemd 0x7475D0 UnitTypeClass::Dimension2(CoordStruct *) const
CoordStruct * UnitTypeClass::Dimension2(CoordStruct * result) const
{
	*result = CoordStruct{0x100, 0x100, InitialValues::g_b1d138 * 2};
	return result;
}

// gamemd 0x747F20 UnitTypeClass::GetRepairStep() const
int UnitTypeClass::GetRepairStep() const
{
	return RulesClass::Instance->RepairStep;
}
