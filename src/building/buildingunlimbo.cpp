#include "building/buildingclass.h"

#include "base/baseclass.h"
#include "buildinglight/buildinglightclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/delta1.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "lighting/lightsourceclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "particle/particlesystemclass.h"
#include "power/powerclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"

#include <cstring>
#include <new>

namespace {

// The cell under a lepton position, each coordinate divided by 256 toward
// zero (the sign-corrected shift the executable inlines).
CellStruct CellUnder(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
}

// MapClass::GetTargetCell takes the X and Y of a position.
CellClass * CellAt(CoordStruct const & coords)
{
	return MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y});
}

// The house owning the wall on `cell`, null for none (HouseClass::Array,
// 0xA8022C, read unchecked for an index of zero or more).
HouseClass * WallOwnerOf(CellClass const * cell)
{
	return cell->WallOwnerIndex >= 0 ? HouseClass::ArrayItems[cell->WallOwnerIndex] : nullptr; // +0x50
}

} // namespace

// gamemd 0x440580 BuildingClass::Unlimbo(CoordStruct const &, DirType)
// (Ghidra's FUN_00440580; slot 54 of BuildingClass's vtable. Read beside
// the disassembly.)
bool BuildingClass::Unlimbo(CoordStruct const & coords, DirType facing)
{
	// Walls of the owner's that stand where the building goes are sold
	// first (silently), when the place is otherwise free.
	bool const free = IsCellOccupied(CellAt(coords), static_cast<FacingType>(-1), -1, nullptr, true) == 0; // slot 107
	if (free) {
		if constexpr (Library::Points) {
			// LIBRARY Delta3 CanBeBuiltOn= (Phobos 0.3): the terrain objects
			// under it go.
			Library::Delta3::Clear_Buildable_Terrain(this, coords);
		}
		if (Type == RulesClass::Instance->WallTower) { // +0x87C
			// A wall tower replaces the owner's wall of overlay type 2 or 0.
			CellClass * const cell = CellAt(coords);
			if (WallOwnerOf(cell) == Owner && (cell->OverlayTypeIndex == 2 || cell->OverlayTypeIndex == 0)) { // +0x44
				Owner->SellWall(cell->MapCoords, true); // +0x24
			}
		} else if (Type->ToOverlay != nullptr) { // +0xE54
			// A wall section replaces the owner's wall of its own kind.
			CellClass * const cell = CellAt(coords);
			if (WallOwnerOf(cell) == Owner && cell->OverlayTypeIndex == Type->ToOverlay->ArrayIndex) { // +0x294
				Owner->SellWall(cell->MapCoords, true);
			}
		} else if (Type->Gate) { // +0x16B7
			// A gate replaces the owner's walls (overlay types 2, 0 and
			// 0x1A) and laser fences on its whole footprint, bib included.
			CellStruct const origin = CellUnder(coords);
			for (CellStruct const * offset = Type->GetFoundationData(true); // type slot 36
				offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
				CellStruct const at{static_cast<short>(origin.X + offset->X), static_cast<short>(origin.Y + offset->Y)};
				CellClass * const cell = MapClass::Instance.GetCellAt(at);
				if constexpr (Library::Points) {
					// LIBRARY Gamma1 (Ares 0.1): any wall overlay.
					if (WallOwnerOf(cell) == Owner
						&& (cell->OverlayTypeIndex == 2 || cell->OverlayTypeIndex == 0 || cell->OverlayTypeIndex == 0x1A
							|| Library::Gamma1::Gate_On_Wall(Type, cell->OverlayTypeIndex))) {
						Owner->SellWall(cell->MapCoords, true);
					}
				} else {
					if (WallOwnerOf(cell) == Owner
						&& (cell->OverlayTypeIndex == 2 || cell->OverlayTypeIndex == 0 || cell->OverlayTypeIndex == 0x1A)) {
						Owner->SellWall(cell->MapCoords, true);
					}
				}
				BuildingClass const * const there = static_cast<BuildingClass const *>(cell->GetBuilding());
				if (there != nullptr && there->Type->LaserFence // +0x16BF
					&& there->GetOwningHouse() == GetOwningHouse()) { // slot 14
					CellStruct const fence = cell->MapCoords;
					RemoveLaserFenceAt(&fence);
				}
			}
		}
	}

	BuildingTypeClass * const type = Type; // +0x520
	if (type->Wall) { // +0x1571
		// A wall is placed as its overlay: the overlay object is made for
		// the owner and put on the map, the cell notes the owner, the
		// first radio link is told, the shroud and the fog are lifted
		// around it, and the building itself goes.
		if (IsCellOccupied(CellAt(coords), static_cast<FacingType>(-1), -1, nullptr, true) != 0) {
			return false;
		}
		ObjectClass * const overlay = type->ToOverlay->CreateObject(Owner); // type slot 35
		if (overlay == nullptr || !overlay->Unlimbo(coords, static_cast<DirType>(0))) { // slot 54
			return false;
		}
		CellAt(coords)->WallOwnerIndex = Owner->ArrayIndex; // +0x50; +0x30
		SendToFirstLink(RadioCommand::NotifyUnlink);         // slot 157
		MapClass::Instance.RevealArea2(&coords, Type->Sight, Owner, false, false, false, true, false); // +0x5E8
		MapClass::Instance.RevealArea2(&coords, Type->Sight, Owner, false, false, false, true, true);
		UnInit(); // slot 62
		return true;
	}

	if (type->PowersUpBuilding[0] != '\0') { // +0xE88
		// An upgrade: it goes into the owner's own building standing on
		// the cell, when that is the building it powers up and has a
		// level free; the upgrade object itself then goes.
		CellStruct const cell = CellUnder(coords);
		// (The original hands over two zero words and whatever follows
		// them on its stack.)
		CoordStruct const nowhere{0, 0, 0};
		ObjectClass * const found = DisplayClass::Instance.GetObjectAt(cell, nowhere);
		if (found == nullptr || found->WhatAmI() != AbstractType::Building) { // slot 11
			return false;
		}
		BuildingClass * const target = static_cast<BuildingClass *>(found);
		// LIBRARY Delta1 PowersUp.Owner=, PowersUp.Buildings= (Phobos 0.1).
		if (Library::Points ? !Library::Delta1::Upgrade_Owner(type, Owner, target->Owner) : Owner != target->Owner) { // +0x21C
			return false;
		}
		if (Library::Points ? !Library::Delta1::Upgrade_Fits(type, target->Type)
							: Platform_Stricmp(type->PowersUpBuilding, target->Type->ID) != 0) { // +0x24
			return false;
		}
		// PowersUpToLevel -1 takes the next free level; 1 to 3 only an
		// untouched building.
		int const level = type->PowersUpToLevel; // +0x16FC
		bool apply = false;
		if (level == -1) {
			apply = static_cast<signed char>(target->UpgradeLevel) < target->Type->Upgrades // +0x702; +0x14E0
				|| target->UpgradeLevel == 0;
		} else if (level >= 1 && level <= 3) {
			apply = target->UpgradeLevel == 0;
		}
		if (!apply) {
			return false;
		}
		Owner->RecheckRadar = true; // +0x5779
		Owner->RecheckPower = true; // +0x5778
		int steps = Type->PowersUpToLevel;
		if (steps == -1) {
			steps = 1;
		}
		// The target's animation for the level takes the upgrade's image
		// name (strncpy of 16: a name of 16 characters or more is left
		// without its terminator, as in the original).
		// LIBRARY Delta4 (Phobos 0.4): the animation of the upgrade's level.
		char * const name = target->Type->BuildingAnim[Library::Points
				? Library::Delta4::Upgrade_Anim_Slot(Type, target->Type, static_cast<signed char>(target->UpgradeLevel))
				: static_cast<signed char>(target->UpgradeLevel)].Anim; // +0xF4C + level * 0x44
		if (Platform_Stricmp(name, Type->ImageFile) != 0) { // +0x1F8
			std::strncpy(name, Type->ImageFile, 0x10);
		}
		for (; steps != 0; --steps) {
			target->AdvanceUpgrade();
		}
		// The level's slot notes the upgrade's type. The original stores
		// at +0x5E8 + level * 4 whatever the level is; a level outside
		// 1..3 (no level gained, or a wall tower's count) would write
		// outside the three slots there and is passed over here.
		int const slot = static_cast<signed char>(target->UpgradeLevel) - 1;
		if (slot >= 0 && slot < 3) {
			target->Upgrades[slot] = Type; // +0x5EC
		}
		Owner->AISupers();
		Owner->RecheckTechTree = true; // +0x1FC
		if (Type->IsThreatRatingNode) { // +0x1763
			Owner->AcquiredThreatNode();
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta1 PowersUp.Owner= (Phobos 0.1): the building's
			// house gets the rechecks.
			Library::Delta1::Upgrade_Placed(this, target);
		}
		UnInit(); // slot 62
		return true;
	}

	if (type->LaserFence) { // +0x16BF
		// A fence section starts dark: frame 8 along one axis, 12 along
		// the other (the facing's quarter turn).
		LaserFenceFrame = ((((static_cast<unsigned>(facing) & 0xFF) >> 4) + 1) & 6) == 4 ? 8u : 12u; // +0x618
	}
	if (free && type->LaserFencePost) { // +0x16BE
		// A post takes the place of the owner's fence section there.
		LaserFenceFrame = 0;
		BuildingClass * const there = static_cast<BuildingClass *>(MapClass::Instance.GetCellAt(CellUnder(coords))->GetBuilding());
		if (there != nullptr && there->Type->LaserFence && there->GetOwningHouse() == GetOwningHouse()) {
			there->UnInit();
		}
	}

	if (!TechnoClass::Unlimbo(coords, facing)) {
		return false;
	}
	if (Type->CloakGenerator) { // +0x16C7
		Owner->HasCloakingRanges = 1; // +0x56F8
	}
	if (!IsAlive) { // +0x90
		return true;
	}
	// A computer player's building in a multiplayer game is rebuilt when
	// lost.
	if (SessionClass::Instance.GameMode != 0 && !Owner->IsControlledByHuman() && !Owner->Type->MultiplayPassive) { // 0xA8B238; +0x34, +0x1A6
		ShouldRebuild = true; // +0x6CB
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 RepairBaseNodes= (Phobos 0.4): in a campaign.
		Library::Delta4::Base_Node_Repair(this);
	}
	// Under fog of war a building wholly on fogged cells goes under the
	// fog at once.
	if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0) { // 0xA8B230
		CellStruct temporary;
		CellStruct const origin = *GetMapCoords(&temporary); // slot 110
		bool fogged = true;
		for (CellStruct const * offset = Type->GetFoundationData(false); offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
			CellStruct const at = *offset + origin; // 0x42D510
			if ((MapClass::Instance.GetCellAt(at)->Flags & static_cast<unsigned>(CellFlag::Fogged)) == 0) { // +0x140
				fogged = false;
				break;
			}
		}
		if (fogged) {
			FreezeInFog(nullptr, nullptr, false);
		}
	}
	// The base spacing around it, except for an ore gatherer that
	// undeploys and for a deployed vehicle.
	// LIBRARY Gamma12 AIBaseNormal= (Ares 3.0), here and below.
	if ((Library::Points ? Library::Gamma12::AI_Base_Normal(Type) : (Type->UndeploysInto == nullptr || !Type->ResourceGatherer))
		&& !IsStrange()) { // +0x408, +0x5EC; slot 32
		MarkBaseSpacing(false);
	}
	// Every cell of the footprint and the ring around it counts one more
	// blocking neighbour.
	int const width = Type->GetFoundationWidth();
	int const height = Type->GetFoundationHeight(false);
	CellStruct const corner = CellUnder(coords);
	for (int row = 0; row < height + 2; ++row) {
		for (int column = 0; column < width + 2; ++column) {
			CellStruct const at{static_cast<short>(static_cast<short>(corner.X - 1) + column),
				static_cast<short>(static_cast<short>(corner.Y - 1) + row)};
			++MapClass::Instance.GetCellAt(at)->BlockedNeighbours; // +0x122
		}
	}
	Owner->RecalcCenter();
	Owner->AddFactoryCount(this);
	Owner->RecheckTechTree = true; // +0x1FC
	unknown_544 = 0;               // +0x544

	// The player learns of a building on a cell he has seen (or of any
	// building in a multiplayer game); otherwise a type with a light
	// gets its light source, switched on.
	if ((!DiscoveredByCurrentPlayer && (CellAt(coords)->AltFlags & static_cast<unsigned>(AltCellFlag::NoFog)) != 0) // +0x41B; +0x12C
		|| SessionClass::Instance.GameMode != 0) {
		DiscoveredBy(HouseClass::CurrentPlayer); // slot 102; 0xA83D4C
	} else if (Type->LightIntensity != 0) { // +0xE34
		if (LightSource == nullptr) { // +0x614
			CoordStruct centre;
			GetCoords(&centre); // slot 18
			LightSource = new (std::nothrow) LightSourceClass(centre.X, centre.Y, centre.Z, Type->LightVisibility,
				Type->LightIntensity, Type->LightRedTint, Type->LightGreenTint, Type->LightBlueTint); // +0xE30 .. +0xE40
		}
		// The executable calls through the null answer of a failed
		// allocation: a fault.
		bool activate = true;
		if constexpr (Fixes::Enabled) {
			// FIX BuildingUnlimboLightNoMemory: the executable switches on
			// the null light of a failed allocation (a fault); this
			// switches nothing on then.
			activate = LightSource != nullptr;
		}
		if (activate) {
			LightSource->Activate(false); // 0x554A60
		}
	}

	// A laser fence post outside scenario set-up builds its fences in
	// the four directions and lights them.
	if (Type->LaserFencePost && Unsorted::ScenarioInit == 0 && IsAlive && !InLimbo) { // 0xA8E7AC; +0x81
		BuildLaserFence(0);
		BuildLaserFence(2);
		BuildLaserFence(4);
		BuildLaserFence(6);
		CreateEndPost(true);
	}
	if (!Owner->IsControlledByHuman()) {
		DiscoveredBy(Owner); // slot 102
	}
	if (IsOwnedByCurrentPlayer) { // +0x41A
		PowerClass::Instance.PowerNeedRedraw = true; // 0x880CF4, the map object's +0x150C
		MapClass::Instance.RedrawSidebar(0);
	}
	// The type's standing particle system (smoke from a chimney).
	// LIBRARY Delta4 (Phobos 0.4): none for a building the map places.
	if (Type->NaturalParticleSystem != nullptr && NaturalParticleSystem == nullptr // +0x764; +0x30C
		&& !(Library::Points && Library::Delta4::Skip_Natural_System())) {
		CoordStruct const & offset = Type->NaturalParticleSystemLocation; // +0x768
		CoordStruct const where{Location.X + offset.X, Location.Y + offset.Y, Location.Z + offset.Z};
		CoordStruct const zero{0, 0, 0}; // 0x89C848
		NaturalParticleSystem = GameNew<ParticleSystemClass>(Type->NaturalParticleSystem, where,
			static_cast<AbstractClass *>(CellAt(Location)), nullptr, zero, nullptr);
	}
	// The walls beside a wall tower or at the ends of a gate join up.
	RulesClass const * const rules = RulesClass::Instance;
	if (Type == rules->WallTower) { // +0x87C
		CellStruct const here = CellAt(coords)->MapCoords; // +0x24
		MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(here.X + 1), here.Y})->UpdateWallConnections(false);
		MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(here.X - 1), here.Y})->UpdateWallConnections(false);
		MapClass::Instance.GetCellAt(CellStruct{here.X, static_cast<short>(here.Y + 1)})->UpdateWallConnections(false);
		MapClass::Instance.GetCellAt(CellStruct{here.X, static_cast<short>(here.Y - 1)})->UpdateWallConnections(false);
	}
	if (Type == rules->GDIGateOne || Type == rules->NodGateOne) { // +0x86C, +0x874
		CellStruct const here = CellAt(coords)->MapCoords;
		MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(here.X - 1), here.Y})->UpdateWallConnections(false);
		MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(here.X + 3), here.Y})->UpdateWallConnections(false);
	}
	if (Type == rules->GDIGateTwo || Type == rules->NodGateTwo) { // +0x870, +0x878
		CellStruct const here = CellAt(coords)->MapCoords;
		MapClass::Instance.GetCellAt(CellStruct{here.X, static_cast<short>(here.Y - 1)})->UpdateWallConnections(false);
		MapClass::Instance.GetCellAt(CellStruct{here.X, static_cast<short>(here.Y + 3)})->UpdateWallConnections(false);
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta3 (Phobos 0.3): an EWGates=/NSGates= gate's walls.
		Library::Delta3::Gate_Walls(Type, CellAt(coords)->MapCoords);
	}
	if (Type->HasSpotlight) { // +0x154B
		Spotlight = new (std::nothrow) BuildingLightClass(this); // +0x600
	}
	IsPrimaryFactory = false; // +0x3D3
	if (Type->Factory != AbstractType::None) { // +0xEB8
		MakePrimaryFactory(false);
	}

	// The owner's lists of buildings by trait.
	for (int i = 0; i < rules->BuildConst.Count; ++i) { // +0x8AC
		if (rules->BuildConst.Items[i] == Type) {
			Owner->ConYards.AddItem(this); // +0x50
			break;
		}
	}
	if (Type->UnitRepair) { // +0x16A9
		Owner->UnitRepairStations.AddItem(this); // +0x80
	}
	if (Type->Grinding) { // +0x16AD
		Owner->Grinders.AddItem(this); // +0x98
	}
	if (Type->UnitAbsorb || Type->InfantryAbsorb) { // +0x16AE, +0x16AF
		Owner->Absorbers.AddItem(this); // +0xB0
	}
	if (Type->Bunker) { // +0x16AB
		Owner->Bunkers.AddItem(this); // +0xC8
	}
	if (Type->CanBeOccupied && Type->TechLevel >= 0) { // +0x157B; +0x634
		Owner->Occupiables.AddItem(this); // +0xE0
	}
	if (Type->Cloning) { // +0x16AC
		Owner->CloningVats.AddItem(this); // +0xF8
	}
	if (Type->SecretLab) { // +0x16B0
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): a lab placed in the game draws its
			// boon.
			Library::Gamma1::New_Secret_Lab(this);
		}
		Owner->SecretLabs.AddItem(this); // +0x110
	}
	if (Type->PsychicDetectionRadius > 0) { // +0x170C
		Owner->PsychicDetectionBuildings.AddItem(this); // +0x128
	}
	if (Type->FactoryPlant) { // +0x16CD
		Owner->FactoryPlants.AddItem(this); // +0x140
		Owner->CalculateCostMultipliers();
	}
	Owner->Buildings.AddItem(this); // +0x68
	if (!Owner->IsControlledByHuman()) {
		Owner->Base.MarkNodePlaced(this); // +0x5700
	}
	if (Type->Factory != AbstractType::None) {
		Owner->Update_FactoriesQueues(Type->Factory, Type->Naval, 0); // +0xCCE
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma7 InitialPayload.Types= (Ares 0.A).
		Library::Gamma7::Fill_Payload(this);
	}
	return true;
}

