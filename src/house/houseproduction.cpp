// HouseClass: production lines, superweapons, build limits, selling walls.

#include "house/houseclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/gamma12.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"

#include <new>

// gamemd 0x509140 HouseClass::Update_FactoriesQueues(AbstractType, bool, BuildCat)
void HouseClass::Update_FactoriesQueues(AbstractType kind, bool naval, int buildCat)
{
	FactoryClass * factory;
	switch (kind) {
	case AbstractType::AircraftType:
		factory = Primary_ForAircraft; // +0x53AC
		break;
	case AbstractType::BuildingType:
		factory = buildCat == 5 ? Primary_ForDefenses : Primary_ForBuildings; // +0x53CC, +0x53BC
		break;
	case AbstractType::InfantryType:
		factory = Primary_ForInfantry; // +0x53B0
		break;
	case AbstractType::UnitType:
		factory = naval ? Primary_ForShips : Primary_ForVehicles; // +0x53B8, +0x53B4
		break;
	default:
		return;
	}
	if (factory == nullptr) {
		return;
	}

	// Orders the house can no longer build (no factory for them, occupied
	// ones counting, power not asked) leave the queue, from the last.
	for (int i = factory->QueuedObjects.Count - 1; i >= 0; --i) { // +0x50
		if (factory->QueuedObjects.Items[i]->FindFactory(true, false, true, this) != nullptr) { // slot 37
			continue;
		}
		// RemoveItem in line.
		if (i < factory->QueuedObjects.Count) {
			--factory->QueuedObjects.Count;
			for (int j = i; j < factory->QueuedObjects.Count; ++j) {
				factory->QueuedObjects.Items[j] = factory->QueuedObjects.Items[j + 1];
			}
		}
	}

	if (factory->Object != nullptr) { // +0x58
		if (factory->Object->GetTechnoType()->FindFactory(true, false, true, this) == nullptr) {
			// Nothing can build it any more: given up, and the next order
			// started.
			factory->AbandonProduction();
			factory->StartProduction();
		} else if (factory->Object->GetTechnoType()->FindFactory(true, true, true, this) == nullptr) {
			// Only for want of power: put on hold.
			factory->Suspend(false);
			if (CurrentPlayer == this) { // 0xA83D4C
				TabClass::Instance.RepaintSidebar(SidebarClass::GetObjectTabIdx(kind, buildCat, naval));
			}
		} else if (factory->IsSuspended && !factory->IsManual) { // +0x70, +0x71
			factory->Unsuspend(false);
		}
	}

	if (factory->Object == nullptr && factory->QueuedObjects.Count == 0) {
		// Slot 8 with 1: the deleting destructor.
		delete factory;
	}
}

