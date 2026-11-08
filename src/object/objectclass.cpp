#include "object/objectclass.h"

#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "types/objecttypeclass.h"

// gamemd 0x5F5C60 ObjectClass::GetHealthPercentage() const (?)
double ObjectClass::GetHealthPercentage() const
{
	// Health is read before the type is fetched through the vtable. A
	// Strength of zero gives the x87's infinity (or NaN for no health).
	int const health = Health;
	return FPU::Chop_Divide(static_cast<double>(health), static_cast<double>(GetType()->Strength));
}

// gamemd 0x5F5C80 ObjectClass::SetHealthPercentage(double)
void ObjectClass::SetHealthPercentage(double percentage)
{
	// The x87 compare against the zero at 0x7E2800: below, equal or
	// unordered all empty the object.
	if (!(percentage > 0.0)) {
		Health = 0;
		return;
	}
	Health = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(GetType()->Strength), percentage));
	if (Health == 0) {
		Health = 1;
	}
}

// gamemd 0x5F5CD0 ObjectClass::IsRedHP() const
bool ObjectClass::IsRedHP() const
{
	return GetHealthPercentage() <= RulesClass::Instance->ConditionRed && 0 < Health;
}

// gamemd 0x5F5D20 ObjectClass::IsYellowHP() const
bool ObjectClass::IsYellowHP() const
{
	// The quotient is computed afresh for each compare in the original.
	if (RulesClass::Instance->ConditionRed < GetHealthPercentage()) {
		if (GetHealthPercentage() <= RulesClass::Instance->ConditionYellow) {
			return true;
		}
	}
	return false;
}

// gamemd 0x5F5D90 ObjectClass::IsGreenHP() const
bool ObjectClass::IsGreenHP() const
{
	return RulesClass::Instance->ConditionYellow < GetHealthPercentage();
}

// gamemd 0x5F5DD0 ObjectClass::GetHealthStatus() const
HealthState ObjectClass::GetHealthStatus() const
{
	RulesClass const & rules = *RulesClass::Instance;
	if (GetHealthPercentage() <= rules.ConditionRed && 0 < Health) {
		return HealthState::Red;
	}
	// Each compare recomputes the quotient, as in the original; a NaN
	// quotient (no health, no strength) falls through to green.
	if (rules.ConditionRed < GetHealthPercentage() && GetHealthPercentage() <= rules.ConditionYellow) {
		return HealthState::Yellow;
	}
	return HealthState::Green;
}
