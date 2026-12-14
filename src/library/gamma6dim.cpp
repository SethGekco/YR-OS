#include "library/gamma6.h"

#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

// Not game functions: library Gamma 6, Ares 0.7's dimming of deactivated
// voxel vehicles (new/dimming: [AudioVisual] DeactivateDimEMP=,
// DeactivateDimOperator=, DeactivateDimPowered=) and its sparks change
// (migration "From Ares 0.6 and below": only unpowered units spark);
// gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

double DimEMP = 0.8;      // [AudioVisual] DeactivateDimEMP=
double DimOperator = 0.65; // [AudioVisual] DeactivateDimOperator=
double DimPowered = 0.5;  // [AudioVisual] DeactivateDimPowered=

// Off for want of power: a PoweredUnit=yes type without a working
// control centre (gamemd's robot tank), or Gamma 2's PoweredBy= without a
// working listed building.
bool Unpowered(UnitClass const * unit)
{
	if (unit->Type != nullptr && unit->Type->PoweredUnit && unit->Owner != nullptr // +0x410
		&& !unit->Owner->GainedPoweredCenter(unit->Type)) {
		return true;
	}
	return !Gamma2::Powered(unit);
}

} // namespace

void Read_Dim_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		DimEMP = 0.8;
		DimOperator = 0.65;
		DimPowered = 0.5;
	}
	DimEMP = ini->ReadDouble("AudioVisual", "DeactivateDimEMP", DimEMP);
	DimOperator = ini->ReadDouble("AudioVisual", "DeactivateDimOperator", DimOperator);
	DimPowered = ini->ReadDouble("AudioVisual", "DeactivateDimPowered", DimPowered);
}

int Deactivated_Light(UnitClass const * unit, int light)
{
	if (!In_Series() || unit == nullptr) {
		return light / 2;
	}
	double factor = 0.0;
	if (unit->IsUnderEMP()) {
		factor = DimEMP;
	} else if (Gamma1::Needs_Operator(unit) && !Gamma1::Operated(unit)) {
		factor = DimOperator;
	} else if (Unpowered(unit)) {
		factor = DimPowered;
	} else {
		return light / 2; // another reason (a killed driver): gamemd's half
	}
	return static_cast<int>(light * factor);
}

bool No_Sparks(UnitClass const * unit)
{
	return In_Series() && unit != nullptr && !Unpowered(unit);
}

void Reset_Dim()
{
	DimEMP = 0.8;
	DimOperator = 0.65;
	DimPowered = 0.5;
}

} // namespace Gamma6
} // namespace Library
