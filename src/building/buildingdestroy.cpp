// BuildingClass: a building leaving the map, and what a destroyed one
// leaves on it. Converted from the disassembly.
#include "building/buildingclass.h"

#include "anim/animclass.h"
#include "buildinglight/buildinglightclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "pending/seams_building.h"
#include "pending/seams_lower.h"
#include "rules/rulesclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"

namespace {

// The cell under a lepton position, each coordinate divided by 256 toward
// zero (the sign-corrected shift the executable inlines).
CellStruct CellUnder(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
}

// A count of the owner's that a building takes its share off, never below
// zero.
void TakeOff(int & count, int share)
{
	count -= share;
	if (count < 0) {
		count = 0;
	}
}

} // namespace

// gamemd 0x445880 BuildingClass::Limbo()
// (Ghidra's FUN_00445880; slot 53 of BuildingClass's vtable. Read beside
// the disassembly.)
bool BuildingClass::Limbo()
{
	CellStruct const here = CellUnder(Location); // +0x9C
	bool threatNode = false;
	bool result = false;

	if (!InLimbo && Type != nullptr) { // +0x81; +0x520
		for (AnimClass *& fire : DamageFireAnims) { // +0x5C8
			if (fire != nullptr) {
				fire->UnInit(); // slot 62
				fire = nullptr;
			}
		}

		// The owner's counts lose what a placed building gave them.
		if (Type->OrePurifier && ActuallyPlacedOnMap) { // +0x16CC; +0x6E4
			TakeOff(Owner->NumOrePurifiers, 1); // +0x21C; +0x538C
		}
		if (Type->Helipad && ActuallyPlacedOnMap) { // +0x16CB
			TakeOff(Owner->AirportDocks, Type->NumberOfDocks); // +0x2D4; +0x1780
		}
		if (Type->InfantryGainSelfHeal != 0 && ActuallyPlacedOnMap) { // +0x1564
			TakeOff(Owner->InfantrySelfHeal, Type->InfantryGainSelfHeal); // +0x164
		}
		if (Type->UnitsGainSelfHeal != 0 && ActuallyPlacedOnMap) { // +0x1568
			TakeOff(Owner->UnitsSelfHeal, Type->UnitsGainSelfHeal); // +0x168
		}

		if (Type->LaserFencePost) { // +0x16BE
			RemoveLaserFences(0);
		}
		if (Unsorted::ScenarioInit == 0) { // 0xA8E7AC
			// The zero cell is the CellStruct at 0x89C818, which nothing
			// initializes.
			if (Type->SensorArray) { // +0x16C8
				SensorArrayDeactivate(CellStruct{0, 0}); // slot 318
			}
			if (Type->DetectDisguise) { // +0xD31
				DisguiseDetectorDeactivate(CellStruct{0, 0}); // slot 320
			}
			if ((Type->UndeploysInto == nullptr || !Type->ResourceGatherer) && !IsStrange()) { // +0x408, +0x5EC; slot 32
				UnmarkBaseSpacing();
			}
		}

		for (BuildingTypeClass const * upgrade : Upgrades) { // +0x5EC
			if (upgrade != nullptr && upgrade->IsThreatRatingNode) { // +0x1763
				threatNode = true;
				break;
			}
		}

		if (!Game::IsActive) { // 0xA8E9A0
			// Outside an active game the building is simply taken to have
			// left: TechnoClass's body, the threat node and the factory
			// queues are passed over.
			if (Type->LaserFencePost && Unsorted::ScenarioInit == 0) {
				LaserFenceFrame = 0; // +0x618
			}
			return true;
		}

		RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
		if (Type == rules->WallTower) { // +0x87C
			// The walls in the four straight directions join up again; an
			// undamaged one (no damage stage in OverlayData's high four
			// bits) is damaged by 200.
			for (int direction = 0; direction < 8; direction += 2) {
				CellStruct const offset = Unsorted::AdjacentCell[direction & 7]; // 0x89F688
				CellClass * const cell = MapClass::Instance.GetCellAt(
					CellStruct{static_cast<short>(offset.X + here.X), static_cast<short>(offset.Y + here.Y)});
				cell->UpdateWallConnections(false);
				if (cell->OverlayTypeIndex != -1 && OverlayTypeClass::Array.Items[cell->OverlayTypeIndex]->Wall // +0x44; 0xA83D84; +0x2A8
					&& cell->OverlayData < 0x10) { // +0x11E
					cell->DamageWall(200);
				}
			}
		}
		if (Type == rules->GDIGateOne || Type == rules->NodGateOne) { // +0x86C, +0x874
			MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(here.X - 1), here.Y})->UpdateWallConnections(false);
			MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(here.X + 3), here.Y})->UpdateWallConnections(false);
		}
		if (Type == rules->GDIGateTwo || Type == rules->NodGateTwo) { // +0x870, +0x878
			MapClass::Instance.GetCellAt(CellStruct{here.X, static_cast<short>(here.Y - 1)})->UpdateWallConnections(false);
			MapClass::Instance.GetCellAt(CellStruct{here.X, static_cast<short>(here.Y + 3)})->UpdateWallConnections(false);
		}

		if (Type->ToTile == nullptr) { // +0xE58
			// Every cell of the footprint and the ring around it counts
			// one blocking neighbour less.
			int const width = Type->GetFoundationWidth();
			int const height = Type->GetFoundationHeight(false);
			CellStruct temporary;
			CellStruct const origin = *GetMapCoords(&temporary); // slot 110
			for (int row = 0; row < height + 2; ++row) {
				for (int column = 0; column < width + 2; ++column) {
					CellStruct const at{static_cast<short>(static_cast<short>(origin.X - 1) + column),
						static_cast<short>(static_cast<short>(origin.Y - 1) + row)};
					--MapClass::Instance.GetCellAt(at)->BlockedNeighbours; // +0x122
				}
			}
		}

		if (TacticalClass::Instance != nullptr) { // 0x887324
			RectangleStruct rect;
			TacticalClass::Instance->RegisterDirtyArea(*GetRenderDimensions(&rect), false); // slot 75; 0x6D2790
		}
		if (Spotlight != nullptr) { // +0x600
			Spotlight->UnInit(); // slot 62
		}
		Owner->RemoveFactoryCount(this);
		Owner->RecheckTechTree = true; // +0x1FC
		Owner->RecalcCenter();
		if (Owner == HouseClass::CurrentPlayer) { // 0xA83D4C
			Seam::MapByte_880CF4 = true;
			MapClass::Instance.RedrawSidebar(0);
		}
		Owner->ForgetBaseNode(this); // 0x50A490
	}

	result = TechnoClass::Limbo(); // 0x6F6AC0
	if (threatNode) {
		Owner->AcquiredThreatNode();
	}
	// The original reads Type here even when it is null (a building
	// without a type in limbo); here nothing more is done then.
	if (Type == nullptr) {
		return result;
	}
	if (Type->Factory != AbstractType::None) { // +0xEB8
		Owner->Update_FactoriesQueues(Type->Factory, Type->Naval, 0); // +0xCCE
	}
	if (Type->LaserFencePost && Unsorted::ScenarioInit == 0) {
		LaserFenceFrame = 0;
	}
	return result;
}

