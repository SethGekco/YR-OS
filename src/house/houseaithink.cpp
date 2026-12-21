// HouseClass: the computer player's think (AI_Think) and its money
// checks: whether its economy stands, whether to raise money for one, and
// the selling that raises it (wave 18b, middle range). Written from the
// disassembly (the pseudocode loses the stack flags of 0x4F6540 and the
// selling loop's locals).

#include "house/houseclass.h"

#include "base/baseclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "unittype/unittypeclass.h"

namespace {

// The first type of `types` the house's parent country may own: its bit
// (1 << the country's index, shl by cl: the low five bits, so a country
// that is not found, -1, tests bit 31) in OwnerFlags; null for none. The
// executable inlines this search (0x5117D0 for the index) wherever a
// house looks for its BaseUnit or HarvesterUnit.
UnitTypeClass * FirstOwnedUnit(HouseClass const & house, DynamicVectorClass<UnitTypeClass *> const & types)
{
	int const country = HouseTypeClass::FindIndexOfName(house.Type->ParentCountry); // +0x34, +0x98
	unsigned const bit = 1u << (static_cast<unsigned>(country) & 31u);
	for (int i = 0; i < types.Count; ++i) {
		if ((types.Items[i]->OwnerFlags & bit) != 0) { // +0x6CC
			return types.Items[i];
		}
	}
	return nullptr;
}

// a + b as the executable's 32-bit add gives it (wrapping).
int Add32(int a, int b)
{
	return static_cast<int>(static_cast<unsigned>(a) + static_cast<unsigned>(b));
}

} // namespace

// gamemd 0x4F6540 HouseClass::IsEconomyViable() (?)
bool HouseClass::IsEconomyViable()
{
	RulesClass const & rules = *RulesClass::Instance; // 0x8871E0
	bool const refineries = CountResourceDestinations > 0; // +0x15C
	bool const gatherers = CountResourceGatherers > 0;     // +0x158
	bool const warFactories = CountWarfactories > 0;       // +0x160
	bool conYards = ConYards.Count > 0;                    // +0x60

	// An MCV of the house on the map counts as a construction yard. The
	// found type's ArrayIndex is read unchecked: a country no BaseUnit
	// belongs to reads address 0xDF8 (a fault).
	UnitTypeClass const * const mcv = FirstOwnedUnit(*this, rules.BaseUnit); // +0xB20
	bool owned = true;
	if constexpr (Fixes::Enabled) {
		// FIX HouseEconomyNoBaseUnit: the executable reads the ArrayIndex
		// of the house's BaseUnit unchecked, through null for a country no
		// BaseUnit belongs to (a fault); this counts no MCV for it.
		owned = mcv != nullptr;
	}
	if (owned && ActiveUnitTypes.GetItemCount(mcv->ArrayIndex) != 0) { // +0x5564; 0x49FAE0
		conYards = true;
	}
	if (refineries && gatherers) {
		return true;
	}

	int const money = Available_Money(); // IHouse slot 6
	BuildingTypeClass * const refinery = FirstBuildableFromArray(rules.BuildRefinery); // +0x8E4; 0x5051E0
	// The harvester is looked for twice, the same search both times.
	UnitTypeClass * const harvester = FirstOwnedUnit(*this, rules.HarvesterUnit); // +0xB3C
	int const harvesterCost = harvester != nullptr ? harvester->GetActualCost(this) : 0x7FFFFFFF; // slot 33
	// The war factory's cost is asked unconditionally: through a null type
	// when the house may build none of BuildWeapons (a fault).
	BuildingTypeClass * const factory = FirstBuildableFromArray(rules.BuildWeapons); // +0x938
	bool factoryKnown = true;
	if constexpr (Fixes::Enabled) {
		// FIX HouseEconomyNoWarFactory: the executable asks the cost of
		// the first war factory the house may build unchecked, through
		// null when it may build none of BuildWeapons (a fault); this
		// counts such a factory never affordable.
		factoryKnown = factory != nullptr;
	}
	int const factoryCost = factoryKnown ? factory->GetActualCost(this) : 0;

	if (refinery == nullptr && harvester != nullptr) {
		// No refinery to build but a harvester (the slave miner's case).
		if (gatherers) {
			return true;
		}
		if (warFactories && money >= harvesterCost) {
			return true;
		}
		return conYards && factoryKnown && money >= Add32(factoryCost, harvesterCost);
	}
	// The refinery's cost: through a null type when the house has neither
	// a refinery to build nor a harvester (a fault).
	if constexpr (Fixes::Enabled) {
		// FIX HouseEconomyNoRefinery: the executable asks the refinery's
		// cost unchecked, through null when the house has neither a
		// refinery to build nor a harvester (a fault); this answers that
		// it has no economy to buy.
		if (refinery == nullptr) {
			return false;
		}
	}
	int const refineryCost = refinery->GetActualCost(this);
	if (harvester == nullptr) {
		if (gatherers) {
			return true;
		}
		return conYards && money >= refineryCost;
	}
	if (refineries) {
		if (warFactories && money >= harvesterCost) {
			return true;
		}
		if (!conYards) {
			return false;
		}
		if (factoryKnown && money >= Add32(factoryCost, harvesterCost)) {
			return true;
		}
		return money >= refineryCost;
	}
	// Quirk kept: here the money must be more than the refinery's cost
	// (jle), elsewhere at least the cost.
	return conYards && money > refineryCost;
}