// gamemd 0x455F10 BuildingClass::MarkBaseSpacing(bool) (?)
// (Ghidra's FUN_00455F10. Named by behavior.)
void BuildingClass::MarkBaseSpacing(bool cellsOnly)
{
	int const spacing = RulesClass::Instance->AIBaseSpacing; // +0x1460
	int const width = Type->GetFoundationWidth() + spacing * 2;
	int const height = Type->GetFoundationHeight(false) + spacing * 2;
	int houseIndex = Owner->ArrayIndex; // +0x21C; +0x30
	// The corner of the area: the building's cell less the spacing, each
	// kept as a 16-bit number.
	CellStruct const own = CellUnder(Location); // +0x9C
	int const left = static_cast<short>(own.X - spacing);
	int const top = static_cast<short>(own.Y - spacing);
	int const right = left + width;
	for (int x = left; x < right; ++x) {
		for (int y = top; y < top + height; ++y) {
			CellClass * const cell = MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
			cell->BaseSpacerOfHouses |= 1u << (static_cast<unsigned>(houseIndex) & 0x1F); // +0xDC
		}
	}

	// The owner's base rectangle grows to hold the area. Quirk kept: a
	// left column or top row of 0 counts as "not set yet".
	BaseClass & base = Owner->Base; // +0x5700
	if (base.BaseAreaX == 0) { // +0x54
		base.BaseAreaX = left;
	}
	if (base.BaseAreaY == 0) { // +0x58
		base.BaseAreaY = top;
	}
	int const oldX = base.BaseAreaX;
	if (left < oldX) {
		base.BaseAreaX = left;
		base.BaseAreaWidth += oldX - left; // +0x5C
	}
	if (base.BaseAreaX + base.BaseAreaWidth < right) {
		base.BaseAreaWidth = (left - base.BaseAreaX) + width;
	}
	int const oldY = base.BaseAreaY;
	if (top < oldY) {
		base.BaseAreaY = top;
		base.BaseAreaHeight += oldY - top; // +0x60
	}
	if (base.BaseAreaHeight + base.BaseAreaY < height + top) {
		base.BaseAreaHeight = (top - base.BaseAreaY) + height;
	}
	if (cellsOnly) {
		return;
	}

	// The rim list: over the area and one cell more on the near sides, two
	// on the far ones, a cell whose eight neighbours are all the owner's
	// spacing cells leaves Cells_24, and a spacing cell with some (but not
	// all) such neighbours joins it. A spacing cell with none, and a cell
	// that is no spacing cell (-1), are left alone.
	for (int x = left - 1; x < right + 2; ++x) {
		for (int y = top - 1; y < height + top + 2; ++y) {
			CellStruct const where{static_cast<short>(x), static_cast<short>(y)};
			houseIndex = Owner->ArrayIndex;
			int const neighbours = static_cast<int>(MapClass::Instance.GetCellAt(where)->GetBaseSpacerNeighbours(houseIndex)); // 0x486D90
			DynamicVectorClass<CellStruct> & rim = Owner->Base.Cells_24; // +0x5720
			if (neighbours == 0xFF) {
				int const index = rim.FindItemIndex(where); // vector slot 4
				if (index != -1) {
					rim.RemoveItem(index); // inlined
				}
			} else if (neighbours > 0) {
				if (rim.FindItemIndex(where) == -1) {
					rim.AddItem(where); // inlined
				}
			}
		}
	}
}