// gamemd 0x441F60 BuildingClass::AfterDestruction() (?)
void BuildingClass::AfterDestruction()
{
	SHPStruct * image = nullptr;
	int frame = 0;
	if (Type->GetRubbleImage(&image, &frame)) { // +0x520; 0x45F160
		CellStruct const * offset = GetFoundationData(false); // slot 66
		CoordStruct render;
		CellStruct const origin = CellUnder(*GetRenderCoords(&render)); // slot 43

		// Every cell of the foundation loses what lay there: overlay 239
		// (0xEF) is put down and the rubble pointer cleared.
		while (offset->X != 0x7FFF || offset->Y != 0x7FFF) {
			CellStruct const at{static_cast<short>(offset->X + origin.X), static_cast<short>(offset->Y + origin.Y)};
			++offset;
			CellClass * const cell = MapClass::Instance.GetCellAt(at); // 0x5657A0
			cell->MarkForRedraw(); // 0x486E70
			cell->OverlayTypeIndex = 0xEF; // +0x44
			cell->Rubble = nullptr; // +0x40
			cell->RecalcAttributes(-1); // 0x47D2B0
			MapClass::Instance.ResetZones(cell->MapCoords); // +0x24; 0x56D460
			MapClass::Instance.RecalculateSubZones(cell->MapCoords); // 0x584550
			TechnoClass::BecomeUntargetable(cell); // 0x70D4A0
		}

		// The origin cell remembers the type; the area it covers on the
		// screen (both rectangles, Drawing::Union inlined) is redrawn.
		CellClass * const cell = MapClass::Instance.GetCellAt(origin);
		cell->Rubble = Type; // +0x40
		RectangleStruct shapeRect;
		RectangleStruct const * const shape = cell->ShapeRect(&shapeRect); // 0x47FDE0
		RectangleStruct containingRect;
		RectangleStruct const * const containing = cell->GetContainingRect(&containingRect); // 0x47FB90
		RectangleStruct both;
		Drawing::Union(&both, *containing, *shape);
		RectangleStruct const dirty(Point2D{both.X - DSurface::ViewBounds.X, both.Y - DSurface::ViewBounds.Y},
			both.Width, both.Height); // 0x886FA0, 0x886FA4; 0x45A130
		TacticalClass::Instance->RegisterDirtyArea(dirty, false); // 0x887324; 0x6D2790
		TacticalClass::Instance->RegisterCellAsVisible(MapClass::Instance.GetCellAt(origin)); // 0x6DA7D0
	}

	if (Type->CrateBeneath) { // +0x1767
		CoordStruct render;
		CellStruct const cell = CellUnder(*GetRenderCoords(&render)); // slot 43
		// Money (powerup 0) or powerup 0x14.
		MapClass::Instance.PlacePowerupCrate(cell, Type->CrateBeneathIsMoney ? 0 : 0x14); // +0x1769; 0x56BEC0
	}
}