// gamemd 0x4FD9A0 HouseClass::CheckRaiseMoney() (?)
int HouseClass::CheckRaiseMoney()
{
	if (IsControlledByHuman()) { // inlined (+0x1EC, +0x1ED in a campaign)
		return 0;
	}
	if (IsEconomyViable()) { // 0x4F6540
		return 0;
	}
	RulesClass const & rules = *RulesClass::Instance; // 0x8871E0
	UnitTypeClass * const harvester = FirstOwnedUnit(*this, rules.HarvesterUnit); // +0xB3C

	if (CountResourceDestinations > 0) { // +0x15C
		// Not while a refinery (the first two of BuildRefinery) is being
		// built up. Quirk kept: the buildings walked are the first
		// Buildings.Count (the house's count, +0x78) of BuildingClass::
		// Array (0xA8EB44), anybody's. BuildRefinery's first two entries
		// are read unchecked for each: through the storage of an empty
		// list (null: a fault), past the count of a list of one.
		// Modelling: the walk also stops at the array's end, which the
		// executable does not test; a house's buildings are all in the
		// array, so its count never passes the array's.
		DynamicVectorClass<BuildingTypeClass *> const & refineryTypes = rules.BuildRefinery; // +0x8E4
		for (int i = 0; i < Buildings.Count && i < BuildingClass::Array.Count; ++i) {
			BuildingClass const * const building = BuildingClass::Array.Items[i];
			BuildingTypeClass const * const type = building->Type; // +0x520
			bool refinery = false;
			if constexpr (Fixes::Enabled) {
				// FIX HouseRaiseMoneyRefineryEntries: the executable reads
				// BuildRefinery's first two entries unchecked (through null
				// for an empty list, a fault; past the count of a list of
				// one); this matches a missing entry with nothing.
				refinery = (refineryTypes.Count > 0 && type == refineryTypes.Items[0])
					|| (refineryTypes.Count > 1 && type == refineryTypes.Items[1]);
			} else {
				refinery = type == refineryTypes.Items[0] || type == refineryTypes.Items[1];
			}
			if (refinery && building->CurrentMission == Mission::Construction) { // +0xAC
				return 0;
			}
		}
		if (harvester == nullptr) {
			return 1;
		}
		if (harvester->ArrayIndex != ProducingUnitTypeIndex) { // +0xDF8, +0x5650
			int const cost = harvester->GetActualCost(this); // slot 33
			return Available_Money() >= cost ? 0 : 1;
		}
		// The harvester is being made: whether the money covers what its
		// factory still has to pay (Balance).
		for (int i = 0; i < FactoryClass::Array.Count; ++i) { // 0xA83E34, 0xA83E40
			FactoryClass const * const factory = FactoryClass::Array.Items[i];
			if (factory->Owner != this || factory->GetObject() == nullptr) { // +0x6C; 0x4CA160
				continue;
			}
			TechnoClass * const object = factory->GetObject();
			if (object->WhatAmI() == AbstractType::Unit && object->GetTechnoType()->ResourceGatherer) { // slots 11, 33; +0x5EC
				return Available_Money() >= factory->Balance ? 0 : 1; // +0x60
			}
		}
		return 1;
	}

	// No refinery: what the house would build first, a refinery or else a
	// war factory.
	BuildingTypeClass * type = FirstBuildableFromArray(rules.BuildRefinery); // +0x8E4
	if (type == nullptr) {
		type = FirstBuildableFromArray(rules.BuildWeapons); // +0x938
		if (type == nullptr) {
			return 1;
		}
	}
	if (ProducingBuildingTypeIndex == type->ArrayIndex) { // +0x564C, +0xDF8
		for (int i = 0; i < FactoryClass::Array.Count; ++i) {
			FactoryClass const * const factory = FactoryClass::Array.Items[i];
			if (factory->Owner != this || factory->GetObject() == nullptr) {
				continue;
			}
			TechnoClass * const object = factory->GetObject();
			if (object->WhatAmI() == AbstractType::Building && object->GetType() == type) { // slots 11, 34
				return Available_Money() >= factory->Balance ? 0 : 1;
			}
		}
		return 1;
	}
	int const cost = type->GetActualCost(this);
	return Available_Money() >= cost ? 0 : 1;
}