// gamemd 0x4FA350 HouseClass::Begin_Production(AbstractType, int, bool, bool)
// (Ghidra's FUN_004FA350; the name is the one its log lines use. From the
// disassembly: the pseudocode loses the parameters.)
int HouseClass::Begin_Production(AbstractType kind, int index, bool naval, bool queued)
{
	// The four switches of the original go through one table: Unit and
	// UnitType, Aircraft and AircraftType, Building and BuildingType,
	// Infantry and InfantryType; anything else is no line.
	enum Line { Vehicles, Aircraft, Buildings, Infantry, None };
	Line line;
	switch (kind) {
	case AbstractType::Unit:
	case AbstractType::UnitType:
		line = Vehicles;
		break;
	case AbstractType::Aircraft:
	case AbstractType::AircraftType:
		line = Aircraft;
		break;
	case AbstractType::Building:
	case AbstractType::BuildingType:
		line = Buildings;
		break;
	case AbstractType::Infantry:
	case AbstractType::InfantryType:
		line = Infantry;
		break;
	default:
		line = None;
		break;
	}

	int buildCat = 0;
	if (index >= 0) {
		TechnoTypeClass * const found = TechnoTypeClass::GetByTypeAndIndex(kind, index); // 0x48DCD0
		if (kind == AbstractType::Building || kind == AbstractType::BuildingType) {
			buildCat = static_cast<BuildingTypeClass const *>(found)->BuildCat; // +0xE08
		}
	}
	FactoryClass ** slot = nullptr;
	bool wasFlagged = false;
	switch (line) {
	case Vehicles:
		slot = naval ? &Primary_ForShips : &Primary_ForVehicles;        // +0x53B8, +0x53B4
		wasFlagged = (naval ? ShipType_53D3 : VehicleType_53D2) != 0;   // +0x53D3, +0x53D2
		break;
	case Aircraft:
		slot = &Primary_ForAircraft;         // +0x53AC
		wasFlagged = AircraftType_53D0 != 0; // +0x53D0
		break;
	case Buildings:
		slot = buildCat == 5 ? &Primary_ForDefenses : &Primary_ForBuildings;      // +0x53CC, +0x53BC
		wasFlagged = (buildCat == 5 ? DefenseType_53D8 : BuildingType_53D4) != 0; // +0x53D8, +0x53D4
		break;
	case Infantry:
		slot = &Primary_ForInfantry;         // +0x53B0
		wasFlagged = InfantryType_53D1 != 0; // +0x53D1
		break;
	case None:
		break;
	}
	SetFactoryKindFlag(kind, naval, buildCat, false); // 0x5007A0

	// The type is looked up again, whatever the index.
	TechnoTypeClass * const type = TechnoTypeClass::GetByTypeAndIndex(kind, index);
	bool hold = false;
	if (type->FindFactory(false, true, true, this) == nullptr) { // slot 37
		if (!queued || type->FindFactory(true, false, true, this) == nullptr) {
			// (Log: "Request to Begin_Production of '%s' was rejected.
			// No-one can build.")
			return 3;
		}
		hold = true;
	}

	FactoryClass * factory = slot != nullptr ? *slot : nullptr;
	if (factory == nullptr) {
		factory = new (std::nothrow) FactoryClass; // operator new(0x74) and 0x4C98B0
		if (factory == nullptr) {
			// (Log: "... Unable to create factory")
			return 3;
		}
	}
	// Quirk kept: a line made just above for another kind of refusal is
	// not freed; it cannot happen here, since a new line has no rate.
	if (factory->Production.Rate != 0 && !factory->IsSuspended && kind == AbstractType::BuildingType) { // +0x38, +0x70
		// (Log: "... Cannot queue buildings.")
		return 3;
	}
	if (slot != nullptr) {
		*slot = factory;
	}

	bool sameOnHold = false;
	if (factory->IsSuspended && factory->Object != nullptr && factory->Object->GetTechnoType() == type) { // +0x58; slot 33
		sameOnHold = true;
	} else if (!factory->DemandProduction(type, this, queued)) {
		// (Log: "... Factory demand failed"; and the line's state when it
		// is empty.)
		if (factory->QueuedObjects.Count == 0 && factory->Object == nullptr) { // +0x50
			delete factory; // slot 8 with 1
			if (slot != nullptr) {
				*slot = nullptr;
			}
		}
		return 3;
	}

	if (factory->QueuedObjects.Count != 0 && !queued && !sameOnHold) {
		TabClass::Instance.RepaintSidebar(SidebarClass::GetObjectTabIdx(kind, index, 0)); // the Map object 0x87F7E8
		return 0;
	}

	bool const wasSuspended = factory->IsSuspended;
	factory->Unsuspend(hold);
	if (!wasSuspended && SessionClass::Instance.GameMode != 0 && IsHumanPlayer) { // 0xA8B238; +0x1EC
		// The order travelled MaxAhead frames: the stage starts that far
		// along. (The object is read unchecked.)
		int const buildSpeed = factory->Object->GetTechnoType()->GetBuildSpeed(); // type slot 34
		unsigned const frames = static_cast<unsigned>(Game::Network::MaxAhead * Game::Network::RequestedFPS) / 60u; // 0xA8B550, 0xA8B558
		// FIX HouseBeginProductionZeroSpeed: the executable divides by a
		// build speed of 0 (an integer divide error); this leaves the stage
		// alone then.
		if (!Fixes::Enabled || buildSpeed != 0) {
			int progress = static_cast<int>(frames * 54u) / buildSpeed;
			if (progress >= 0x35) {
				progress = 0x35;
			}
			if (wasFlagged) {
				factory->Production.Value = progress; // +0x24
			}
		}
	}
	if (CurrentPlayer == this) { // 0xA83D4C
		TabClass::Instance.SetCameoFactory(factory, kind, index);
	}
	return 0;
}

