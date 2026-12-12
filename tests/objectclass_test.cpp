// VERIFIES 0x5F5C60 (ObjectClass::GetHealthPercentage), VERIFIES 0x5F5C80
// (SetHealthPercentage), VERIFIES 0x5F5CD0 (IsRedHP), VERIFIES 0x5F5D20
// (IsYellowHP), VERIFIES 0x5F5D90 (IsGreenHP) and VERIFIES 0x5F5DD0
// (GetHealthStatus). Expected values worked out by hand from the
// pseudocode with a Strength of 200 and thresholds of a quarter and a
// half, which divide exactly.
// Also VERIFIES 0x5F65A0 (GetCoords), VERIFIES 0x41BE00 (GetRenderCoords),
// VERIFIES 0x5F6BD0 (GetYSort) and VERIFIES 0x5F5F00 (GetCellLevel); GetCell
// and GetZ (0x5F6960, 0x5F5F30, no ledger entries) are exercised with them.
#include "object/objectclass.h"
#include "w12a_typerules.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"

#include <cmath>
#include <cstdio>
#include <vector>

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
class Thing : public FakeObject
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
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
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

	// Position, render position, sort key.
	thing.Location = CoordStruct{1000, 2500, 300};
	CoordStruct coords{};
	Check("coords", thing.GetCoords(&coords) == &coords && coords.X == 1000 && coords.Y == 2500 && coords.Z == 300);
	CoordStruct render{};
	Check("render coords", thing.GetRenderCoords(&render) == &render && render.X == 1000 && render.Y == 2500 && render.Z == 300);
	Check("y sort is Y plus X", thing.GetYSort() == 3500);
	Check("z", thing.GetZ() == 300);
	Check("no techno type", thing.GetTechnoType() == nullptr);

	// The cell under the position, and its level (plus four on a bridge).
	std::vector<CellClass *> cells(0x40000, nullptr);
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	CellClass cell;
	cell.MapCoords = CellStruct{3, 9};
	cell.Level = 3;
	cells[9 * 512 + 3] = &cell;
	Check("cell under the position", thing.GetCell() == &cell);
	Check("cell level", thing.GetCellLevel() == 3);
	thing.OnBridge = true;
	Check("cell level on a bridge", thing.GetCellLevel() == 7);
	thing.OnBridge = false;
	thing.Location = CoordStruct{-5, -5, 0};
	Check("off the map: InvalidCell", thing.GetCell() == &MapClass::InvalidCell
		&& MapClass::InvalidCell.MapCoords == CellStruct{0, 0});
	MapClass::InvalidCell.Level = 0;
	Check("off the map: level 0", thing.GetCellLevel() == 0);
	MapClass::Instance.Cells.Items = nullptr;
	MapClass::Instance.Cells.Capacity = 0;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
