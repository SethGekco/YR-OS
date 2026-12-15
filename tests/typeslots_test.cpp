// VERIFIES 0x5F7610 (ObjectTypeClass::GetActualCost)
// VERIFIES 0x5F7640 (GetFoundationData)
// VERIFIES 0x41CFA0 (GetImage)
// VERIFIES 0x711EB0 (TechnoTypeClass::GetCost)
// VERIFIES 0x711F00 (GetActualCost)
// VERIFIES 0x45EDD0 (BuildingTypeClass::GetActualCost)
// VERIFIES 0x45ED50 (BuildingTypeClass::GetCost)
// VERIFIES 0x41CB70 (AircraftTypeClass::GetFoundationData)
// VERIFIES 0x523C20 (InfantryTypeClass::GetFoundationData)
// VERIFIES 0x71DE40 (TerrainTypeClass::GetFoundationData)
// VERIFIES 0x71E330 (TerrainTypeClass::WhatAmI)
// VERIFIES 0x4C9FF0 (FactoryClass::AbandonProduction)
// Expected values worked out by hand from the pseudocode and the
// disassembly; the cost products run through floats in the x87's chop mode.
#include "fakes.h"
#include "w12a_typerules.h"
#include "w29_padaircraft.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "terraintype/terraintypeclass.h"
#include "unittype/unittypeclass.h"
#include "library/delta4.h"
#include "library/library.h"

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

bool IsTerminator(CellStruct const & cell)
{
	return cell.X == 0x7FFF && cell.Y == 0x7FFF;
}

