#include "techno/veterancystruct.h"

// gamemd 0x74FF30 VeterancyStruct::VeterancyStruct()
VeterancyStruct::VeterancyStruct()
	: Veterancy(0.0f)
{
}

// gamemd 0x74FF90 VeterancyStruct::IsVeteran() const
bool VeterancyStruct::IsVeteran() const
{
	// Compared against double constants in the original; the same as a float
	// compare since 1.0 and 2.0 are exact.
	return 1.0 <= Veterancy && Veterancy < 2.0;
}

// gamemd 0x750010 VeterancyStruct::IsElite() const
bool VeterancyStruct::IsElite() const
{
	return 2.0 <= Veterancy;
}

// gamemd 0x750090 VeterancyStruct::SetVeteran(bool yes)
void VeterancyStruct::SetVeteran(bool yes)
{
	Veterancy = yes ? 1.0f : 0.0f;
}

// gamemd 0x7500B0 VeterancyStruct::SetElite(bool yes)
void VeterancyStruct::SetElite(bool yes)
{
	Veterancy = yes ? 2.0f : 0.0f;
}

#include "rules/rulesclass.h"
#include "runtime/fpu.h"

// gamemd 0x74FF50 VeterancyStruct::Add(int, int)
void VeterancyStruct::Add(int ownerCost, int victimCost)
{
	RulesClass const & rules = *RulesClass::Instance;
	// fild victim; fild owner; fmul ratio; fdivp; fadd Veterancy; the sum
	// is stored as a float, and the unrounded sum is what the cap is
	// compared with.
	double const sum = FPU::Chop_Add(
		FPU::Chop_Divide(victimCost, FPU::Chop_Multiply(ownerCost, rules.VeteranRatio)), Veterancy);
	Veterancy = FPU::Chop_To_Float(sum);
	// The cap replaces the sum unless it is above it (an unordered compare
	// takes the cap too).
	if (!(rules.VeteranCap > sum)) {
		Veterancy = FPU::Chop_To_Float(rules.VeteranCap);
	}
}

// gamemd 0x750030 VeterancyStruct::GetRemainingLevel() const
int VeterancyStruct::GetRemainingLevel() const
{
	if (2.0 <= Veterancy) {
		return 0;
	}
	return Veterancy < 1.0 ? 2 : 1;
}

// gamemd 0x74FFF0 VeterancyStruct::IsNegative() const
bool VeterancyStruct::IsNegative() const
{
	return Veterancy < 0.0;
}

// gamemd 0x74FFC0 VeterancyStruct::IsRookie() const
bool VeterancyStruct::IsRookie() const
{
	return 0.0 <= Veterancy && Veterancy < 1.0;
}

// gamemd 0x750080 VeterancyStruct::Reset()
void VeterancyStruct::Reset()
{
	Veterancy = 0.0f;
}

// gamemd 0x750060 VeterancyStruct::SetRookie(bool)
void VeterancyStruct::SetRookie(bool notReally)
{
	Veterancy = notReally ? -0.25f : 0.0f;
}

// gamemd 0x7500D0 VeterancyStruct::GetPercent() const (?)
int VeterancyStruct::GetPercent() const
{
	// fld Veterancy; fmul 100.0f (0x7F6890); _ftol.
	return FPU::Ftol(FPU::Chop_Multiply(Veterancy, 100.0));
}

// gamemd 0x7500E0 VeterancyStruct::SetPercent(int) (?)
void VeterancyStruct::SetPercent(int percent)
{
	// fild percent; fmul 0.01 (the double at 0x7E3808); stored as a float.
	Veterancy = FPU::Chop_To_Float(FPU::Chop_Multiply(percent, 0.01));
}
