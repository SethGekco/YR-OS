#include "techno/technoclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <initializer_list>

// gamemd 0x700D50 TechnoClass::CanDeploySlashUnload() const
bool TechnoClass::CanDeploySlashUnload() const
{
	CellStruct where;
	CellClass const * const cell = MapClass::Instance.GetCellAt(*GetMapCoords(&where)); // slot 110; 0x5657A0
	if (cell != nullptr && cell->IsAtTunnelMouth()) { // 0x484AE0
		return false;
	}

	switch (WhatAmI()) { // slot 11
	case AbstractType::Unit: {
		UnitClass const * const unit = static_cast<UnitClass const *>(this);
		if (IsUnderEMP()) { // slot 223
			return false;
		}
		if (unit->TubeIndex >= 0) { // +0x684
			return false;
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta3 (Phobos 0.3.0.1): not while a FireOnce deploy
			// weapon cools down.
			if (Library::Delta3::Deploy_Cooling(unit)) {
				return false;
			}
			// LIBRARY Delta4 Ammo.DeployUnlockMinimumAmount=,
			// .DeployUnlockMaximumAmount= (Phobos 0.4).
			if (Library::Delta4::Deploy_Locked(unit)) {
				return false;
			}
			// LIBRARY Beta6 (NPSE 2.0): not while falling.
			if (Library::Beta4::Falling_No_Deploy(unit)) {
				return false;
			}
			// LIBRARY Delta6 Deploy.* (Phobos 0.5): a harvester that may not
			// deploy now; a building's deploy with passengers aboard.
			if (Library::Delta6::Vehicle_Deploy_Refused(unit)) {
				return false;
			}
		}
		UnitTypeClass const * const type = unit->Type; // +0x6C4
		if (type->DeploysInto == nullptr && type->Passengers == 0 && !type->IsSimpleDeployer // +0x404, +0x5E0, +0xE13
			&& BunkerLinkedItem == nullptr && !unit->IsDeployFire()) { // +0x2E4; 0x746D00
			return false;
		}
		if (unit->Type->DeploysInto != nullptr) {
			if (unit->ParasiteEatingMe != nullptr) { // +0x694
				return false;
			}
			if (unit->Type->DeploysInto->ConstructionYard && MindControlledBy != nullptr // +0x16B9; +0x2C0
				// LIBRARY Delta6 AllowDeployControlledMCV= (Phobos 0.5).
				&& !(Library::Points && Library::Delta6::Controlled_MCV_Deploys())) {
				return false;
			}
		}
		if (unit->Type->Passengers <= 0
			// LIBRARY Delta6 Deploy.SkipPassengerUnload=, Deploy.NoPassenger=
			// (Phobos 0.5): no unload, no bridge to mind.
			|| (Library::Points && Library::Delta6::Skips_Passengers(unit))) {
			return true;
		}

		// A transport unloads off bridges: not on one, and not at or
		// beside a bridge head.
		if (OnBridge) { // +0x8C
			return false;
		}
		CellStruct at;
		at = *GetMapCoords(&at);
		CellClass const * const here = MapClass::Instance.GetCellAt(at);
		if (here != nullptr) {
			CellClass const * const south = MapClass::Instance.GetCellAt(at + Unsorted::AdjacentCell[4]); // 0x89F698
			CellClass const * const north = MapClass::Instance.GetCellAt(at + Unsorted::AdjacentCell[0]); // 0x89F688
			CellClass const * const east = MapClass::Instance.GetCellAt(at + Unsorted::AdjacentCell[2]);  // 0x89F690
			CellClass const * const west = MapClass::Instance.GetCellAt(at + Unsorted::AdjacentCell[6]);  // 0x89F6A0
			unsigned const head = static_cast<unsigned>(CellFlag::BridgeHead);
			if ((here->Flags & head) != 0) { // +0x140
				return false;
			}
			for (CellClass const * const side : {south, west, east, north}) {
				if (side != nullptr && (side->Flags & head) != 0) {
					return false;
				}
			}
		}
		// GetCellAt never answers null, so `here` is read unchecked as the
		// executable does.
		if (Owner->IsHumanPlayer && here->Land == LandType::Water) { // +0x21C, +0x1EC; +0xEC
			return false;
		}
		if (GetCell()->GetBuilding() != nullptr // slot 111; 0x47C520
			&& !static_cast<BuildingClass const *>(GetCell()->GetBuilding())->Type->Bunker) { // +0x520, +0x16AB
			return false;
		}
		return true;
	}
	case AbstractType::Building:
		if constexpr (Library::Points) {
			// LIBRARY Delta6 (Phobos 0.6): an absorber or tunnel with
			// passengers unloads.
			if (Library::Delta6::Building_Unloads(static_cast<BuildingClass const *>(this))) {
				return true;
			}
		}
		return static_cast<BuildingClass const *>(this)->Type->CanDeploySlashUnload(); // +0x520; 0x465D30
	case AbstractType::Infantry: {
		InfantryClass const * const soldier = static_cast<InfantryClass const *>(this);
		if (soldier->HasUndeployDelay()) { // 0x5224F0
			if (soldier->IsInDeploySequence()) { // 0x522510
				return false;
			}
			if (soldier->SequenceAnim == Sequence::Undeploy) { // +0x6C4
				return false;
			}
		}
		if (soldier->HasUndeployDelay() && RearmTimer.GetTimeLeft() != 0) { // +0x2EC; inlined
			return false;
		}
		return soldier->IsDeployer(); // 0x5224E0
	}
	default:
		if (IsUnderEMP()) {
			return false;
		}
		return GetTechnoType()->Passengers != 0; // slot 33; +0x5E0
	}
}