// A unit that counts its deaths.
class Doomed : public FakeUnit
{
public:
	~Doomed() override { ++Destroyed; }
	static int Destroyed;
};
int Doomed::Destroyed = 0;

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static RulesClass rules;
	RulesClass::Instance = &rules;
	W29PadAircraft::Fill(rules); // the pad aircraft the building costs read

	// ObjectTypeClass's own slots (through a concrete animation type).
	{
		AnimTypeClass anim;
		Check("an object type costs nothing", anim.GetActualCost(nullptr) == 0);
		CellStruct const * data = anim.GetFoundationData(true);
		Check("one cell and the terminator", data[0].X == 0 && data[0].Y == 0 && IsTerminator(data[1]));
		int dummy = 0;
		anim.Image = reinterpret_cast<SHPStruct *>(&dummy);
		Check("GetImage is Image", anim.GetImage() == reinterpret_cast<SHPStruct *>(&dummy));
	}

	// TechnoTypeClass::GetCost and GetActualCost.
	UnitTypeClass unit;
	unit.Cost = 1000;
	{
		Check("GetCost", unit.GetCost() == 1000);
		Check("no house: the cost", unit.GetActualCost(nullptr) == 1000);
		HouseTypeClass country;
		country.CostUnitsMult = 0.5f;
		HouseClass house;
		house.Type = &country;
		house.CostUnitsMult = 0.75f;
		Check("times the plant and the country multipliers", unit.GetActualCost(&house) == 375);
		country.CostUnitsMult = 0.9f;
		Check("the float 0.9 truncates 675 to 674", unit.GetActualCost(&house) == 674);
	}

	// BuildingTypeClass::GetActualCost and GetCost (expected values by hand).
	// GetCost (slot 43) takes the pad aircraft and the free unit off the
	// Cost key; GetActualCost starts from TechnoTypeClass's, which asks
	// slot 43, and adds their actual costs back: without a house the two
	// cancel, with one the house's multipliers show each part.
	{
		BuildingTypeClass airfield;
		airfield.Cost = 3000;
		AircraftTypeClass harrier;
		harrier.Cost = 3000;
		harrier.Dock.AddItem(&airfield);
		AircraftTypeClass mig;
		mig.Cost = 1000;
		UnitTypeClass drone;
		drone.Cost = 1001;
		HouseTypeClass country;
		HouseClass house;
		house.Type = &country;
		// The stand-in pads dock at no building.
		Check("other pad aircraft: the cost", airfield.GetActualCost(nullptr) == 3000 && airfield.GetCost() == 3000);
		if constexpr (Fixes::Enabled) {
			// The executable reads an empty list's first entry (FIX
			// BuildingTypeCostPadAircraftBound).
			rules.PadAircraft.Clear();
			Check("no pad aircraft: the cost", airfield.GetActualCost(nullptr) == 3000 && airfield.GetCost() == 3000);
		}
		rules.PadAircraft.Clear();
		rules.PadAircraft.AddItem(&harrier);
		rules.PadAircraft.AddItem(&mig);
		// 3000 - (3000 + 1000) / 2.
		Check("GetCost takes half the two aircraft off", airfield.GetCost() == 1000);
		// 1000 + (1000 + 3000) / 2.
		Check("the pad aircraft's dock: half the two aircraft back", airfield.GetActualCost(nullptr) == 3000);
		// Aircraft at half price for this country: 1000 + (500 + 1500) / 2.
		country.CostAircraftMult = 0.5f;
		Check("the aircraft at the house's price", airfield.GetActualCost(&house) == 2000);
		// Buildings at half price too: 500 + 1000.
		country.CostBuildingsMult = 0.5f;
		Check("the building at the house's price", airfield.GetActualCost(&house) == 1500);
		country.CostAircraftMult = 1.0f;
		country.CostBuildingsMult = 1.0f;
		// 4001 / 2 = 2000 both ways.
		mig.Cost = 1001;
		Check("the half truncated", airfield.GetActualCost(nullptr) == 3000 && airfield.GetCost() == 1000);
		rules.SeparateAircraft = true;
		Check("not with SeparateAircraft", airfield.GetActualCost(nullptr) == 3000 && airfield.GetCost() == 3000);
		rules.SeparateAircraft = false;
		BuildingTypeClass factory;
		factory.Cost = 2000;
		factory.FreeUnit = &drone;
		Check("GetCost less the free unit", factory.GetCost() == 999);
		// 999 + 1001.
		Check("plus the free unit", factory.GetActualCost(nullptr) == 2000);
		// Units at half price: 999 + 500 (1001 * 0.5 = 500.5, truncated).
		country.CostUnitsMult = 0.5f;
		Check("the free unit at the house's price", factory.GetActualCost(&house) == 1499);
		country.CostUnitsMult = 1.0f;
		factory.Cost = 1001;
		Check("GetCost held at zero", factory.GetCost() == 0);
		factory.Cost = 500;
		Check("GetCost never negative with a free unit", factory.GetCost() == 0);
		// GetCost answers 0 (held), plus the unit's 1001.
		factory.Cost = -5000;
		Check("the held GetCost plus the free unit", factory.GetActualCost(nullptr) == 1001);
		// A free unit of negative cost: GetCost is -200 + 100 held at 0,
		// GetActualCost 0 - 100 held at 0.
		drone.Cost = -100;
		factory.Cost = -200;
		Check("held at zero", factory.GetCost() == 0 && factory.GetActualCost(nullptr) == 0);
		drone.Cost = 1001;
		factory.Cost = -5000;
		factory.FreeUnit = nullptr;
		Check("without a free unit a negative cost stays", factory.GetActualCost(nullptr) == -5000 && factory.GetCost() == -5000);
		if constexpr (Fixes::Enabled) {
			// The executable reads the second entry past the list's count
			// (FIX BuildingTypeCostPadAircraftBound).
			rules.PadAircraft.Clear();
			rules.PadAircraft.AddItem(&harrier);
			// 3000 - 3000 / 2, and back.
			Check("a missing second pad aircraft counts as free", airfield.GetActualCost(nullptr) == 3000 && airfield.GetCost() == 1500);
		}
		rules.PadAircraft.Clear();
		harrier.Dock.Clear();
		W29PadAircraft::Fill(rules);
	}

	// The foundation slots of the other type classes.
	{
		AircraftTypeClass aircraft;
		InfantryTypeClass infantry;
		AnimTypeClass anim;
		CellStruct const * a = aircraft.GetFoundationData(false);
		CellStruct const * i = infantry.GetFoundationData(false);
		Check("aircraft: one cell", a[0].X == 0 && a[0].Y == 0 && IsTerminator(a[1]));
		Check("infantry: one cell", i[0].X == 0 && i[0].Y == 0 && IsTerminator(i[1]));
		Check("each its own storage", a != i && a != anim.GetFoundationData(false));
		TerrainTypeClass tree;
		Check("terrain type kind", tree.WhatAmI() == AbstractType::TerrainType);
		Check("terrain without data: the terminator", IsTerminator(tree.GetFoundationData(false)[0]));
		CellStruct footprint[3] = {{0, 0}, {1, 0}, {0x7FFF, 0x7FFF}};
		tree.FoundationData = footprint;
		Check("terrain with data: the data", tree.GetFoundationData(false) == footprint);
		BuildingTypeClass building;
		ObjectTypeClass const & base = building;
		Check("a building through the slot", IsTerminator(base.GetFoundationData(false)[0]));
	}

	// FactoryClass::AbandonProduction.
	{
		Unsorted::CurrentFrame = 99;
		Unsorted::ScenarioInit = 0;
		HouseTypeClass country;
		HouseClass house;
		house.Type = &country;
		house.ProducingUnitTypeIndex = 7;
		Doomed * product = new Doomed;
		product->Type = &unit;
		product->Owner = &house;
		FactoryClass factory;
		factory.Object = product;
		factory.Owner = &house;
		factory.Balance = 400;
		factory.SpecialItem = 5;
		factory.Production.Rate = 3;
		factory.Production.Value = 20;
		Check("abandoned", factory.AbandonProduction());
		Check("the house gets the unpaid cost back", house.Balance == 600 && factory.Balance == 0);
		Check("the special item dropped", factory.SpecialItem == -1);
		Check("the stage reset", factory.Production.Rate == 0 && factory.Production.Value == 0
			&& factory.Production.Timer.StartTime == 99 && factory.Production.Timer.TimeLeft == 0);
		Check("suspended and changed", factory.IsSuspended && factory.IsDifferent);
		Check("the computer forgets what it was producing", house.ProducingUnitTypeIndex == -1);
		Check("the object deleted", Doomed::Destroyed == 1 && factory.Object == nullptr && Unsorted::ScenarioInit == 0);
		Check("nothing to abandon", !factory.AbandonProduction());

		house.IsHumanPlayer = true;
		house.ProducingUnitTypeIndex = 7;
		factory.Object = new Doomed;
		static_cast<Doomed *>(factory.Object)->Type = &unit;
		factory.SpecialItem = 0;
		Check("abandoned again", factory.AbandonProduction() && Doomed::Destroyed == 2);
		Check("a human house keeps its choice, a zero special item stays", house.ProducingUnitTypeIndex == 7 && factory.SpecialItem == 0);

		// Library Delta 4 (Phobos 0.4): the computer's naval vehicle given
		// up clears its naval choice and keeps the other.
		house.IsHumanPlayer = false;
		bool const wasNaval = unit.Naval;
		int const wasIndex = unit.ArrayIndex;
		unit.Naval = true;
		unit.ArrayIndex = 4;
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Library::Delta4::Set_Naval_Pick(&house, 4);
		factory.Object = new Doomed;
		static_cast<Doomed *>(factory.Object)->Type = &unit;
		Check("delta4: abandoned", factory.AbandonProduction() && Doomed::Destroyed == 3);
		Check("delta4: the naval choice forgotten, the other kept", Library::Delta4::Naval_Pick(&house) == -1
			&& house.ProducingUnitTypeIndex == 7);
		Library::Clear();
		unit.Naval = wasNaval;
		unit.ArrayIndex = wasIndex;
	}

	// RulesClass::Instance stays: the unit types die at the return and tell
	// the rules (0x748190).
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