// gamemd 0x4FA910 HouseClass::Suspend_Production(AbstractType, int, bool) (?)
int HouseClass::Suspend_Production(AbstractType kind, int index, bool naval)
{
	int buildCat = 0;
	if (index >= 0) {
		TechnoTypeClass * const type = TechnoTypeClass::GetByTypeAndIndex(kind, index); // 0x48DCD0
		if (kind == AbstractType::Building || kind == AbstractType::BuildingType) {
			// The executable reads the BuildCat of whatever came back.
			// FIX HouseProductionNullType
			if (!Fixes::Enabled || type != nullptr) {
				buildCat = static_cast<BuildingTypeClass *>(type)->BuildCat; // +0xE08
			}
		}
	}
	FactoryClass * factory = nullptr;
	switch (kind) {
	case AbstractType::Unit:
	case AbstractType::UnitType:
		factory = naval ? Primary_ForShips : Primary_ForVehicles; // +0x53B8, +0x53B4
		break;
	case AbstractType::Aircraft:
	case AbstractType::AircraftType:
		factory = Primary_ForAircraft; // +0x53AC
		break;
	case AbstractType::Building:
	case AbstractType::BuildingType:
		factory = buildCat == 5 ? Primary_ForDefenses : Primary_ForBuildings; // +0x53CC, +0x53BC
		break;
	case AbstractType::Infantry:
	case AbstractType::InfantryType:
		factory = Primary_ForInfantry; // +0x53B0
		break;
	default:
		return 3;
	}
	if (factory == nullptr) {
		return 3;
	}
	factory->Suspend(true); // 0x4C9E60
	if (CurrentPlayer == this) { // 0xA83D4C
		TabClass::Instance.RepaintSidebar(SidebarClass::GetObjectTabIdx(kind, index, 0)); // 0x6ABC60, 0x6A60A0
	}
	return 0;
}