// gamemd 0x4FDD10 HouseClass::AI_RaiseMoney(int) (?)
bool HouseClass::AI_RaiseMoney(int urgency)
{
	(void)urgency; // AI_Think passes it; nothing reads it
	RulesClass const & rules = *RulesClass::Instance; // 0x8871E0
	bool const economy = CountResourceDestinations > 0 && CountWarfactories > 0; // +0x15C, +0x160
	bool const refineryBuildable = FirstBuildableFromArray(rules.BuildRefinery) != nullptr; // +0x8E4
	UnitTypeClass * const harvester = FirstOwnedUnit(*this, rules.HarvesterUnit); // +0xB3C

	// What the money is for: a harvester, a refinery or a war factory.
	enum class Goal { Harvester, Refinery, Factory };
	Goal goal;
	if (harvester != nullptr && economy) {
		goal = Goal::Harvester;
	} else if (refineryBuildable) {
		goal = Goal::Refinery;
	} else if (harvester != nullptr && CountWarfactories > 0) {
		goal = Goal::Harvester;
	} else if (CountWarfactories != 0) {
		return false; // a negative count with a harvester, or any count without one
	} else {
		goal = Goal::Factory;
	}

	int target = 0;
	switch (goal) {
	case Goal::Harvester:
		target = harvester->GetActualCost(this); // searched again; slot 33
		break;
	case Goal::Refinery:
		target = FirstBuildableFromArray(rules.BuildRefinery)->GetActualCost(this);
		break;
	case Goal::Factory: {
		// Through a null type when the house may build none of
		// BuildWeapons (a fault).
		BuildingTypeClass * const factory = FirstBuildableFromArray(rules.BuildWeapons); // +0x938
		if constexpr (Fixes::Enabled) {
			// FIX HouseRaiseMoneyNoWarFactory: the executable asks the cost
			// of the war factory to raise money for unchecked, through null
			// when the house may build none of BuildWeapons (a fault); this
			// sells nothing.
			if (factory == nullptr) {
				return false;
			}
		}
		target = factory->GetActualCost(this);
		break;
	}
	}

	// Sell the base from its last node until the balance and what the
	// buildings sold will pay pass the cost: a node's building that may be
	// sold gives up its last upgrade (refunded at once, in full) or sells
	// (a gate's node goes with it); a built node without its building
	// (a wall) sells its wall and goes.
	DynamicVectorClass<BaseNodeClass> & nodes = Base.BaseNodes; // +0x5704
	int index = nodes.Count - 1; // +0x5714
	int refunds = 0;
	bool enough = false;
	for (; index >= 0; --index) {
		BuildingClass * const building = Base.GetBuilding(index); // 0x42E820
		if (building != nullptr && building->CanBeSold()) { // slot 38
			if (building->UpgradeLevel != 0) { // +0x702
				// movsx: the level as a signed byte.
				int const level = static_cast<signed char>(building->UpgradeLevel);
				Balance += building->Upgrades[level - 1]->GetRefund(this, true); // +0x5EC; slot 46; +0x30C
				building->RemoveLastUpgrade(); // 0x451690
				RecheckPower = true; // +0x5778
				RecheckRadar = true; // +0x5779
				// (0x454CE0, an empty function, is called here.)
			} else {
				building->Sell(1); // slot 104
				if (building->Type->Gate) { // +0x520, +0x16B7
					nodes.RemoveItem(index); // inlined
				}
				refunds += building->GetRefund(); // slot 175
			}
		} else if (Base.IsBuilt(index)) { // 0x42E780
			SellWall(nodes.Items[index].MapCoords, false); // +0x5708; 0x4FCE80
			nodes.RemoveItem(index); // inlined
		}
		if (Balance + refunds > target) {
			enough = true;
			break;
		}
	}

	if (enough) {
		// Every factory of the house stops and is deleted (its destructor
		// takes it off the array; the walk is from the end).
		for (int i = FactoryClass::Array.Count - 1; i >= 0; --i) { // 0xA83E40
			if (FactoryClass::Array.Items[i]->Owner != this) { // +0x6C
				continue;
			}
			FactoryClass::Array.Items[i]->Suspend(true); // 0x4C9E60
			FactoryClass::Array.Items[i]->AbandonProduction(); // 0x4C9FF0
			FactoryClass * const factory = FactoryClass::Array.Items[i];
			if (factory != nullptr) {
				delete factory; // slot 8
			}
		}
		ProducingUnitTypeIndex = -1;     // +0x5650
		ProducingInfantryTypeIndex = -1; // +0x5654
		ProducingAircraftTypeIndex = -1; // +0x5658
		ProducingBuildingTypeIndex = -1; // +0x564C
		if constexpr (Library::Points) {
			Library::Delta4::Set_Naval_Pick(this, -1); // LIBRARY Delta4: the naval choice too
		}

		if (goal == Goal::Harvester) {
			AIState_1E4 = 2; // +0x1E4
			ProducingUnitTypeIndex = FirstOwnedUnit(*this, rules.HarvesterUnit)->ArrayIndex; // searched again
		} else {
			// The refinery or war factory goes into the plan at the first
			// node still to build. Without one, the second place, when the
			// list's capacity (not its count, +0x570C: a quirk kept) is at
			// least 2; a node there may lie past the count and stay unseen.
			// LIBRARY Delta6 AI.BasePlan.Rebuild= (Phobos 0.6): the lost
			// yard is seen as gamemd sees it.
			int place = Library::Points ? Library::Delta6::Plain_Next_Buildable_Index(Base)
				: Base.NextBuildableIndex(-1); // 0x42EB50
			if (place == 0) {
				All_To_Hunt(); // IHouse slot 14
				return false;
			}
			if (place == -1) {
				if (nodes.Capacity < 2) {
					All_To_Hunt();
					return false;
				}
				place = 1;
			}
			DynamicVectorClass<BuildingTypeClass *> const & list = goal == Goal::Factory ? rules.BuildWeapons : rules.BuildRefinery;
			int const typeIndex = FirstBuildableFromArray(list)->ArrayIndex; // +0xDF8
			InsertBaseNode(nodes, BaseNodeClass{typeIndex, CellStruct{0, 0}, false, 0}, place - 1);
			if (goal == Goal::Factory) {
				// Quirk kept: later nodes are dropped when their type is
				// both the first of BuildRefinery and this war factory's
				// (only one type in both lists ever matches).
				// BuildRefinery's first entry is read unchecked: through
				// null for an empty list (a fault).
				for (int j = nodes.Count - 1; j > place; --j) {
					bool listed = true;
					if constexpr (Fixes::Enabled) {
						// FIX HouseRaiseMoneyNoRefineryEntry: the executable
						// reads BuildRefinery's first entry unchecked, through
						// null for an empty list (a fault); this matches
						// nothing then.
						listed = rules.BuildRefinery.Count > 0;
					}
					if (listed && nodes.Items[j].BuildingTypeIndex == rules.BuildRefinery.Items[0]->ArrayIndex
						&& nodes.Items[j].BuildingTypeIndex == typeIndex) {
						nodes.RemoveItem(j); // inlined
					}
				}
			}
			AIState_1E4 = 1;
			AI_BaseConstructionUpdate(); // 0x4FE3E0
		}
	}

	// Quirk kept: a house whose selling stopped at the first node (or
	// ran out of nodes) sends everything hunting, even with the money
	// raised.
	if (index > 0) {
		return false;
	}
	All_To_Hunt(); // IHouse slot 14
	return false;
}

