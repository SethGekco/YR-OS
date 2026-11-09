#include "types/technotypeclass.h"

// gamemd 0x717880 TechnoTypeClass::HasMultipleTurrets() const
bool TechnoTypeClass::HasMultipleTurrets() const
{
	return TurretCount > 0;
}

// gamemd 0x7177C0 TechnoTypeClass::GetWeapon(int index)
WeaponStruct * TechnoTypeClass::GetWeapon(int index)
{
	// Unchecked index, as in the original.
	return &Weapon[index];
}

// gamemd 0x7177E0 TechnoTypeClass::GetEliteWeapon(int index)
WeaponStruct * TechnoTypeClass::GetEliteWeapon(int index)
{
	// Unchecked index, as in the original.
	return &EliteWeapon[index];
}

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "unittype/unittypeclass.h"

// gamemd 0x48DCD0 TechnoTypeClass::GetByTypeAndIndex(AbstractType, int)
TechnoTypeClass * TechnoTypeClass::GetByTypeAndIndex(AbstractType type, int index)
{
	// The arrays' Items are indexed without a bounds check, as in the
	// original (the four DynamicVectorClass globals at 0xA83CE0, 0xA8B218,
	// 0xA83C68 and 0xA8E348).
	switch (type) {
	case AbstractType::Unit:
	case AbstractType::UnitType:
		return UnitTypeClass::Array.Items[index];
	case AbstractType::Aircraft:
	case AbstractType::AircraftType:
		return AircraftTypeClass::Array.Items[index];
	case AbstractType::Building:
	case AbstractType::BuildingType:
		return BuildingTypeClass::Array.Items[index];
	case AbstractType::Infantry:
	case AbstractType::InfantryType:
		return InfantryTypeClass::Array.Items[index];
	default:
		return nullptr;
	}
}

#include "runtime/fpu.h"
#include "runtime/math.h"
#include "tactical/tacticalclass.h"

// gamemd 0x7178C0 TechnoTypeClass::GetParticleSysOffset(CoordStruct*)
void TechnoTypeClass::GetParticleSysOffset(CoordStruct * result) const
{
	if (!DamSmkOffScrnRel) {
		*result = DamageSmokeOffset;
		return;
	}
	Point2D const offset{DamageSmokeOffset.X, DamageSmokeOffset.Y};
	Point2D turned;
	TacticalClass::Instance->ApplyMatrix_Pixel(&turned, &offset);
	int const z = DamageSmokeOffset.Z;
	// The diagonal of a square with side 10 Z, truncated (_ftol); the x87
	// squares the int as a double.
	double const side = static_cast<double>(z * 10);
	double const square = side * side;
	int height = FPU::Ftol(Math::sqrt(square + square));
	if (z >= 0) {
		height = -height;
	}
	result->X = turned.X + z * -10;
	result->Y = turned.Y + z * -10;
	result->Z = height;
}

#include "house/houseclass.h"
#include "runtime/fpu.h"

// gamemd 0x711F00 TechnoTypeClass::GetActualCost(HouseClass *) const
// (from the disassembly; the pseudocode drops the x87 arithmetic)
int TechnoTypeClass::GetActualCost(HouseClass * house) const
{
	if (house == nullptr) {
		return GetCost(); // slot 43
	}
	// Both multipliers are stored to a float (fstp DWORD) before the
	// products, which run in the x87's chop mode.
	float const country = FPU::Chop_To_Float(house->GetCountryCostMultiplier(this));
	float const plant = FPU::Chop_To_Float(house->GetFactoryPlantCostMultiplier(this));
	int const cost = GetCost(); // slot 43
	return FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(cost), plant), country));
}