// gamemd 0x4561F0 BuildingClass::UnmarkBaseSpacing() (?)
// (Ghidra's FUN_004561F0. Named by behavior.)
void BuildingClass::UnmarkBaseSpacing()
{
	int const spacing = RulesClass::Instance->AIBaseSpacing; // +0x1460
	int const width = Type->GetFoundationWidth() + spacing * 2;
	int const height = Type->GetFoundationHeight(false) + spacing * 2;
	unsigned const bit = 1u << (static_cast<unsigned>(Owner->ArrayIndex) & 0x1F); // +0x21C; +0x30
	CellStruct const own = CellUnder(Location); // +0x9C
	int const left = static_cast<short>(own.X - spacing);
	int const top = static_cast<short>(own.Y - spacing);
	int const right = left + width;
	for (int x = left; x < right; ++x) {
		for (int y = top; y < top + height; ++y) {
			CellClass * const cell = MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
			cell->BaseSpacerOfHouses &= ~bit; // +0xDC
		}
	}

	// The other buildings within a further AIBaseSpacing put their own
	// marks back (cells only).
	for (int x = left - spacing; x < right + spacing * 2; ++x) {
		for (int y = top - spacing; y < top + spacing * 2 + height; ++y) {
			CellClass * const cell = MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)});
			BuildingClass * const other = static_cast<BuildingClass *>(cell->GetBuilding()); // 0x47C520
			if (other == nullptr || other == this) {
				continue;
			}
			BuildingTypeClass const * const type = other->Type; // +0x520
			if (Library::Points ? !Library::Gamma12::AI_Base_Normal(type)
								: type->UndeploysInto != nullptr && type->ResourceGatherer) { // +0x408, +0x5EC
				continue;
			}
			if (!other->IsStrange()) { // slot 32
				other->MarkBaseSpacing(true); // 0x455F10
			}
		}
	}

	// The rim list, as MarkBaseSpacing keeps it; a cell with no spacing
	// neighbours also leaves it and loses the owner's bit.
	for (int x = left - 1; x < right + 2; ++x) {
		for (int y = top - 1; y < top + height + 2; ++y) {
			CellStruct const where{static_cast<short>(x), static_cast<short>(y)};
			int const neighbours = static_cast<int>(MapClass::Instance.GetCellAt(where)->GetBaseSpacerNeighbours(Owner->ArrayIndex)); // 0x486D90
			DynamicVectorClass<CellStruct> & rim = Owner->Base.Cells_24; // +0x5720
			if (neighbours == 0xFF) {
				int const index = rim.FindItemIndex(where); // vector slot 4
				if (index != -1) {
					rim.RemoveItem(index); // inlined
				}
			} else if (neighbours > 0) {
				if (rim.FindItemIndex(where) == -1) {
					rim.AddItem(where); // inlined
				}
			} else {
				int const index = rim.FindItemIndex(where);
				if (index != -1) {
					rim.RemoveItem(index); // inlined
				}
				MapClass::Instance.GetCellAt(where)->BaseSpacerOfHouses &= ~bit;
			}
		}
	}
}