// gamemd 0x4FD500 HouseClass::AI_Think() (?)
int HouseClass::AI_Think()
{
	SessionClass const & session = SessionClass::Instance;

	// Without an enemy, once Unknown_Timer_5640 has run out (its time
	// left, inlined), a computer house in a multiplayer game (not of a
	// MultiplayPassive country) with a base position (BaseCenter, else
	// BaseSpawnCell) whose cell has a position picks one. Quirk kept: the
	// distance to each candidate is measured from this house's own base
	// again, so every candidate is 0 away and the first house of the
	// array that is not this one, not passive and not defeated is chosen.
	// LIBRARY Delta6 (Phobos 0.5's fixes): each candidate is measured from
	// its own base, and an ally is not one (gamemd's pick may be an ally:
	// the anger goes to a friend and no enemy is ever found).
	if (Unknown_Timer_5640.GetTimeLeft() == 0 && EnemyHouseIndex == -1 // +0x5640, +0x5600
		&& session.GameMode != 0 && !Type->MultiplayPassive) { // 0xA8B238; +0x1A6
		auto baseCell = [this] {
			// CellStruct::operator== against the zero cell (0xA8EF98)
			return (BaseCenter.X == 0 && BaseCenter.Y == 0) ? BaseSpawnCell : BaseCenter; // +0x5494, +0x5490
		};
		CellStruct const base = baseCell();
		if (!(base.X == 0 && base.Y == 0)) {
			CoordStruct here;
			MapClass::Instance.GetCellAt(base)->GetCoords(&here); // 0x5657A0; slot 18
			if (!(here.X == 0 && here.Y == 0 && here.Z == 0)) { // the zero position at 0xA8EFF8
				HouseClass * nearest = nullptr;
				int best = 0x7FFFFFFF;
				for (int i = 0; i < HouseClass::ArrayCount; ++i) { // 0xA8022C, 0xA80238
					HouseClass * const house = HouseClass::ArrayItems[i];
					if (house == this || house->Type->MultiplayPassive || house->Defeated) { // +0x1F5
						continue;
					}
					bool const fixed = Library::Points && Library::Delta6::In_Series();
					if (fixed && IsAlliedWith(house)) {
						continue;
					}
					CellStruct const cell = fixed
						? ((house->BaseCenter.X == 0 && house->BaseCenter.Y == 0) ? house->BaseSpawnCell : house->BaseCenter)
						: baseCell();
					CoordStruct there{0, 0, 0};
					if (!(cell.X == 0 && cell.Y == 0)) {
						MapClass::Instance.GetCellAt(cell)->GetCoords(&there);
					}
					// The squares summed on the x87 (x, z, y) and stored
					// as a double: exact for any map's coordinates.
					double const dx = static_cast<double>(there.X - here.X);
					double const dy = static_cast<double>(there.Y - here.Y);
					double const dz = static_cast<double>(there.Z - here.Z);
					int const distance = FPU::Ftol(Math::sqrt(dx * dx + dz * dz + dy * dy)); // 0x4CAC40; _ftol
					if (distance < best) {
						nearest = house;
						best = distance;
					}
				}
				if (nearest != nullptr) {
					UpdateAngerNodes(1, nearest); // 0x504790
				}
			}
		}
	}

	// A defeated enemy is forgiven its anger and forgotten.
	if (EnemyHouseIndex != -1) {
		HouseClass * const enemy = HouseClass::ArrayItems[EnemyHouseIndex];
		if (enemy->Defeated) {
			for (int i = 0; i < AngerNodes.Count; ++i) { // +0x5614, +0x5608
				if (AngerNodes.Items[i].House == enemy) {
					UpdateAngerNodes(-AngerNodes.Items[i].AngerLevel, enemy);
					break;
				}
			}
			EnemyHouseIndex = -1;
		}
	}

	// LIBRARY Delta4 AISuperWeaponDelay= (Phobos 0.4): on a timer of their
	// own in HouseClass::Update.
	if ((session.GameMode != 0 || IQLevel2 >= RulesClass::Instance->IQSuperWeapons) // +0x24C; +0x1438
		&& !(Library::Points && Library::Delta4::AI_Super_Delay_Set())) {
		AI_TryFireSW(); // 0x5098F0
	}

	// AIMode (+0x250): 4 sells everything and hunts; otherwise 0 and 1
	// follow the money (below 25 credits: 1), and 3 lasts while the house
	// was attacked (LATime) within the last 900 frames.
	if (AIMode == 4) {
		Fire_Sale();   // IHouse slot 13
		All_To_Hunt(); // IHouse slot 14
	} else {
		if (AIMode == 0 && Available_Money() < 25) {
			AIMode = 1;
		}
		if (AIMode == 1 && Available_Money() >= 25) {
			AIMode = 0;
		}
		bool stay = false;
		if (AIMode == 3) {
			if (LATime + 900 < Unsorted::CurrentFrame) { // +0x54D8
				AIMode = 0;
			}
			stay = AIMode == 3;
		}
		if (!stay && LATime + 900 > Unsorted::CurrentFrame) {
			AIMode = 3;
		}
	}

	// In a multiplayer game, two urgencies: a fire sale (4 when the house
	// has no building on the map, alive, with a Factory; never in mode 3)
	// and raising money (CheckRaiseMoney, 0 or 1); acted on from the
	// highest level down, the fire sale first within a level.
	if (session.GameMode != 0) {
		int urgency[2] = {0, 0};
		if (AIMode != 3) {
			urgency[0] = 4;
			for (int i = 0; i < Buildings.Count; ++i) { // +0x78, +0x6C
				BuildingClass const * const building = Buildings.Items[i];
				if (building != nullptr && building->IsAlive && !building->InLimbo // +0x90, +0x81
					&& building->Type->Factory != AbstractType::None) { // +0xEB8
					urgency[0] = 0;
					break;
				}
			}
		}
		urgency[1] = CheckRaiseMoney(); // 0x4FD9A0
		for (int level = 4; level >= 1; --level) {
			for (int which = 0; which < 2; ++which) {
				if (urgency[which] != level) {
					continue;
				}
				if (which == 0) {
					if (level == 4) {
						// LIBRARY Delta4 [General] AIFireSale=,
						// AIFireSaleDelay=, AIAllToHunt= (Phobos 0.4).
						if (!(Library::Points && Library::Delta4::Last_Legs(this))) {
							Fire_Sale();
							All_To_Hunt();
						}
					}
				} else {
					AI_RaiseMoney(level); // 0x4FDD10
				}
			}
		}
	}

	return ScenarioClass::Instance->Random.RandomRanged(1, 7) + 105; // 0xA8B230 +0x218
}