// gamemd 0x4FAA10 HouseClass::AbandonProduction(AbstractType, int, bool, bool) (?)
int HouseClass::AbandonProduction(AbstractType kind, int index, bool naval, bool all)
{
	int buildCat = 0;
	if (index >= 0) {
		// The type is looked up for every kind; only a building's is read.
		TechnoTypeClass * const type = TechnoTypeClass::GetByTypeAndIndex(kind, index); // 0x48DCD0
		if (kind == AbstractType::Building || kind == AbstractType::BuildingType) {
			// FIX HouseProductionNullType
			if (!Fixes::Enabled || type != nullptr) {
				buildCat = static_cast<BuildingTypeClass *>(type)->BuildCat; // +0xE08
			}
		}
	}
	FactoryClass * factory = nullptr;
	switch (kind) {
	case AbstractType::Unit:
	case AbstractType::UnitType:
		factory = naval ? Primary_ForShips : Primary_ForVehicles; // +0x53B8, +0x53B4
		break;
	case AbstractType::Aircraft:
	case AbstractType::AircraftType:
		factory = Primary_ForAircraft; // +0x53AC
		break;
	case AbstractType::Building:
	case AbstractType::BuildingType:
		factory = buildCat == 5 ? Primary_ForDefenses : Primary_ForBuildings; // +0x53CC, +0x53BC
		break;
	case AbstractType::Infantry:
	case AbstractType::InfantryType:
		factory = Primary_ForInfantry; // +0x53B0
		break;
	default:
		return 3;
	}
	if (factory == nullptr) {
		return 3;
	}

	bool checkObject = true;
	if (factory->QueuedObjects.Count > 0 && index >= 0) { // +0x50
		if (buildCat == 0) {
			TechnoTypeClass * const type = TechnoTypeClass::GetByTypeAndIndex(kind, index);
			bool const removed = factory->RemoveOneFromQueue(type); // 0x4CA620
			if (all && removed) {
				while (factory->RemoveOneFromQueue(type)) {
				}
			}
			if (removed) {
				TabClass::Instance.RepaintSidebar(SidebarClass::GetObjectTabIdx(kind, index, 0)); // 0x6ABC60, 0x6A60A0
				if (!all) {
					return 0;
				}
			}
		} else if (factory->Object == nullptr) { // +0x58
			// A defense with nothing in production: the object is not asked.
			checkObject = false;
		}
	} else if (buildCat != 0 && factory->Object == nullptr) {
		checkObject = false;
	}
	if (checkObject && index != -1) {
		if (factory->Object == nullptr) {
			return 0;
		}
		// Slots 34 and 16: the object's type and its index.
		if (index != factory->Object->GetTechnoType()->GetArrayIndex()) {
			return 0;
		}
	}

	if (CurrentPlayer == this) { // 0xA83D4C
		TabClass::Instance.AbandonCameo(kind, index, factory); // 0x6ABAD0
		if (kind == AbstractType::BuildingType || kind == AbstractType::Building) {
			// The display's part of the same object (0x87F7E8).
			DisplayClass::Instance.CurrentBuilding = nullptr;              // +0x11A4
			DisplayClass::Instance.CurrentBuildingType = nullptr;          // +0x11A8
			DisplayClass::Instance.CurrentBuildingOwnerArrayIndex = -1;    // +0x11AC
			DisplayClass::Instance.SetActiveFoundation(nullptr);           // 0x4A8BF0
		}
	}
	factory->AbandonProduction(); // 0x4C9FF0
	if (factory->QueuedObjects.Count != 0) {
		factory->StartProduction(); // 0x4CA5A0
		return 0;
	}
	// The line is done: the house forgets it and it is deleted (slot 8).
	switch (kind) {
	case AbstractType::Unit:
	case AbstractType::UnitType:
		if (naval) {
			Primary_ForShips = nullptr;
		} else {
			Primary_ForVehicles = nullptr;
		}
		break;
	case AbstractType::Aircraft:
	case AbstractType::AircraftType:
		Primary_ForAircraft = nullptr;
		break;
	case AbstractType::Building:
	case AbstractType::BuildingType:
		if (buildCat == 5) {
			Primary_ForDefenses = nullptr;
		} else {
			Primary_ForBuildings = nullptr;
		}
		break;
	case AbstractType::Infantry:
	case AbstractType::InfantryType:
		Primary_ForInfantry = nullptr;
		break;
	default:
		break;
	}
	delete factory;
	return 0;
}