#include "factory/factoryclass.h"
#include "lighting/lightsourceclass.h"
#include "object/pointerexpirednotification.h"
#include "target/targetindex.h"

// gamemd 0x43BCF0 BuildingClass::~BuildingClass()
// (from the disassembly)
// gamemd 0x459F20 BuildingClass::~BuildingClass() (deleting)
// (the vtable's entry: this destructor, then the memory freed when the
// flag's low bit is set, which `delete` does here)
BuildingClass::~BuildingClass()
{
	Audio8.EndLooping(); // +0x6B4; 0x406060
	Audio7.EndLooping(); // +0x6A0
	if (LightSource != nullptr) { // +0x614
		LightSource->Deactivate(false); // 0x554A80
		delete LightSource; // slot 8
		LightSource = nullptr;
	}
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	BuildingClass::Limbo(); // 0x445880, called directly
	BuildingClass * const self = this;
	int index = Array.FindItemIndex(self); // 0xA8EB40, slot 4
	if (index != -1) {
		Array.RemoveItem(index); // 0x45AE10
	}
	index = SecretLabs.FindItemIndex(self); // 0x8B41E0
	if (index != -1) {
		SecretLabs.RemoveItem(index);
	}
	DestroyNthAnim(BuildingAnimSlot::All); // 0x451E40 with -2
	// See the header for the missing type.
	if (Type != nullptr) {
		Type->ClearBuildUp(); // +0x520; 0x465AF0
	}
	for (AnimClass *& fire : DamageFireAnims) { // +0x5C8
		if (fire != nullptr) {
			fire->UnInit(); // slot 62
			fire = nullptr;
		}
	}
	if (Game::IsActive && Type != nullptr && Type->CloakGenerator) { // 0xA8E9A0; +0x16C7
		HasCloakingData = -1; // +0x6EB
		if (CloakRadius == 0) { // +0x6EC
			CloakRadius = Type->CloakRadiusInCells; // +0x1707, a dead store
		}
		NeedsRedraw = true; // +0x80
		CloakRadius = 1;
		BuildingClass::UpdateCloak(true); // 0x454DB0, called directly
	}
	// FirstActiveSWIdx and SecondActiveSWIdx inlined.
	if (Type != nullptr && (FirstActiveSWIdx() != -1 || SecondActiveSWIdx() != -1)) {
		Owner->UpdateSuperWeaponsUnavailable(); // +0x21C; 0x50AF10
	}
	if (Game::IsActive) {
		// The original writes through Owner unchecked here and tests it for
		// null three instructions later; here the write waits for an owner
		// too (a building that never had one changes nothing).
		if (Health != static_cast<int>(unknown_544) && Owner != nullptr) { // +0x6C, +0x544
			Owner->RecheckPower = true; // +0x5778
		}
		if (Game::IsActive && Type != nullptr) {
			if (Owner != nullptr) {
				Owner->RemoveTracking(this); // 0x4FF550
			}
			BuildingClass::Limbo();
		}
	}
	if (Factory != nullptr) { // +0x524
		delete Factory; // slot 8
	}
	Factory = nullptr;
	AbstractClass * const asAbstract = this;
	index = PointerExpiredNotification::NotifyInvalidAnim.Array.FindItemIndex(asAbstract); // 0xB0F5B8
	if (index != -1) {
		PointerExpiredNotification::NotifyInvalidAnim.Array.RemoveItem(index); // 0x45ADD0
	}
	index = PointerExpiredNotification::NotifyInvalidFactory.Array.FindItemIndex(asAbstract); // 0xB0F640
	if (index != -1) {
		PointerExpiredNotification::NotifyInvalidFactory.Array.RemoveItem(index);
	}
	// IndexClass::Remove_Index inlined on TargetIndex (0xB0E840), with
	// TargetIndex's copy of Search_For_Node (0x41C590).
	TargetIndex.Remove_Index(Fetch_ID()); // 0x410220
	Type = nullptr;
	IsAlive = false; // +0x90
	// Overpowerers (+0x66C) and Occupants (+0x684) give their storage back
	// and TechnoClass's destructor (0x6F4500) follows: the members' and the
	// base's destruction here, with the two sound handles' (0x405C00).
}
