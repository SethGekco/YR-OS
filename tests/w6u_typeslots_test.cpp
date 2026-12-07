// VERIFIES 0x716290
// VERIFIES 0x711EE0
// VERIFIES 0x712040
// VERIFIES 0x7120D0
// VERIFIES 0x712120
// VERIFIES 0x711F60
// VERIFIES 0x717800
// VERIFIES 0x5F75B0
// VERIFIES 0x5F75C0
// VERIFIES 0x5F75E0
// VERIFIES 0x5F7620
// VERIFIES 0x5F7630
// VERIFIES 0x5F7900
// VERIFIES 0x5004E0
// VERIFIES 0x747590
// VERIFIES 0x7475D0
// VERIFIES 0x747F20
// The type-class slots 29 to 47 of wave 6b, ObjectTypeClass::FindFactory
// and IsBuildCat5. Expected values by hand from the pseudocode and the
// disassembly; the cost products run through floats in the x87's chop
// mode (0.9f is 0.89999998, so 1000 * 0.9f truncates to 899).
#include "fakes.h"
#include "w12a_typerules.h"
#include "w13a_lastingrules.h"
#include "w29_padaircraft.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <memory>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Same(CoordStruct const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// Type destructors tell the rules (w13a_lastingrules.h).
	W13a::UseLastingRules();
	auto rulesPtr = std::make_unique<RulesClass>();
	RulesClass & rules = *rulesPtr;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	W29PadAircraft::Fill(rules); // the pad aircraft the building costs read
	int const savedMode = SessionClass::Instance.GameMode;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	int const savedLevel = InitialValues::g_ac1474;
	int const savedUnitLevel = InitialValues::g_b1d138;
	SessionClass::Instance.GameMode = 5; // a skirmish

	// ---- ObjectTypeClass's own slots, through an animation type.
	{
		AnimTypeClass anim;
		ObjectTypeClass const & object = anim;
		Check("an object type shows no pips", object.GetPipMax() == 0);
		Check("an object type takes no time to build", object.GetBuildSpeed() == 0);
		Check("an object type has no cameo", object.GetCameo() == nullptr);
		CoordStruct out{1, 2, 3};
		CoordStruct * returned = object.vt_entry_78(&out);
		Check("vt_entry_78: ten each way", returned == &out && Same(out, 10, 10, 10));
		InitialValues::g_ac1474 = 104;
		returned = object.Dimension2(&out);
		Check("Dimension2: a cell, two levels high", returned == &out && Same(out, 0x100, 0x100, 208));
	}

	// ---- UnitTypeClass slots 30, 31 and 45.
	{
		UnitTypeClass unit;
		ObjectTypeClass const & object = unit;
		CoordStruct out{};
		unit.MaxDimension = 40;
		Check("unit vt_entry_78 returns its buffer", object.vt_entry_78(&out) == &out);
		Check("unit vt_entry_78: three quarters", Same(out, 30, 30, 30));
		unit.MaxDimension = 79;
		object.vt_entry_78(&out);
		// 79 - 19 = 60.
		Check("unit vt_entry_78: 60", Same(out, 60, 60, 60));
		unit.MaxDimension = 78;
		object.vt_entry_78(&out);
		// 78 - 19 = 59.
		Check("unit vt_entry_78: 59 stays", Same(out, 59, 59, 59));
		unit.MaxDimension = 400;
		object.vt_entry_78(&out);
		Check("unit vt_entry_78: capped at 60", Same(out, 60, 60, 60));
		unit.MaxDimension = -7;
		object.vt_entry_78(&out);
		// The quarter rounds toward zero: -7 - (-1) = -6.
		Check("unit vt_entry_78: negative", Same(out, -6, -6, -6));
		InitialValues::g_ac1474 = 104;
		InitialValues::g_b1d138 = 60;
		object.Dimension2(&out);
		Check("unit Dimension2 reads its own level height", Same(out, 0x100, 0x100, 120));
		rules.RepairStep = 8;
		TechnoTypeClass const & techno = unit;
		Check("unit GetRepairStep", techno.GetRepairStep() == 8);
	}

	// ---- TechnoTypeClass::GetPipMax (slot 29).
	{
		UnitTypeClass unit;
		InfantryTypeClass infantry;
		ObjectTypeClass const & object = unit;
		unit.Ammo = 6;
		unit.Passengers = 4;
		static WeaponTypeClass weapon;
		weapon.Damage = 3;
		unit.Weapon[0].WeaponType = &weapon;
		unit.PipScale = 0;
		Check("GetPipMax none", object.GetPipMax() == 0);
		unit.PipScale = 1;
		Check("GetPipMax ammo", object.GetPipMax() == 6);
		unit.PipScale = 2;
		Check("GetPipMax tiberium", object.GetPipMax() == 5);
		infantry.PipScale = 2;
		Check("GetPipMax tiberium, infantry", static_cast<ObjectTypeClass const &>(infantry).GetPipMax() == 3);
		unit.PipScale = 3;
		Check("GetPipMax passengers", object.GetPipMax() == 4);
		unit.PipScale = 4;
		Check("GetPipMax power", object.GetPipMax() == 10);
		unit.PipScale = 5;
		Check("GetPipMax mind control", object.GetPipMax() == 3);
		unit.PipScale = 6;
		Check("GetPipMax beyond the scales", object.GetPipMax() == 0);
		unit.Weapon[0].WeaponType = nullptr;
	}

	// ---- TechnoTypeClass::GetBuildSpeed (slot 34): Cost * BuildSpeed * 0.9.
	{
		UnitTypeClass unit;
		ObjectTypeClass const & object = unit;
		unit.Cost = 1000;
		rules.BuildSpeed = 0.5;
		// 1000 * 0.5 = 500; 500 * 0.9 = 450 (the double 0.9 is just above
		// 0.9, the chopped product is exactly 450).
		Check("GetBuildSpeed", object.GetBuildSpeed() == 450);
		unit.Cost = 7;
		rules.BuildSpeed = 1.0;
		// 6.3 truncates.
		Check("GetBuildSpeed truncates", object.GetBuildSpeed() == 6);
		unit.Cost = 0;
		Check("GetBuildSpeed free", object.GetBuildSpeed() == 0);
	}

	// ---- TechnoTypeClass::GetCameo (slot 38).
	{
		static HouseClass player;
		int a = 0, b = 0;
		SHPStruct * const cameo = reinterpret_cast<SHPStruct *>(&a);
		SHPStruct * const alt = reinterpret_cast<SHPStruct *>(&b);
		InfantryTypeClass infantry;
		UnitTypeClass unit;
		UnitTypeClass undeployed;
		BuildingTypeClass building;
		AircraftTypeClass aircraft;
		TechnoTypeClass * const all[] = {&infantry, &unit, &building, &aircraft};
		for (TechnoTypeClass * type : all) {
			type->Cameo = cameo;
			type->AltCameo = alt;
			type->Trainable = true;
		}
		auto const shown = [](TechnoTypeClass const & type) {
			return static_cast<ObjectTypeClass const &>(type).GetCameo();
		};
		HouseClass::CurrentPlayer = nullptr;
		Check("GetCameo no player", shown(infantry) == cameo && shown(unit) == cameo);
		HouseClass::CurrentPlayer = &player;
		player.BarracksInfiltrated = false;
		player.WarFactoryInfiltrated = false;
		Check("GetCameo nothing infiltrated", shown(infantry) == cameo && shown(unit) == cameo);
		player.BarracksInfiltrated = true;
		Check("GetCameo barracks: infantry", shown(infantry) == alt);
		Check("GetCameo barracks: not vehicles", shown(unit) == cameo && shown(building) == cameo);
		infantry.Trainable = false;
		Check("GetCameo barracks: not an untrainable type", shown(infantry) == cameo);
		infantry.Trainable = true;
		infantry.AltCameo = nullptr;
		Check("GetCameo barracks: no alternative", shown(infantry) == cameo);
		infantry.AltCameo = alt;
		player.BarracksInfiltrated = false;
		player.WarFactoryInfiltrated = true;
		Check("GetCameo war factory: vehicles", shown(unit) == alt);
		Check("GetCameo war factory: not infantry or aircraft", shown(infantry) == cameo && shown(aircraft) == cameo);
		Check("GetCameo war factory: not a plain building", shown(building) == cameo);
		building.UndeploysInto = &undeployed;
		Check("GetCameo war factory: a building that undeploys", shown(building) == alt);
		unit.Trainable = false;
		Check("GetCameo war factory: not an untrainable type", shown(unit) == cameo);
		unit.Trainable = true;
		unit.AltCameo = nullptr;
		Check("GetCameo war factory: no alternative", shown(unit) == cameo);
		player.WarFactoryInfiltrated = false;
		HouseClass::CurrentPlayer = savedPlayer;
	}

	// ---- TechnoTypeClass slots 44 to 47.
	{
		BuildingTypeClass building;
		TechnoTypeClass const & type = building;
		building.Cost = 1000;
		building.Strength = 800;
		rules.RepairStep = 8;
		rules.RepairPercent = 0.25;
		// 800 / 8 = 100 steps; 1000 / 100 = 10 each; 10 * 0.25 = 2.5.
		Check("GetRepairStepCost", type.GetRepairStepCost() == 2);
		building.Strength = 799;
		// 99 steps; 1000 / 99 = 10 (integer); 2.5 again.
		Check("GetRepairStepCost integer steps", type.GetRepairStepCost() == 2);
		building.Cost = 100;
		// 1 each; 0.25 truncates to 0: at least 1.
		Check("GetRepairStepCost at least one", type.GetRepairStepCost() == 1);
		building.Cost = 100000;
		building.Strength = 80;
		// 10 steps; 10000 each; 2500.
		Check("GetRepairStepCost large", type.GetRepairStepCost() == 2500);
		if constexpr (Fixes::Enabled) {
			// The executable divides by zero.
			building.Strength = 7;
			Check("GetRepairStepCost weaker than one step (fix)", type.GetRepairStepCost() == 1);
		}
		Check("GetRepairStep", type.GetRepairStep() == 8);

		rules.FlightLevel = 1500;
		building.FlightLevel = -1;
		Check("GetFlightLevel from the rules", type.GetFlightLevel() == 1500);
		building.FlightLevel = 600;
		Check("GetFlightLevel of the type", type.GetFlightLevel() == 600);
		building.FlightLevel = 0;
		Check("GetFlightLevel zero is a level", type.GetFlightLevel() == 0);
	}

	// ---- TechnoTypeClass::GetRefund (slot 46).
	{
		UnitTypeClass unit;
		TechnoTypeClass const & type = unit;
		unit.Cost = 1000;
		unit.Soylent = 0;
		rules.RefundPercent = 0.5;
		Check("GetRefund no house", type.GetRefund(nullptr, false) == 500);
		Check("GetRefund no house, full price", type.GetRefund(nullptr, true) == 1000);
		HouseTypeClass country;
		auto housePtr = std::make_unique<HouseClass>();
		HouseClass & house = *housePtr;
		house.Type = &country;
		country.CostUnitsMult = 0.5f;
		house.CostUnitsMult = 0.75f;
		house.IsHumanPlayer = false;
		// 1000 * 0.75 * 0.5 = 375; a computer house gets all of it.
		Check("GetRefund computer house", type.GetRefund(&house, false) == 375);
		house.IsHumanPlayer = true;
		// 375 * 0.5 = 187.5.
		Check("GetRefund human house", type.GetRefund(&house, false) == 187);
		Check("GetRefund human house, full price", type.GetRefund(&house, true) == 375);
		country.CostUnitsMult = 0.9f;
		house.CostUnitsMult = 1.0f;
		house.IsHumanPlayer = false;
		// The float 0.9 is 0.89999998: 899.99998 truncates.
		Check("GetRefund the float multiplier truncates", type.GetRefund(&house, false) == 899);
		// Soylent: times the country only, whoever owns it.
		unit.Soylent = 200;
		country.CostUnitsMult = 0.5f;
		house.CostUnitsMult = 0.25f;
		Check("GetRefund Soylent", type.GetRefund(&house, false) == 100);
		house.IsHumanPlayer = true;
		Check("GetRefund Soylent ignores the refund rate", type.GetRefund(&house, false) == 100);
		Check("GetRefund Soylent is not used without a house", type.GetRefund(nullptr, false) == 500);
		// RefundPercent is narrowed to a float: 0.9 becomes 0.89999998.
		unit.Soylent = 0;
		rules.RefundPercent = 0.9;
		Check("GetRefund the rate is a float", type.GetRefund(nullptr, false) == 899);
	}

	// ---- ObjectTypeClass::IsBuildCat5.
	{
		BuildingTypeClass plain;
		BuildingTypeClass defense;
		defense.BuildCat = 5;
		plain.BuildCat = 2;
		BuildingTypeClass * types[] = {&plain, &defense};
		BuildingTypeClass ** const oldItems = BuildingTypeClass::ArrayItems;
		int const oldCount = BuildingTypeClass::ArrayCount;
		BuildingTypeClass::ArrayItems = types;
		BuildingTypeClass::ArrayCount = 2;
		Check("IsBuildCat5 a defense", ObjectTypeClass::IsBuildCat5(AbstractType::BuildingType, 1) == 5);
		Check("IsBuildCat5 by the object kind", ObjectTypeClass::IsBuildCat5(AbstractType::Building, 0) == 2);
		Check("IsBuildCat5 negative index", ObjectTypeClass::IsBuildCat5(AbstractType::BuildingType, -1) == 0);
		Check("IsBuildCat5 another kind", ObjectTypeClass::IsBuildCat5(AbstractType::Abstract, 1) == 0);
		BuildingTypeClass::ArrayItems = oldItems;
		BuildingTypeClass::ArrayCount = oldCount;
	}

	// ---- ObjectTypeClass::FindFactory (slot 37).
	{
		HouseTypeClass country;
		auto housePtr = std::make_unique<HouseClass>();
		HouseClass & house = *housePtr;
		house.Type = &country;
		house.IsHumanPlayer = true;

		BuildingTypeClass warFactoryType;
		warFactoryType.Factory = AbstractType::UnitType;
		warFactoryType.OwnerFlags = 0x3;
		BuildingTypeClass shipyardType;
		shipyardType.Factory = AbstractType::UnitType;
		shipyardType.OwnerFlags = 0x3;
		shipyardType.Naval = true;
		BuildingTypeClass airfieldType;
		airfieldType.Factory = AbstractType::AircraftType;
		airfieldType.OwnerFlags = 0x3;

		auto factoryA = std::make_unique<FakeBuilding>();
		auto factoryB = std::make_unique<FakeBuilding>();
		auto shipyard = std::make_unique<FakeBuilding>();
		auto airfield = std::make_unique<FakeBuilding>();
		factoryA->Type = &warFactoryType;
		factoryB->Type = &warFactoryType;
		shipyard->Type = &shipyardType;
		airfield->Type = &airfieldType;
		FakeBuilding * const all[] = {factoryA.get(), factoryB.get(), shipyard.get(), airfield.get()};
		for (FakeBuilding * building : all) {
			building->InLimbo = false;
			building->HasPower = true;
			building->Owner = &house;
			house.Buildings.AddItem(building);
		}

		UnitTypeClass tank;
		tank.OwnerFlags = 0x1;
		tank.ArrayIndex = 0;
		tank.BuildLimit = 1;
		tank.RequiredHouses = 0xFFFFFFFFu;
		UnitTypeClass boat;
		boat.OwnerFlags = 0x1;
		boat.Naval = true;
		AircraftTypeClass plane;
		plane.OwnerFlags = 0x1;
		InfantryTypeClass soldier;
		soldier.OwnerFlags = 0x1;
		auto const find = [&house](ObjectTypeClass const & type, bool allowOccupied, bool requirePower,
				bool requireCanBuild) {
			return type.FindFactory(allowOccupied, requirePower, requireCanBuild, &house);
		};

		Check("FindFactory: the last war factory", find(tank, false, false, false) == factoryB.get());
		Check("FindFactory: the shipyard for a naval vehicle", find(boat, false, false, false) == shipyard.get());
		Check("FindFactory: the airfield", find(plane, false, false, false) == airfield.get());
		Check("FindFactory: no barracks", find(soldier, false, false, false) == nullptr);
		factoryA->IsPrimaryFactory = true;
		Check("FindFactory: the primary factory wins", find(tank, false, false, false) == factoryA.get());
		factoryA->IsPrimaryFactory = false;

		factoryB->InLimbo = true;
		Check("FindFactory: not one in limbo", find(tank, false, false, false) == factoryA.get());
		factoryB->InLimbo = false;
		factoryB->HasPower = false;
		Check("FindFactory: unpowered counts unless power is asked for", find(tank, false, false, false) == factoryB.get());
		Check("FindFactory: powered ones only", find(tank, false, true, false) == factoryA.get());
		factoryB->HasPower = true;
		factoryB->CurrentMission = Mission::Selling;
		Check("FindFactory: not one being sold", find(tank, false, false, false) == factoryA.get());
		factoryB->CurrentMission = Mission::Guard;
		factoryB->QueuedMission = Mission::Selling;
		Check("FindFactory: not one about to be sold", find(tank, false, false, false) == factoryA.get());
		factoryB->QueuedMission = Mission::None;
		tank.OwnerFlags = 0x4;
		Check("FindFactory: the owners must overlap", find(tank, false, false, false) == nullptr);
		tank.OwnerFlags = 0x1;

		// requireCanBuild: the house's BuildLimit answer must be Buildable.
		Check("FindFactory: buildable", find(tank, false, false, true) == factoryB.get());
		house.OwnedUnitTypes.GetItemCount(0);
		house.OwnedUnitTypes.Items[0] = 1;
		Check("FindFactory: at the build limit", find(tank, false, false, true) == nullptr);
		Check("FindFactory: the limit is not asked otherwise", find(tank, false, false, false) == factoryB.get());
		house.OwnedUnitTypes.Items[0] = 0;

		// An aircraft type and an airfield with radio contacts: only while
		// a contact slot is free, unless occupied factories are allowed.
		airfield->SetLinkCount(2);
		airfield->RadioLinks.Items[0] = factoryA.get();
		Check("FindFactory: an airfield with a free dock", find(plane, false, false, false) == airfield.get());
		airfield->RadioLinks.Items[1] = factoryB.get();
		Check("FindFactory: a full airfield", find(plane, false, false, false) == nullptr);
		Check("FindFactory: a full airfield when occupied ones are allowed", find(plane, true, false, false) == airfield.get());
		// A naval airfield never serves that way, but a full one is not
		// asked about its kind.
		airfieldType.Naval = true;
		Check("FindFactory: a naval factory is not for aircraft", find(plane, true, false, false) == nullptr);
		airfield->RadioLinks.Items[1] = nullptr;
		Check("FindFactory: except through the free-dock branch", find(plane, false, false, false) == airfield.get());
		airfieldType.Naval = false;
		airfield->RadioLinks.Items[0] = nullptr;

		// A war factory with a contact is no hindrance to a vehicle.
		factoryB->SetLinkCount(1);
		factoryB->RadioLinks.Items[0] = factoryA.get();
		Check("FindFactory: contacts matter to aircraft only", find(tank, false, false, false) == factoryB.get());
		factoryB->RadioLinks.Items[0] = nullptr;

		house.Buildings.Clear();
		for (FakeBuilding * building : all) {
			Retire(*building); // the destructor is real (tests/fakes.h)
		}
	}

	InitialValues::g_ac1474 = savedLevel;
	InitialValues::g_b1d138 = savedUnitLevel;
	HouseClass::CurrentPlayer = savedPlayer;
	SessionClass::Instance.GameMode = savedMode;
	RulesClass::Instance = savedRules;

	W13a::UseLastingRules();
	if (failures == 0) {
		std::printf("w6u_typeslots_test: all checks passed\n");
	}
	return failures == 0 ? 0 : 1;
}
