// HouseClass: the start of a building's placement (wave 15b, middle range)
// and the finished object put out (wave 19b).

#include "house/houseclass.h"

#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "library/delta2.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "spawn/slavemanagerclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "ui/wwmouseclass.h"

// gamemd 0x4FB0E0 HouseClass::Place_Object(AbstractType, int, bool, CellStruct const*) (?)
bool HouseClass::Place_Object(AbstractType kind, int index, bool naval, CellStruct const * cell)
{
	int buildCat = 0;
	if (index >= 0) {
		// The type is looked up for every kind; only a building's is read.
		TechnoTypeClass * const type = TechnoTypeClass::GetByTypeAndIndex(kind, index); // 0x48DCD0
		if (kind == AbstractType::Building || kind == AbstractType::BuildingType) {
			// FIX HouseProductionNullType: the executable reads the BuildCat
			// (+0xE08) of a null type (an index with no type); this takes it
			// as no defense (also in Suspend_Production and
			// AbandonProduction).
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
		return false;
	}
	if (factory == nullptr || !factory->IsDone()) { // 0x4CA130
		return false;
	}
	TechnoClass * const techno = factory->GetObject(); // 0x4CA160
	// The display's placement state is the map object's (0x87F7E8).
	DisplayClass & map = DisplayClass::Instance;

	if (!(cell->X == 0 && cell->Y == 0) && !(cell->X == -1 && cell->Y == -1)) { // the zero cell 0xA8EF98
		// The original copies the cell over its own argument.
		CellStruct const where = *cell;
		if (techno == nullptr) {
			return false;
		}
		BuildingClass * const building = techno->FindFactory(false, false); // slot 100
		if (building == nullptr) {
			return false;
		}
		building->SendCommand(RadioCommand::RequestLink, techno); // slot 158
		CoordStruct const centre{where.X * 256 + 0x80, where.Y * 256 + 0x80, 0};
		bool placed = false;
		// LIBRARY Delta6 BuildingStartFacing=, StartFacing= (Phobos 0.5).
		if (techno->Unlimbo(centre, Library::Points ? Library::Delta6::Building_Facing(techno, DirType::North)
													: DirType::North)) { // slot 54
			if (techno->WhatAmI() == AbstractType::Building) { // slot 11
				if (techno->SlaveManager != nullptr) { // +0x2D8
					techno->SlaveManager->Deploy2(); // 0x6B0D60
				}
				BuildingTypeClass * const type = static_cast<BuildingClass *>(techno)->Type; // +0x520
				if (type->FirestormWall) { // +0x16C0
					MapClass::BuildingToFirestormWall(where, this, type); // 0x588570
				} else if (type->ToOverlay != nullptr && type->ToOverlay->Wall) { // +0xE54, +0x2A8
					MapClass::BuildingToWall(where, this, type); // 0x588750
				}
			}
			factory->CompletedProduction(); // 0x4CA1A0
			techno->SendCommand(RadioCommand::RequestEndProduction, building); // slot 158 with 12
			AbandonProduction(kind, index, naval, false); // 0x4FAA10
			placed = true;
			if (this == CurrentPlayer) { // 0xA83D4C
				if (techno->IsAlive && !techno->DiscoveredByCurrentPlayer) { // +0x90, +0x41B
					techno->DiscoveredBy(this); // slot 102
				}
				// LIBRARY Gamma8 SlamSound= (Ares 0.C).
				VocClass::PlayGlobal(Library::Points ? Library::Gamma8::Slam_Sound(techno, RulesClass::Instance->BuildingSlam)
					: RulesClass::Instance->BuildingSlam, 0x2000, 1.0f, nullptr); // +0x6EC; 0x750920
				if (!Unsorted::ArmageddonMode) { // 0xA8ED6B
					map.SetActiveFoundationCopy(nullptr); // 0x4A8D50
					map.CurrentBuildingCopy = nullptr;     // +0x1190
					map.CurrentBuildingTypeCopy = nullptr; // +0x1194
				}
				map.SetActiveFoundation(nullptr); // 0x4A8BF0
				map.CurrentBuilding = nullptr;              // +0x11A4
				map.CurrentBuildingType = nullptr;          // +0x11A8
				map.CurrentBuildingOwnerArrayIndex = -1;    // +0x11AC
			}
		} else {
			if (this == CurrentPlayer) {
				VoxClass::Play("EVA_CannotDeployHere"); // 0x82012C; 0x752700
			}
			if constexpr (Library::Points) {
				// LIBRARY Delta2 (Phobos 0.2): the building is the tab's again.
				if (this == CurrentPlayer) {
					Library::Delta2::Placement_Failed(techno);
				}
			}
			if (!Unsorted::ArmageddonMode && this == CurrentPlayer) {
				// The kept placement taken back, field by field.
				map.CurrentBuilding = map.CurrentBuildingCopy;                                   // +0x1190
				map.CurrentBuildingOwnerArrayIndex = map.CurrentBuildingOwnerArrayIndexCopy;     // +0x1198
				map.CurrentFoundation_CenterCell = map.CurrentFoundationCopy_CenterCell;         // +0x1182
				map.CurrentBuildingType = map.CurrentBuildingTypeCopy;                           // +0x1194
				map.CurrentFoundation_TopLeftOffset = map.CurrentFoundationCopy_TopLeftOffset;   // +0x1186
				map.CurrentFoundation_Data = map.CurrentFoundationCopy_Data;                     // +0x118C
				if (map.CurrentBuildingTypeCopy != nullptr) {
					map.SetActiveFoundation(map.CurrentBuildingTypeCopy->GetFoundationData(true)); // slot 36
					Point2D point{0, 0};
					WWMouseClass::Instance->GetCoords(&point); // 0x887640; slot 13
					// 0x6D2280 on the tactical view (0x887324); its answer is
					// not read. The executable calls it without a null check:
					// without a view it reads the null view's bounds (a
					// fault).
					bool ask = true;
					if constexpr (Fixes::Enabled) {
						// FIX HousePlacingNoView: the executable asks a null
						// tactical view for the cursor's coordinates (a
						// fault); this skips the question (its answer is not
						// read).
						ask = TacticalClass::Instance != nullptr;
					}
					if (ask) {
						CoordStruct unused;
						TacticalClass::Instance->ClientToCoords(&unused, point);
					}
					point.X -= DSurface::ViewBounds.X; // 0x886FA0
					point.Y -= DSurface::ViewBounds.Y; // 0x886FA4
					CellStruct clicked;
					CoordStruct coords;
					ObjectClass * object = nullptr; // the original zeroes the `index` argument's slot for it
					// The original has the two flags written over its `naval`
					// and `kind` argument slots; neither is read again on
					// this path.
					bool fogged;
					bool shrouded;
					map.ProcessClickCoords(&point, &clicked, &coords, &object, &fogged, &shrouded); // 0x692300
					CellStruct result;
					map.SetCursorPos(&result, &clicked); // 0x4A91B0
				}
				map.SetActiveFoundationCopy(nullptr);
				map.CurrentBuildingCopy = nullptr;
				map.CurrentBuildingTypeCopy = nullptr;
			}
		}
		building->SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
		if (!placed) {
			return false;
		}
	} else {
		if (techno == nullptr) {
			return false;
		}
		BuildingClass * building = techno->FindFactory(false, true); // slot 100
		if (building == nullptr) {
			// An aircraft may leave from an occupied factory.
			if (techno->WhatAmI() != AbstractType::Aircraft) {
				return false;
			}
			building = techno->FindFactory(true, true);
			if (building == nullptr) {
				return false;
			}
		}
		int const exit = building->KickOutUnit(techno, CellStruct{0, 0}); // slot 64; the zero cell 0xA8EF98
		bool const out = exit == 2
			|| (exit == 1 && building->WhatAmI() == AbstractType::Building && building->Factory != nullptr); // +0x524
		if (!out) {
			if (techno->WhatAmI() != AbstractType::Building) {
				// Debug::Log (0x4068E0, a lone ret) of "Failed to exit object
				// from factory - refunding money" (0x8249B0) is dropped.
				AbandonProduction(kind, index, naval, false);
			}
			return false;
		}
		bool const announce = SessionClass::Instance.GameMode == 0 // 0xA8B238
			? (IsHumanPlayer || IsInPlayerControl) // +0x1EC, +0x1ED
			: this == CurrentPlayer;
		if (announce) {
			CoordStruct buffer;
			CoordStruct const & at = *building->GetCoords(&buffer); // slot 18
			// Each lepton coordinate divided by 256 toward zero (cdq, and 0xFF, sar 8).
			CellStruct const where{static_cast<short>(at.X / 256), static_cast<short>(at.Y / 256)};
			if (RadarEventClass::Create(6, where)) { // 0x65FA70
				// LIBRARY Delta4 IsVoiceCreatedGlobal= (Phobos 0.4): the
				// VoiceCreated= in its place.
				if (!(Library::Points && Library::Delta4::Created_Voice_Global(techno))) {
					VoxClass::Play("EVA_UnitReady"); // 0x8249A0
				}
			}
		}
		factory->CompletedProduction();
		AbandonProduction(kind, index, naval, false);
	}

	RegisterJustBuilt(techno); // 0x4FB6B0
	if constexpr (Library::Points) {
		// LIBRARY Delta4 VoiceCreated= (Phobos 0.4): for the owner.
		Library::Delta4::Created_Voice(techno);
	}
	BuildingClass * const maker = techno->FindFactory(false, true); // slot 100
	if (maker != nullptr && maker->WhatAmI() == AbstractType::Building) {
		int const sound = maker->Type->CreateUnitSound; // +0x520, +0xE74
		if (sound != -1) {
			CoordStruct const at = techno->Location; // +0x9C
			VocClass::PlayAtPos(sound, at, 0); // 0x750E20
		}
	}
	return true;
}

// gamemd 0x4FB840 HouseClass::BeginPlacement(BuildingClass *, TechnoClass *) (?)
bool HouseClass::BeginPlacement(BuildingClass * factory, TechnoClass * building)
{
	DisplayClass & map = DisplayClass::Instance; // 0x87F7E8
	if (this != CurrentPlayer || map.CurrentBuildingType != nullptr || factory == nullptr // 0xA83D4C, +0x11A8
		|| building == nullptr) {
		return false;
	}
	MapClass::UnselectAll(); // 0x48DC90
	map.SetRepairMode(0); // 0x4AC8C0
	map.SetSellMode(0);   // 0x4AC660
	map.PowerToggleMode = false;  // +0x11B2
	map.PlanningMode = false;     // +0x11B3
	map.PlaceBeaconMode = false;  // +0x11B4
	map.CurrentSWTypeIndex = -1;  // +0x11B8
	// The product is a building: its +0x520 (BuildingClass::Type) is read
	// without asking what it is, as the executable does.
	map.CurrentBuildingType = static_cast<BuildingClass *>(building)->Type; // +0x520
	map.CurrentBuilding = building;                                         // +0x11A4
	map.CurrentBuildingOwnerArrayIndex = ArrayIndex;                        // +0x30 into +0x11AC
	map.SetActiveFoundation(building->GetFoundationData(true)); // slot 66; 0x4A8BF0
	CellStruct factoryCell;
	CellStruct cursor;
	map.SetCursorPos(&cursor, factory->GetMapCoords(&factoryCell)); // slot 110; 0x4A91B0
	factory->Mark(MarkType::Change); // slot 73 with 2
	return true;
}

// gamemd 0x50B760 HouseClass::IsNearBaseSpacer(BuildingTypeClass *, CellStruct const &) (?)
bool HouseClass::IsNearBaseSpacer(BuildingTypeClass * type, CellStruct const & cell) const
{
	if (SessionClass::Instance.GameMode == 0) { // 0xA8B238
		return true;
	}
	int const spacing = RulesClass::Instance->AIBaseSpacing; // +0x1460
	int const width = type->GetFoundationWidth() + 2 * spacing; // 0x45EC90
	int const height = type->GetFoundationHeight(false) + 2 * spacing; // 0x45ECA0
	unsigned const bit = 1u << (static_cast<unsigned>(ArrayIndex) & 31);
	// Quirk kept: the widened size is added to the cell, not to the
	// cell less the spacing, so the area runs from spacing + 1 before the
	// foundation to 2 * spacing + 1 past it. The cell's coordinates are
	// read again for every row and column test.
	for (int x = cell.X - spacing - 1; x < cell.X + width + 1; ++x) {
		for (int y = cell.Y - spacing - 1; y < cell.Y + height + 1; ++y) {
			CellStruct const at{static_cast<short>(x), static_cast<short>(y)};
			if ((MapClass::Instance.GetCellAt(at)->BaseSpacerOfHouses & bit) != 0) { // 0x5657A0; +0xDC
				return true;
			}
		}
	}
	return false;
}

// gamemd 0x506B90 HouseClass::FindUpgradeCell(CellStruct *, BuildingTypeClass const *) (?)
CellStruct * HouseClass::FindUpgradeCell(CellStruct * result, BuildingTypeClass const * upgrade) const
{
	int const index = BuildingTypeClass::FindIndex(upgrade->PowersUpBuilding); // +0xE88; 0x45E7B0
	*result = CellStruct{0, 0};
	if (index == -1) {
		return result;
	}
	BuildingTypeClass const * const target = BuildingTypeClass::Array.Items[index]; // 0xA83C6C
	bool const nextLevel = upgrade->PowersUpToLevel == -1; // +0x16FC
	int fewest = target->Upgrades + 10; // +0x14E0
	BuildingClass const * chosen = nullptr;
	for (int i = 0; i < BuildingClass::Array.Count; ++i) { // 0xA8EB50
		BuildingClass const * const building = BuildingClass::Array.Items[i]; // 0xA8EB44
		if (building->Owner != this || building->Type != target // +0x21C, +0x520
			|| !building->CanTakeUpgrade(upgrade, this)) { // 0x452670
			continue;
		}
		// The level is read as a signed byte (movsx).
		int const level = static_cast<signed char>(building->UpgradeLevel); // +0x702
		if (nextLevel) {
			if (level < fewest) {
				fewest = level;
				chosen = building;
			}
		} else if (level == 0) {
			fewest = level;
			chosen = building;
		}
	}
	if (chosen != nullptr) {
		// cdq / and 0xFF / sar 8: a division by 256 toward zero.
		*result = CellStruct{static_cast<short>(chosen->Location.X / 256), static_cast<short>(chosen->Location.Y / 256)}; // +0x9C, +0xA0
	}
	return result;
}

// gamemd 0x50CAD0 HouseClass::IsBaseNodeReady(BaseNodeClass const &) (?)
bool HouseClass::IsBaseNodeReady(BaseNodeClass const & node) const
{
	int const index = node.BuildingTypeIndex;
	if (index < 0) {
		return true;
	}
	if (index >= BuildingTypeClass::Array.Count) { // 0xA83C78
		return false;
	}
	BuildingTypeClass * const type = BuildingTypeClass::Array.Items[index]; // 0xA83C6C
	RulesClass const & rules = *RulesClass::Instance;
	if (type->ResourceDestination && type->ResourceGatherer) { // +0x5ED, +0x5EC
		// The difficulty's entry, unchecked.
		return CountResourceGatherers < rules.AISlaveMinerNumber.Items[AIDifficulty]; // +0x158; +0x1340; +0x184
	}
	if (SessionClass::Instance.GameMode == 0) { // 0xA8B238
		return true;
	}
	if (type == nullptr) {
		return false; // after the reads above: never taken
	}
	if (type->GetWeapon(0)->WeaponType != nullptr) { // 0x7177C0
		return true;
	}
	if (!type->Wall) { // +0x1571
		if (type->Power > 0) { // +0xEE0
			return true;
		}
		return LATime + rules.AIRestrictReplaceTime <= Unsorted::CurrentFrame; // +0x54D8; +0xDF0; 0xA8ED84
	}
	for (int facing = 0; facing < 8; ++facing) {
		CellClass const * const cell = MapClass::Instance.GetCellAt(node.MapCoords)->GetNeighbourCell(static_cast<FacingType>(facing)); // 0x5657A0; 0x481810
		ObjectClass const * const building = cell->GetBuilding(); // 0x47C520
		if (building != nullptr && static_cast<TechnoClass const *>(building)->Owner == this) { // +0x21C
			return true;
		}
	}
	return false;
}
