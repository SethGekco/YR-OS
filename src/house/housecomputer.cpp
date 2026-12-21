// HouseClass: a human house handed to the computer (wave 19b, middle range).

#include "house/houseclass.h"

#include "base/baseclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"

#include <cstring>

namespace {

// The cell of a position: each lepton coordinate divided by 256 toward
// zero (cdq, and 0xFF, sar 8).
CellStruct Cell_Of(CoordStruct const & at)
{
	return CellStruct{static_cast<short>(at.X / 256), static_cast<short>(at.Y / 256)};
}

} // namespace

// gamemd 0x50A5C0 HouseClass::Become_Computer() (?)
void HouseClass::Become_Computer()
{
	// IsControlledByHuman (0x50B730) inlined.
	bool const human = SessionClass::Instance.GameMode != 0 // 0xA8B238
		? IsHumanPlayer                                     // +0x1EC
		: (IsHumanPlayer || IsInPlayerControl);             // +0x1ED
	if (!human) {
		return;
	}
	IsHumanPlayer = false;
	IsInPlayerControl = false;
	IQLevel2 = RulesClass::Instance->MaxIQLevels; // +0x1434 into +0x24C

	// "Computer" (0x824FD8) through a buffer (strncpy of 20, the 21st byte
	// cleared) into PlainName's 21 bytes.
	char name[0x15];
	std::strncpy(name, "Computer", 0x14);
	name[0x14] = 0;
	std::memcpy(PlainName, name, 21); // +0x15FF4
	// wcscpy (0x7CA489) of TXT_COMPUTER (0x824FC8; the source file
	// "D:\ra2mdpost\House.CPP" 0x824724, line 0x35B0): a text over 20
	// characters copies on into ColorSchemeIndex and what follows.
	WideChar const * const text = StringTable::LoadString("TXT_COMPUTER", nullptr, "D:\\ra2mdpost\\House.CPP", 0x35B0);
	if constexpr (Fixes::Enabled) {
		// FIX HouseComputerNameUnbounded: the executable copies the text
		// unbounded, past the 21 units into ColorSchemeIndex and what
		// follows; this copies at most 20 characters and the terminator
		// (as the fix HouseUINameUnbounded in the constructor).
		int length = 0;
		while (length < 20 && text[length] != 0) {
			UIName[length] = text[length]; // +0x1602A
			++length;
		}
		UIName[length] = 0;
	} else {
		WideChar * const target = UIName; // +0x1602A
		for (int i = 0; (target[i] = text[i]) != 0; ++i) {
		}
	}

	// The house's production lines, from the last: suspended, given up and
	// deleted (slot 8 with 1). The entry is read again for each step.
	for (int i = FactoryClass::Array.Count - 1; i >= 0; --i) { // 0xA83E40
		if (FactoryClass::Array.Items[i]->Owner != this) { // 0xA83E34; +0x6C
			continue;
		}
		FactoryClass::Array.Items[i]->Suspend(true);    // 0x4C9E60
		FactoryClass::Array.Items[i]->AbandonProduction(); // 0x4C9FF0
		FactoryClass * const factory = FactoryClass::Array.Items[i];
		if (factory != nullptr) {
			delete factory;
		}
	}
	AssignHandicap(2 - AIDifficulty); // +0x184; 0x4F6EC0

	// The construction yard: from the last building, the first of a
	// BuildConst type (the rules' count read once) not in limbo.
	int const yardTypes = RulesClass::Instance->BuildConst.Count; // +0x8BC
	BuildingClass * yard = nullptr;
	for (int i = Buildings.Count - 1; i >= 0 && yard == nullptr; --i) { // +0x78
		BuildingClass * const building = Buildings.Items[i]; // +0x6C
		for (int k = 0; k < yardTypes; ++k) {
			if (RulesClass::Instance->BuildConst.Items[k] == building->Type) { // +0x8B0; +0x520
				if (!building->InLimbo) { // +0x81
					yard = building;
				}
				break;
			}
		}
	}
	if (yard == nullptr) {
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 [AI] AIBiasSpawnCell= (Phobos 0.5): the yard
		// nearest the house's start position.
		yard = Library::Delta6::Base_Yard(this, yard);
	}
	CellStruct const cell = Cell_Of(yard->Location); // +0x9C
	BaseSpawnCell = cell; // +0x5490
	// IsHumanPlayer was cleared above: outside a campaign the house is
	// never human here and the computer houses are allied; in a campaign
	// the test (IsControlledByCurrentPlayer) is made and its answer, true
	// or false, never leads to the call.
	bool const controlled = SessionClass::Instance.GameMode == 0 ? IsControlledByCurrentPlayer() : IsHumanPlayer; // 0x50B6F0
	if (!controlled && SessionClass::Instance.GameMode != 0) {
		AllyAIHouses(); // 0x501640
	}
	DynamicVectorClass<BaseNodeClass> & nodes = Base.BaseNodes; // +0x5704
	if (nodes.Count == 0) { // +0x5714
		int const saved = Unsorted::ScenarioInit; // 0xA8E7AC
		Unsorted::ScenarioInit = 0;
		GenerateBaseNodes(); // 0x5054B0
		Unsorted::ScenarioInit = saved;
	}
	// The first node moves to the yard, Items[0] written whatever the
	// count.
	// FIX HouseComputerFirstNode: the executable writes the first node's
	// cell through null when the list has no storage (no plan could be
	// made); this skips the write then.
	if (!Fixes::Enabled || (nodes.Items != nullptr && nodes.Capacity > 0)) { // +0x5708
		nodes.Items[0].MapCoords = cell;
	}
	Base.Center = cell; // +0x5750
	Production = true;       // +0x1EE
	AITriggersActive = true; // +0x1F2
	AutoBaseBuilding = true; // +0x1F3

	// The nodes of the types the house has, from the last, take the cell of
	// its building of the type (or with an upgrade of it), the house's
	// first building of them winning (the buildings are walked from the
	// last, every match written).
	for (int n = nodes.Count - 1; n >= 0; --n) {
		int const index = nodes.Items[n].BuildingTypeIndex;
		if (index < 0 || ActiveBuildingTypes.GetItemCount(index) <= 0) { // +0x5550; 0x49FAE0
			continue;
		}
		BuildingTypeClass const * const type = BuildingTypeClass::ArrayItems[index]; // 0xA83C6C
		for (int b = Buildings.Count - 1; b >= 0; --b) {
			BuildingClass const * const building = Buildings.Items[b];
			if (building->InLimbo) {
				continue;
			}
			if (building->Type == type || building->Upgrades[0] == type || building->Upgrades[1] == type // +0x5EC
				|| building->Upgrades[2] == type) {
				nodes.Items[n].MapCoords = Cell_Of(building->Location);
			}
		}
	}

	// The house's walls on the map are offered for sale, silently. Quirk
	// kept: SellWall asks whether the wall's owner (this house) is
	// controlled by a human, which it no longer is, so nothing is sold.
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * at = map.CellIteratorNext(); at != nullptr; at = map.CellIteratorNext()) { // 0x578290
		if (at->WallOwnerIndex != ArrayIndex || at->OverlayTypeIndex == -1) { // +0x50, +0x30; +0x44
			continue;
		}
		if (OverlayTypeClass::ArrayItems[at->OverlayTypeIndex]->Wall) { // 0xA83D84; +0x2A8
			SellWall(at->MapCoords, true); // +0x24; 0x4FCE80
		}
	}

	// The defenses fill the free nodes (type -1), in the order of the
	// house's buildings (the count read once); the search goes on from
	// the last node filled. A defense is a building of an IsBaseDefense
	// type, or the rules' WallTower with an upgrade, that the house could
	// build (its type's FindFactory: occupied factories counting, power not
	// asked, CanBuild asked).
	int const count = Buildings.Count;
	int slot = 0;
	for (int i = 0; i < count; ++i) {
		BuildingClass * const building = Buildings.Items[i];
		if (building->InLimbo) {
			continue;
		}
		BuildingTypeClass * const type = building->Type;
		int const level = static_cast<signed char>(building->UpgradeLevel); // +0x702, a signed byte
		if (!type->IsBaseDefense && !(type == RulesClass::Instance->WallTower && level > 0)) { // +0x1706; +0x87C
			continue;
		}
		if (type->FindFactory(true, false, true, this) == nullptr) { // slot 37
			continue;
		}
		int const total = nodes.Count;
		if (slot >= total) {
			continue;
		}
		while (slot < total && nodes.Items[slot].BuildingTypeIndex != -1) {
			++slot;
		}
		if (slot >= total) {
			continue;
		}
		// FIX HouseComputerTowerUpgrade: the executable takes the upgrade
		// branch for any WallTower, an IsBaseDefense one without an upgrade
		// (or with more than three) reading Upgrades[level - 1] before or
		// past the three (a word that is no type); this gives that tower
		// its own node only.
		if (building->Type == RulesClass::Instance->WallTower && (!Fixes::Enabled || (level > 0 && level <= 3))) {
			// A node for the tower's last upgrade goes in after the free
			// one (InsertAfter inlined), the tower's own then takes the
			// free one and both are passed.
			BaseNodeClass const upgrade{building->Upgrades[level - 1]->ArrayIndex, Cell_Of(building->Location)}; // +0xDF8
			nodes.InsertAfter(upgrade, slot);
			nodes.Items[slot].BuildingTypeIndex = building->Type->ArrayIndex;
			nodes.Items[slot].MapCoords = Cell_Of(building->Location);
			++slot;
		} else {
			nodes.Items[slot].BuildingTypeIndex = type->ArrayIndex;
			nodes.Items[slot].MapCoords = Cell_Of(building->Location);
		}
		++slot;
	}

	// The power plants (a negative Drain) go in where the plan's power
	// falls short: the nodes' Power and Drain are summed from the cursor
	// on (the sums and the cursor run on from plant to plant), and at the
	// first node past the first where the power is below the drain plus
	// the house's PowerSurplus the plant's node goes in before it; the
	// sums then take the plant's Power and lose that node's Drain (quirk
	// kept: subtracted, not added) and the cursor moves on by one (onto
	// that node again). A plant standing at the second node's cell, or
	// one the house could not build, is passed.
	int const plants = Buildings.Count;
	int power = 0;
	int drain = 0;
	int cursor = 0;
	for (int i = 0; i < plants; ++i) {
		BuildingClass * const building = Buildings.Items[i];
		if (building->InLimbo) {
			continue;
		}
		BuildingTypeClass * const type = building->Type;
		if (type->Drain >= 0) { // +0xEE4
			continue;
		}
		CellStruct const at = Cell_Of(building->Location);
		// The second node's cell, read whatever the count.
		// FIX HouseComputerSecondNode: the executable reads the second
		// node's cell through null (no storage) or from a word past the
		// list's count (stale, or never written); this takes the cell as
		// different without a second node.
		if ((!Fixes::Enabled || nodes.Count >= 2) && nodes.Items[1].MapCoords.X == at.X
			&& nodes.Items[1].MapCoords.Y == at.Y) {
			continue;
		}
		if (type->FindFactory(true, false, true, this) == nullptr) {
			continue;
		}
		int const total = nodes.Count;
		if (cursor >= total) {
			continue;
		}
		BuildingTypeClass const * found = nullptr;
		for (; cursor < total; ++cursor) {
			int const index = nodes.Items[cursor].BuildingTypeIndex;
			if (index < 0) {
				continue;
			}
			BuildingTypeClass const * const node = BuildingTypeClass::ArrayItems[index];
			power += node->Power; // +0xEE0
			drain += node->Drain; // +0xEE4
			// LIBRARY Delta4 EnablePowerSurplus= (Phobos 0.4).
			if (cursor > 0 && power < (Library::Points ? Library::Delta4::Power_Surplus(this) : PowerSurplus) + drain) { // +0x160B4
				found = node;
				break;
			}
		}
		if (found == nullptr) {
			continue;
		}
		nodes.InsertAfter(BaseNodeClass{building->Type->ArrayIndex, Cell_Of(building->Location)}, cursor - 1);
		power += building->Type->Power;
		drain -= found->Drain;
		++cursor;
	}

	// The original goes on for a "GDI" country (_strcmpi of the type's ID
	// with 0x824FC4): it walks BuildingClass::Array for the house's
	// GDIPowerPlant buildings with upgrades and sums the nodes' Power and
	// Drain once per upgrade level, writing nothing; it has no effect and
	// is left out.
}