// gamemd 0x452DC0 BuildingClass::BuildLaserFence(int) (?)
// (Ghidra's FUN_00452DC0. Named by behavior; from the disassembly.)
void BuildingClass::BuildLaserFence(int direction)
{
	if (Unsorted::ScenarioInit != 0 || !Type->LaserFencePost) { // 0xA8E7AC; +0x16BE
		return;
	}
	// The range is worked out as in RemoveLaserFence but only tested for
	// being positive, which it always is: the walk below is not counted
	// (quirk kept; FindLaserFencePost already found a post within range).
	int range = Type->GuardRange >> 8; // +0x5B8
	if (range <= 1) {
		range = 1;
	}
	BuildingClass * const post = FindLaserFencePost(direction, false, -1);
	if (post == nullptr || post->GetCurrentMission() == Mission::Selling) { // slot 97
		return;
	}
	// The first building type that is a fence section.
	int typeIndex = 0;
	for (; typeIndex < BuildingTypeClass::Array.Count; ++typeIndex) { // 0xA83C6C, 0xA83C78
		if (BuildingTypeClass::Array.Items[typeIndex]->LaserFence) { // +0x16BF
			break;
		}
	}
	if (typeIndex >= BuildingTypeClass::Array.Count) {
		return;
	}
	CellStruct const & step = Unsorted::AdjacentCell[direction & 7]; // 0x89F688
	CoordStruct centre;
	CellStruct cell = CellUnder(*GetCoords(&centre)); // slot 18
	if (range > 0) {
		for (;;) {
			cell.X = static_cast<short>(cell.X + step.X);
			cell.Y = static_cast<short>(cell.Y + step.Y);
			if (MapClass::Instance.GetCellAt(cell)->GetBuilding() == post) {
				// The fence stands: the ore and the veins under it go, from
				// this post's own cell up to the other post's.
				cell = CellUnder(*GetCoords(&centre));
				do {
					CellClass * const under = MapClass::Instance.GetCellAt(cell);
					if (under->GetContainedTiberiumIndex() != -1) {
						under->ReduceTiberium(12);
					}
					if (under->OverlayTypeIndex == 0x7E) { // +0x44: veins
						under->ReduceVeins(); // 0x486E30
					}
					cell.X = static_cast<short>(cell.X + step.X);
					cell.Y = static_cast<short>(cell.Y + step.Y);
				} while (MapClass::Instance.GetCellAt(cell)->GetBuilding() != post);
				return;
			}
			// A section for the owner (the type's slot 35 with slot 15),
			// placed on the cell's centre facing north (directions 0 and
			// 4) or east (2 and 6).
			BuildingTypeClass * const type = BuildingTypeClass::Array.Items[typeIndex];
			ObjectClass * const section = type->CreateObject(GetOwningHouse());
			CoordStruct const where{cell.X * 256 + 0x80, cell.Y * 256 + 0x80, 0};
			unsigned const facing = (static_cast<unsigned>(direction) & 3) << 13;
			DirType const dir = static_cast<DirType>((((facing >> 7) + 1) >> 1) & 0xFF);
			if constexpr (Fixes::Enabled) {
				// FIX LaserFenceSectionNotMade: the executable calls Unlimbo
				// (slot 54) through a null answer of CreateObject (a fault);
				// this counts it as a section that could not be placed.
				if (section == nullptr) {
					break;
				}
			}
			if (!section->Unlimbo(where, dir)) { // slot 54
				delete section; // slot 8 with 1
				break;
			}
		}
	}
	// A section that could not be placed takes the whole fence down again.
	RemoveLaserFence(direction, false);
}