// gamemd 0x50B1D0 HouseClass::AISupers()
void HouseClass::AISupers()
{
	if (Defeated) { // +0x1F5
		return;
	}
	for (int index = 0; index < Supers.Count; ++index) { // +0x264
		SuperClass * const super = Supers.Items[index]; // +0x258
		// Only a superweapon the house has not got yet, or a one-time one.
		if (super->IsPresent && !super->IsOneTime) { // +0x6D, +0x6E
			continue;
		}

		// A building on the map that gives it: through an upgrade's type,
		// or as its own first or second active superweapon. From the last
		// building.
		bool given = false;
		for (int i = Buildings.Count - 1; i >= 0; --i) { // +0x78
			BuildingClass * const building = Buildings.Items[i];
			if (!building->IsAlive || building->InLimbo) { // +0x90, +0x81
				// LIBRARY Delta3 LimboDelivery (Phobos 0.3): a delivered
				// building gives its superweapons.
				if (!(Library::Points && Library::Delta3::Limbo_Delivered(building))) {
					continue;
				}
			}
			for (BuildingTypeClass const * upgrade : building->Upgrades) { // +0x5EC, three
				if (upgrade != nullptr && (upgrade->SuperWeapon == index || upgrade->SuperWeapon2 == index)) { // +0x16F0, +0x16F4
					given = true;
					break;
				}
			}
			if (building->FirstActiveSWIdx() == index || building->SecondActiveSWIdx() == index) {
				given = true;
				break;
			}
			if (given) {
				break;
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma7 (Ares 0.9): SuperWeapons= lists, an upgrade's
			// AuxBuilding= and the SW.* availability keys.
			given = Library::Gamma7::Super_Given(this, index, given, nullptr);
		}

		SuperClass * const granted = Supers.Items[index];
		// LIBRARY Gamma6 (Ares 0.8): campaigns keep their super weapons.
		if (granted->Type->DisableableFromShell && !(Library::Points ? Library::Gamma6::Super_Weapons_Allowed() || Library::Beta4::Campaign_Super_Weapons() : Unsorted::SWAllowed)) { // type +0xE7; 0xA8B263
			continue;
		}
		if (!given) {
			continue;
		}

		// On hold when the house is short of power (output below drain;
		// the quotient through the x87 as GetPowerPercentage has it).
		int const output = PowerOutput; // +0x53A4
		int const drain = PowerDrain;   // +0x53A8
		bool lowPower = false;
		if (output < drain && drain != 0) {
			lowPower = output == 0
				|| FPU::Chop_Divide(static_cast<double>(output), static_cast<double>(drain)) < 1.0; // 0x7E1718
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma12 SW.InitialReady=, SW.VirtualCharge= (Ares 3.0).
			Library::Gamma12::Before_Grant(granted);
		}
		granted->Grant(false, this == CurrentPlayer, lowPower); // 0x6CB560
		if constexpr (Library::Points) {
			Library::Gamma12::Granted(granted, this == CurrentPlayer);
		}

		if (this == CurrentPlayer) {
			TabClass::Instance.AddCameo(AbstractType::Special, index); // 0x6A6300; the answer is dropped
			int const typeIndex = Supers.Items[index]->Type->GetArrayIndex(); // slot 16
			TabClass::Instance.RepaintSidebar(SidebarClass::GetObjectTabIdx(AbstractType::Super, typeIndex, 0));
		}
	}
}

// gamemd 0x50B370 HouseClass::IsAtBuildLimit(TechnoTypeClass *) (?)
bool HouseClass::IsAtBuildLimit(TechnoTypeClass * type)
{
	if (type == nullptr) {
		return true;
	}
	bool const naval = type->Naval; // +0xCCE

	// The production line of the kind (an object's kind or its type's),
	// and how many of the type it holds.
	FactoryClass * factory = nullptr;
	switch (type->WhatAmI()) {
	case AbstractType::Unit:
	case AbstractType::UnitType:
		factory = naval ? Primary_ForShips : Primary_ForVehicles; // +0x53B8, +0x53B4
		break;
	case AbstractType::Aircraft:
	case AbstractType::AircraftType:
		factory = Primary_ForAircraft; // +0x53AC
		break;
	case AbstractType::Building:
	case AbstractType::BuildingType:
		factory = Primary_ForBuildings; // +0x53BC
		break;
	case AbstractType::Infantry:
	case AbstractType::InfantryType:
		factory = Primary_ForInfantry; // +0x53B0
		break;
	default:
		break;
	}
	int inProduction = 0;
	if (factory != nullptr) {
		inProduction = factory->CountTotal(type);
		if constexpr (Library::Points) {
			// LIBRARY Gamma6 BuildLimit (Ares 0.6): the vehicle or soldier
			// in the factory counted once.
			inProduction -= Library::Gamma6::Counted_Twice(factory, type);
		}
	}

	// The rule shared by aircraft, buildings and vehicles. A limit of zero
	// or below counts what the factories ever produced against its
	// magnitude; a limit above zero what the house owns.
	auto const limited = [&](CounterClass & produced, CounterClass & owned) {
		int const limit = type->BuildLimit; // +0x3B8
		if (limit <= 0) {
			int const magnitude = limit < 0 ? -limit : limit;
			return produced.GetItemCount(type->GetArrayIndex()) + inProduction >= magnitude;
		}
		return owned.GetItemCount(type->GetArrayIndex()) + inProduction >= type->BuildLimit;
	};

	switch (type->WhatAmI()) {
	case AbstractType::AircraftType: {
		if (static_cast<AircraftTypeClass const *>(type)->AirportBound) { // +0xE0D
			// An aircraft that needs a dock: every PadAircraft type the
			// house has active or on order, against its docks.
			RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
			int active = 0;
			int ordered = 0;
			for (int i = 0; i < rules->PadAircraft.Count; ++i) { // +0xB68
				active += ActiveAircraftTypes.GetItemCount(rules->PadAircraft.Items[i]->GetArrayIndex()); // +0x558C
				if (factory != nullptr) {
					ordered += factory->CountTotal(rules->PadAircraft.Items[i]);
				}
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma7 (Ares 0.A): BuildLimit= as well.
				if (Library::Gamma7::Airport_Build_Limit()
					&& limited(FactoryProducedAircraftTypes, OwnedAircraftTypes)) {
					return true;
				}
			}
			return ordered + active >= AirportDocks; // +0x2D4
		}
		return limited(FactoryProducedAircraftTypes, OwnedAircraftTypes); // +0x55DC, +0x553C
	}
	case AbstractType::BuildingType:
		return limited(FactoryProducedBuildingTypes, OwnedBuildingTypes); // +0x55A0, +0x5500
	case AbstractType::UnitType:
		return limited(FactoryProducedUnitTypes, OwnedUnitTypes); // +0x55B4, +0x5514
	case AbstractType::InfantryType: {
		// Infantry: a limit of zero or below that the factories have not
		// reached goes on to the owned count, which then answers "not at
		// the limit" for it.
		if (type->BuildLimit <= 0) {
			int const limit = type->BuildLimit;
			int const magnitude = limit < 0 ? -limit : limit;
			if (FactoryProducedInfantryTypes.GetItemCount(type->GetArrayIndex()) + inProduction >= magnitude) { // +0x55C8
				return true;
			}
		}
		int owned = OwnedInfantryTypes.GetItemCount(type->GetArrayIndex()); // +0x5528
		if (static_cast<InfantryTypeClass const *>(type)->VehicleThief) { // +0xEC6
			// Hijackers inside the house's vehicles count too.
			for (int i = 0; i < UnitClass::Array.Count; ++i) { // 0x8B4118
				UnitClass const * const unit = UnitClass::Array.Items[i]; // 0x8B410C
				if (unit->Owner == this && unit->HijackerInfantryType == type->GetArrayIndex()) { // +0x21C, +0x338
					++owned;
				}
			}
		}
		if (type->BuildLimit <= 0) {
			return false;
		}
		return owned + inProduction >= type->BuildLimit;
	}
	default:
		return false;
	}
}

// gamemd 0x4FCE80 HouseClass::SellWall(CellStruct&, bool)
void HouseClass::SellWall(CellStruct const & cell, bool silent)
{
	if (cell.X == 0 && cell.Y == 0) { // the zero cell at 0xA8EF98
		return;
	}
	CellClass const * const at = MapClass::Instance.GetCellAt(cell);
	int const overlay = at->OverlayTypeIndex; // +0x44
	if (overlay == -1) {
		return;
	}
	int const owner = at->WallOwnerIndex; // +0x50
	if (owner == -1) {
		return;
	}
	// Quirk kept: the test is on the wall's owner (IsControlledByHuman in
	// line), not on whether the wall is this house's.
	if (!ArrayItems[owner]->IsControlledByHuman()) { // 0xA8022C
		return;
	}
	OverlayTypeClass const * const type = OverlayTypeClass::ArrayItems[overlay]; // 0xA83D84
	if (!type->Wall) { // +0x2A8
		return;
	}
	// The building type that turns into this overlay.
	BuildingTypeClass * wall = nullptr;
	bool listed = false;
	for (int i = 0; i < BuildingTypeClass::ArrayCount; ++i) { // 0xA83C78
		if (BuildingTypeClass::ArrayItems[i]->ToOverlay == type) { // 0xA83C6C; +0xE54
			wall = BuildingTypeClass::ArrayItems[i];
			listed = true;
			break;
		}
	}
	if (!listed || wall == nullptr || wall->Unsellable) { // +0x1579
		return;
	}
	if (CurrentPlayer == this && !silent) { // 0xA83D4C
		// LIBRARY Delta3 SellSound= (Phobos 0.3): the wall type's.
		VocClass::PlayGlobal(Library::Points ? Library::Delta3::Sell_Sound(wall, RulesClass::Instance->SellSound)
			: RulesClass::Instance->SellSound, 0x2000, 1.0f, nullptr); // +0x6A4; panning 0x2000, full volume
	}
	// Quirk kept: the wall's cost for this house is asked (type slot 33)
	// and the answer dropped; nothing is refunded here.
	wall->GetActualCost(this);

	MapClass::Instance.GetCellAt(cell)->OverlayTypeIndex = -1;
	MapClass::Instance.GetCellAt(cell)->OverlayData = 0; // +0x11E
	MapClass::Instance.GetCellAt(cell)->WallOwnerIndex = -1;
	MapClass::Instance.GetCellAt(cell)->RecalcAttributes(-1);
	MapClass::Instance.GetCellAt(cell)->UpdateWallConnections(false);
	RadarClass::Instance.QueueCell(&cell);
	TechnoClass::BecomeUntargetable(MapClass::Instance.GetCellAt(cell));
	MapClass::Instance.ResetZones(cell);
	MapClass::Instance.RecalculateSubZones(cell);
}

// gamemd 0x509700 HouseClass::UpdateAIState(AbstractType) (?)
void HouseClass::UpdateAIState(AbstractType kind)
{
	if (IsControlledByHuman() || SessionClass::Instance.GameMode == 0) { // inline; 0xA8B238
		return;
	}
	int const cutoff = RulesClass::Instance->AIAlternateProductionCreditCutoff; // +0x1300
	bool const building = kind == AbstractType::Building;
	// Available_Money through the IHouse interface (+0x24, slot 6).
	switch (AIState_1E4) { // +0x1E4; the jump table at 0x5098DC
	case 0:
		if (Available_Money() < cutoff) {
			AIState_1E4 = building ? 2 : 1;
		}
		return;
	case 1:
		if (Available_Money() >= cutoff) {
			AIState_1E4 = 0;
		} else if (building) {
			AIState_1E4 = 2;
		}
		return;
	case 2: {
		if (Available_Money() >= cutoff) {
			AIState_1E4 = 0;
			return;
		}
		// Whether the house has a barracks and a war factory of the rules'
		// lists (each count asked until one is found).
		RulesClass const & rules = *RulesClass::Instance;
		bool barracks = false;
		for (int i = 0; i < rules.BuildBarracks.Count; ++i) { // +0x910
			barracks = barracks || ActiveBuildingTypes.GetItemCount(rules.BuildBarracks.Items[i]->ArrayIndex) > 0; // +0x5550; 0x49FAE0
		}
		bool weapons = false;
		for (int i = 0; i < rules.BuildWeapons.Count; ++i) { // +0x948
			weapons = weapons || ActiveBuildingTypes.GetItemCount(rules.BuildWeapons.Items[i]->ArrayIndex) > 0;
		}
		// With both and enough power, a coin toss (the scenario's random
		// numbers, drawn only then) may keep the state.
		if (weapons && barracks && PowerDrain <= PowerOutput // +0x53A8, +0x53A4
			&& ScenarioClass::Instance->Random.RandomRanged(0, 1) != 0) { // +0x218; 0x65C7E0
			return;
		}
		if (!building) {
			AIState_1E4 = 1;
		}
		return;
	}
	case 3:
		if (Available_Money() > cutoff) {
			AIState_1E4 = 0;
		}
		return;
	default:
		return;
	}
}
