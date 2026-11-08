// VERIFIES 0x5F5C60 (ObjectClass::GetHealthPercentage), VERIFIES 0x5F5C80
// (SetHealthPercentage), VERIFIES 0x5F5CD0 (IsRedHP), VERIFIES 0x5F5D20
// (IsYellowHP), VERIFIES 0x5F5D90 (IsGreenHP) and VERIFIES 0x5F5DD0
// (GetHealthStatus). Expected values worked out by hand from the
// pseudocode with a Strength of 200 and thresholds of a quarter and a
// half, which divide exactly.
#include "object/objectclass.h"

#include "buildingtype/buildingtypeclass.h"
#include "rules/rulesclass.h"

#include <cmath>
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

// ObjectClass is abstract; an object that names its type.
class Thing : public ObjectClass
{
public:
	explicit Thing(ObjectTypeClass * type) : Type(type) {}
	AbstractType WhatAmI() const override { return AbstractType::Building; }
	HouseClass * GetOwningHouse() const override { return nullptr; }
	ObjectTypeClass * GetType() const override { return Type; }
	ObjectTypeClass * Type;
};

} // namespace

int main()
{
	static RulesClass rules;
	rules.ConditionRed = 0.25;
	rules.ConditionYellow = 0.5;
	RulesClass::Instance = &rules;

	BuildingTypeClass type;
	type.Strength = 200;
	Thing thing(&type);

	thing.Health = 50;
	Check("percentage", thing.GetHealthPercentage() == 0.25);
	Check("red at the red line", thing.IsRedHP() && !thing.IsYellowHP() && !thing.IsGreenHP());
	Check("status red", thing.GetHealthStatus() == HealthState::Red);

	thing.Health = 51;
	Check("yellow just above red", !thing.IsRedHP() && thing.IsYellowHP() && !thing.IsGreenHP());
	Check("status yellow", thing.GetHealthStatus() == HealthState::Yellow);

	thing.Health = 100;
	Check("yellow at the yellow line", thing.IsYellowHP() && !thing.IsGreenHP());
	Check("status yellow at the line", thing.GetHealthStatus() == HealthState::Yellow);

	thing.Health = 101;
	Check("green above yellow", !thing.IsRedHP() && !thing.IsYellowHP() && thing.IsGreenHP());
	Check("status green", thing.GetHealthStatus() == HealthState::Green);

	thing.Health = 200;
	Check("full health", thing.GetHealthPercentage() == 1.0 && thing.GetHealthStatus() == HealthState::Green);

	// Quirk: no health is not red (red needs some health) and, being below
	// the red line, not yellow either, so it reports green.
	thing.Health = 0;
	Check("zero health is not red", !thing.IsRedHP() && !thing.IsYellowHP() && !thing.IsGreenHP());
	Check("zero health status: green", thing.GetHealthStatus() == HealthState::Green);

	thing.Health = 1;
	Check("one hit point is red", thing.IsRedHP() && thing.GetHealthStatus() == HealthState::Red);

	// SetHealthPercentage: Strength * fraction truncated, never zero for a
	// positive fraction.
	thing.SetHealthPercentage(0.5);
	Check("set half", thing.Health == 100);
	thing.SetHealthPercentage(1.0);
	Check("set full", thing.Health == 200);
	thing.SetHealthPercentage(0.999);
	Check("set truncates", thing.Health == 199);
	thing.SetHealthPercentage(0.001);
	Check("set a sliver: at least one", thing.Health == 1);
	thing.SetHealthPercentage(0.0);
	Check("set zero", thing.Health == 0);
	thing.Health = 7;
	thing.SetHealthPercentage(-0.5);
	Check("set negative", thing.Health == 0);
	thing.Health = 7;
	thing.SetHealthPercentage(std::nan(""));
	Check("set NaN empties", thing.Health == 0);
	thing.SetHealthPercentage(2.0);
	Check("set above full", thing.Health == 400);

	// No strength: the quotient is infinite (or NaN without health), as the
	// x87 gives it.
	type.Strength = 0;
	thing.Health = 10;
	Check("no strength: infinite", std::isinf(thing.GetHealthPercentage()) && thing.IsGreenHP());
	thing.Health = 0;
	Check("no strength, no health: NaN -> green", std::isnan(thing.GetHealthPercentage())
	    && thing.GetHealthStatus() == HealthState::Green && !thing.IsGreenHP());
	thing.SetHealthPercentage(0.5);
	Check("no strength: a sliver", thing.Health == 1);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
