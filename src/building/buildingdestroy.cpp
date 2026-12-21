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
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/gamma12.h"
#include "library/gamma3.h"
#include "library/gamma4.h"
#include "library/gamma5.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "power/powerclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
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
			// LIBRARY Gamma12 AIBaseNormal= (Ares 3.0).
			if ((Library::Points ? Library::Gamma12::AI_Base_Normal(Type)
								 : (Type->UndeploysInto == nullptr || !Type->ResourceGatherer))
				&& !IsStrange()) { // +0x408, +0x5EC; slot 32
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
		if constexpr (Library::Points) {
			// LIBRARY Delta3 (Phobos 0.3): an EWGates=/NSGates= gate's walls.
			Library::Delta3::Gate_Walls(Type, here);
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
			PowerClass::Instance.PowerNeedRedraw = true; // 0x880CF4, the map object's +0x150C
			MapClass::Instance.RedrawSidebar(0);
		}
		Owner->ForgetBaseNode(this); // 0x50A490
	}

	result = TechnoClass::Limbo(); // 0x6F6AC0
	if (threatNode) {
		Owner->AcquiredThreatNode();
	}
	// The executable reads Type here even when it is null (a building
	// without a type in limbo): a fault.
	if constexpr (Fixes::Enabled) {
		// FIX BuildingLimboNoType: the executable reads the factory kind of
		// a null type (a building without one in limbo, a fault); this
		// does nothing more then.
		if (Type == nullptr) {
			return result;
		}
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
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Rubble.Destroyed= (Ares 0.1): the building leaves
		// its rubble.
		Library::Gamma1::Leave_Rubble(this);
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
	// The type is read unchecked here and in the superweapon test below
	// (a fault without one).
	bool typed = true;
	if constexpr (Fixes::Enabled) {
		// FIX BuildingDestructorNoType: the executable reads a missing type
		// (+0x520) for ClearBuildUp and the superweapon test (a fault);
		// this skips both for a building without one.
		typed = Type != nullptr;
	}
	if (typed) {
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
	if (typed && (FirstActiveSWIdx() != -1 || SecondActiveSWIdx() != -1)) { // FIX BuildingDestructorNoType (as above)
		Owner->UpdateSuperWeaponsUnavailable(); // +0x21C; 0x50AF10
	}
	if (Game::IsActive) {
		// Owner is written through unchecked here and tested for null three
		// instructions later.
		bool owned = true;
		if constexpr (Fixes::Enabled) {
			// FIX BuildingDestructorNoOwner: the executable writes
			// RecheckPower through a missing owner (+0x21C, a fault) when the
			// health differs from unknown_544; this skips the write for a
			// building without one.
			owned = Owner != nullptr;
		}
		if (Health != static_cast<int>(unknown_544) && owned) { // +0x6C, +0x544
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

#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mission/missioncontrolclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "runtime/gamenew.h"
#include "runtime/randomizer.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "smudge/smudgetypeclass.h"

#include <cstring>

namespace {

// The middle of `cell` on the ground (height 0), the 16-bit cell numbers
// sign-extended and turned back into leptons as the executable inlines it.
CoordStruct CellMiddle(CellStruct const & cell)
{
	return CoordStruct{static_cast<int>(cell.X) * 256 + 0x80, static_cast<int>(cell.Y) * 256 + 0x80, 0};
}

// The (0x7FFF, 0x7FFF) entry that ends a foundation list.
bool IsListEnd(CellStruct const & cell)
{
	return cell.X == 0x7FFF && cell.Y == 0x7FFF;
}

} // namespace

// gamemd 0x4415F0 BuildingClass::Destory(unsigned, TechnoClass *, bool, CellStruct const &)
// (Ghidra's FUN_004415F0; slot 315 of BuildingClass's vtable. Read beside
// the disassembly.)
void BuildingClass::Destory(unsigned unused, TechnoClass * killer, bool noSurvivor, CellStruct const & cell)
{
	(void)unused;
	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230; +0x218

	for (AnimClass *& fire : DamageFireAnims) { // +0x5C8
		if (fire != nullptr) {
			fire->UnInit(); // slot 62
			fire = nullptr;
		}
	}

	if (DisplayProductionTo != 0) { // +0x210
		DisplayProductionTo = 0;
		if (Type->Radar) { // +0x16A4
			Owner->RadarVisibleTo = 0; // +0x21C; +0x54E4
			// The count is read once, the owner again for each building.
			int const count = Owner->Buildings.Count; // +0x78
			for (int i = 0; i < count; ++i) {
				BuildingClass const * const building = Owner->Buildings.Items[i]; // +0x6C
				if (building != nullptr && !building->InLimbo && building->Type->Radar) { // +0x81
					Owner->RadarVisibleTo |= building->DisplayProductionTo;
				}
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma4 SpyEffect.KeepRadar= (Ares 0.4).
				Owner->RadarVisibleTo |= Library::Gamma4::Kept_Radar(Owner);
			}
			MapClass::Instance.RedrawSidebar(2); // 0x87F7E8; 0x4F42F0
		}
	}

	if (Type->CloakGenerator) { // +0x16C7
		HasCloakingData = -1; // +0x6EB
		if (CloakRadius == 0) { // +0x6EC
			CloakRadius = Type->CloakRadiusInCells; // +0x1707, a dead store (kept)
		}
		NeedsRedraw = true; // +0x80
		CloakRadius = 1;
		UpdateCloak(true); // slot 260
	}

	if (Type->LaserFencePost) { // +0x16BE
		RemoveLaserFences(1); // 0x452A40
	}

	if (Type->RevealToAll && !Owner->IsControlledByCurrentPlayer()) { // +0x5EE; 0x50B6F0
		vt_entry_48C(false, false, true, HouseClass::CurrentPlayer); // slot 291; 0xA83D4C
	}

	if (GetTechnoType()->DieSound.Count == 0) { // slot 33; +0x520
		CoordStruct const at = Location; // +0x9C
		VocClass::PlayAtPos(RulesClass::Instance->BuildingDieSound, at, 0); // +0x6E8; 0x750E20
	}

	// A burn or a crater under a big foundation. The two draws over the
	// width and the height beyond 2 are not used (kept).
	if (Type->GetFoundationWidth() >= 2 && Type->GetFoundationHeight(false) >= 2) { // 0x45EC90, 0x45ECA0
		if (Type->GetFoundationWidth() > 2) {
			random.RandomRanged(0, Type->GetFoundationWidth() - 2);
		}
		if (Type->GetFoundationHeight(false) > 2) {
			random.RandomRanged(0, Type->GetFoundationHeight(false) - 2);
		}
		int const roll = random.RandomRanged(0, 99);
		CoordStruct const middle = CellMiddle(CellUnder(Location));
		if (roll < 50) {
			SmudgeTypeClass::CreateRandomBurn(middle, 100, 100, true); // 0x6B59A0
		} else {
			SmudgeTypeClass::CreateRandomCrater(middle, 100, 100, true); // 0x6B5C90
		}
	}

	// One explosion near each foundation cell, the cell taken from where
	// the building is drawn (slot 43, asked for every cell).
	CellStruct const * offset = &cell;
	while (!IsListEnd(*offset)) {
		CellStruct const step = *offset;
		++offset;
		CoordStruct buffer;
		CellStruct const drawn = CellUnder(*GetRenderCoords(&buffer)); // slot 43
		CellStruct const at{static_cast<short>(drawn.X + step.X), static_cast<short>(drawn.Y + step.Y)};
		if (Type->Explosion.Count <= 0) { // +0x73C
			continue;
		}
		int const height = Location.Z;
		CoordStruct near;
		MapClass::GetRandomCoordsNear(near, CellMiddle(at), 0x40, false); // 0x49F420
		CoordStruct const where{near.X, near.Y, near.Z + height};
		// The two draws follow only a block operator new gave (an
		// AnimClass of 0x1C8 bytes).
		if (GameNewWorks<AnimClass>) {
			int const delay = random.RandomRanged(0, 3);
			unsigned const pick = static_cast<unsigned>(random.Random()) % static_cast<unsigned>(Type->Explosion.Count); // +0x72C
			GameNew<AnimClass>(Type->Explosion.Items[pick], where, delay, 1, 0x600u, 0, false); // 0x421EA0
		}
	}

	// An exploding building sets fire to exploding overlay beside it
	// (north, east, south, west: the table at 0x818CB8).
	// LIBRARY Delta4 Explodes.DuringBuildup=no (Phobos 0.4): not while built
	// up or sold.
	if (Library::Points ? Library::Delta4::Explodes(this) : Type->Explodes) { // +0xD15
		static constexpr int Directions[4] = {0, 2, 4, 6};
		for (int const direction : Directions) {
			CoordStruct const from = Location;
			CoordStruct beside;
			MapClass::AdjacentCoordsAtHeight(beside, from, direction); // 0x49F550
			Point2D const there{beside.X, beside.Y};
			if (MapClass::Instance.GetTargetCell(there)->OverlayTypeIndex == -1) { // 0x565730; +0x44
				continue;
			}
			int const overlay = MapClass::Instance.GetTargetCell(there)->OverlayTypeIndex;
			if (!OverlayTypeClass::Array.Items[overlay]->Explodes || !GameNewWorks<AnimClass>) { // 0xA83D84; +0x2B0
				continue;
			}
			int const delay = random.RandomRanged(1, 3);
			int const index = AnimTypeClass::FindIndex("FIRE3"); // 0x818E00; 0x427CB0
			// AnimTypeClass's array is indexed with the answer unchecked:
			// without a FIRE3 type, the word before the array.
			AnimTypeClass * fire;
			if constexpr (Fixes::Enabled) {
				// FIX BuildingDestroyNoFire3: the executable reads the word
				// before the animation type array when there is no FIRE3
				// type; this gives the animation no type (the constructor
				// then removes it at once).
				fire = index >= 0 ? AnimTypeClass::ArrayItems[index] : nullptr; // 0x8B4154
			} else {
				fire = AnimTypeClass::ArrayItems[index]; // 0x8B4154
			}
			GameNew<AnimClass>(fire, beside, delay + 3, 1, 0x600u, 0, false);
		}
	}

	// The stored ore spills, one unit at a time (the owner's storage loses
	// it too), onto cells 256..768 leptons away. fcomp against 1.0f
	// (0x7E2AC8) with the C0 flag: an amount that is not a number stops.
	// LIBRARY Gamma5 TiberiumSpill= (Ares 0.5): only with it; without, the
	// load leaves the owner with the building.
	while (Tiberium.GetTotalAmount() >= 1.0f // +0x33C; 0x6C9650
		&& (!Library::Points || Library::Gamma5::Building_Spills(this))) {
		int const slot = Tiberium.FirstUsedSlot(); // 0x6C9820
		Tiberium.RemoveAmount(1.0f, slot); // 0x6C96B0
		Owner->OwnedTiberium.RemoveAmount(1.0f, slot); // +0x2FC
		int const distance = random.RandomRanged(0x100, 0x300);
		CoordStruct const from = Location;
		CoordStruct spill;
		MapClass::GetRandomCoordsNear(spill, from, distance, true);
		MapClass::Instance.GetTargetCell(Point2D{spill.X, spill.Y})->IncreaseTiberium(slot, 1); // 0x487190
	}

	// The screen shake: the cost (slot 33 of the type) over [AudioVisual]
	// ShakeScreen goes to 0x48DED0 when above 0, an empty function in this
	// build (dropped). With ShakeScreen 0 the division faults.
	int const cost = Type->GetActualCost(Owner);
	if constexpr (Fixes::Enabled) {
		// FIX BuildingDestroyShakeScreenZero: the executable divides the
		// cost by [AudioVisual] ShakeScreen, a divide fault for 0; this
		// divides nothing (the shake is an empty function).
		(void)cost;
	} else {
		int volatile const shake = cost / RulesClass::Instance->ShakeScreen; // idiv +0x5C8 (0x8871E0)
		(void)shake;
	}
	if constexpr (Library::Points) {
		// LIBRARY Beta4 [AudioVisual] ShakeScreen= (NPatch Extended, NPSE
		// 2.0): the shake made.
		Library::Beta4::Destroyed_Shake(this);
	}

	// The C4 timer: at once for a building being sold or one that
	// explodes, whose state animation also stops; otherwise 8 frames.
	// Modelling: the timers' clock word (+0x52C) takes an uninitialized
	// stack word in the executable (garbage C++ cannot reproduce, read by
	// nothing: the clock carries no data); it is left alone.
	// LIBRARY Delta4 Explodes.DuringBuildup=no (Phobos 0.4).
	if (GetCurrentMission() == Mission::Selling || (Library::Points ? Library::Delta4::Explodes(this) : Type->Explodes)) { // slot 97
		C4Timer.Start(0); // +0x528; 0xA8ED84
		Animation.Rate = 0; // +0x10C
		Animation.Timer.Start(0); // +0x100
	} else {
		C4Timer.Start(8);
	}

	if (Type->DestroyAnim.Count > 0) { // +0x758
		unsigned const pick = static_cast<unsigned>(random.Random()) % static_cast<unsigned>(Type->DestroyAnim.Count); // +0x748
		AnimTypeClass * const kind = Type->DestroyAnim.Items[pick];
		if (kind != nullptr) {
			AnimClass * anim = nullptr;
			if (GameNewWorks<AnimClass>) {
				CoordStruct buffer;
				anim = GameNew<AnimClass>(kind, *GetRenderCoords(&buffer), 0, 1, 0x600u, 0, false); // slot 43
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 (Ares 0.1): in the owner's colours.
				Library::Gamma1::Note_Destroy_Anim(anim, Owner);
			}
			// The palette is written into the animation unchecked (a null
			// one when operator new failed).
			bool write = GetTechnoType()->Palette != nullptr; // +0xDF0
			if constexpr (Fixes::Enabled) {
				// FIX BuildingDestroyAnimNoMemory: the executable writes the
				// palette through the null answer of a failed animation
				// allocation (a fault); this writes nothing then.
				write = write && anim != nullptr;
			}
			if (write) {
				anim->LightConvert = GetRemapColour(); // slot 121; +0xD4
				if (Type->PaletteFile[0] != '\0') { // +0xDD0
					std::strncpy(anim->PaletteName, Type->PaletteFile, 0x20); // +0xDC; 0x7C91D0
				}
			}
		}
	}

	// The smoke over the wreck: one of the type's Smoke particle systems
	// (BehavesLike 0), gathered last first into a local vector (0x45AD80,
	// growth step 10).
	DynamicVectorClass<ParticleSystemTypeClass *> smokes;
	for (int i = GetTechnoType()->DestroyParticleSystems.Count - 1; i >= 0; --i) { // +0x7A4
		if (GetTechnoType()->DestroyParticleSystems.Items[i]->BehavesLike == 0) { // +0x798; +0x2B4
			smokes.AddItem(GetTechnoType()->DestroyParticleSystems.Items[i]);
		}
	}
	if (FiringParticleSystem == nullptr && smokes.Count > 0 && GetHeight() > -10) { // +0x320; slot 114
		CoordStruct const offset = GetTechnoType()->DestroySmokeOffset; // +0x7C0
		// Modelling: in the executable the draw follows the block operator
		// new gave (0x100 bytes) and is skipped when that fails; here a
		// failed allocation (out of memory only) comes after the draw.
		CoordStruct const at{Location.X + offset.X, Location.Y + offset.Y, Location.Z + offset.Z};
		int const pick = random.RandomRanged(0, smokes.Count - 1);
		FiringParticleSystem = GameNew<ParticleSystemClass>(smokes.Items[pick], at, nullptr, this, CoordStruct{0, 0, 0},
			nullptr); // 0x62DC50; 0x89C848
	}

	Health = 0; // +0x6C
	if (noSurvivor) {
		NoCrew = true; // +0x6E0
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): a Hospital's or Armory's infantry out.
		Library::Gamma1::Eject_Trainees(this);
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma10 (Ares 0.E): a tunnel entrance's occupants to
		// another entrance; the last one's die with it (KillPassengers,
		// the killer credited).
		Library::Gamma10::Entrance_Lost(this);
	}
	EjectSurvivors(C4AppliedBy); // +0x540; 0x442D90
	KillPassengers(killer); // 0x707CB0
}

// gamemd 0x442D90 BuildingClass::EjectSurvivors(TechnoClass *) (?)
// (Ghidra's FUN_00442D90. Read beside the disassembly.)
void BuildingClass::EjectSurvivors(TechnoClass * source)
{
	static CoordStruct const Zero{0, 0, 0}; // 0x89C848
	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230; +0x218

	CellStruct buffer;
	CellStruct const here = *GetMapCoords(&buffer); // slot 110
	CellStruct const * offset = GetFoundationData(false); // slot 66
	int weight = C4AppliedBy != nullptr ? 1 : 2; // +0x540
	if (HasBeenCaptured) { // +0x6E3
		weight += 6;
	}
	int survivors = GetCrewCount(); // slot 180
	if constexpr (Library::Points) {
		// LIBRARY Gamma7 (Ares 0.A): a sale's crew is out already.
		if (Library::Gamma7::Crew_Out(this)) {
			survivors = 0;
		}
		// LIBRARY Delta6 PreventCrewEscape= (Phobos 0.5).
		if (Library::Delta6::Crew_Prevented(this)) {
			survivors = 0;
		}
	}

	if ((Type->UnitAbsorb || Type->InfantryAbsorb) && Passengers.NumPassengers > 0) { // +0x16AE, +0x16AF; +0x114
		for (FootClass * passenger = Passengers.RemoveFirstPassenger(); passenger != nullptr;
			 passenger = Passengers.RemoveFirstPassenger()) { // 0x473430
			// One foundation cell per passenger, stepping on past the
			// list's end when there are more passengers than cells (the
			// survivors below then read on beyond it).
			CellStruct const step = *offset;
			if constexpr (Fixes::Enabled) {
				// FIX BuildingEjectFoundationBound: the executable steps on
				// past the foundation's end marker with more passengers
				// than cells, reading past the list here and in the
				// survivors' walk; this uses the end entry again, which
				// the survivors find.
				if (!IsListEnd(step)) {
					++offset;
				}
			} else {
				++offset;
			}
			CellStruct const at{static_cast<short>(here.X + step.X), static_cast<short>(here.Y + step.Y)};
			CoordStruct spot{static_cast<int>(at.X) * 256 + 0x80, static_cast<int>(at.Y) * 256 + 0xA4, 0};
			// The place on that cell is worked out and not used (kept): the
			// passenger comes out at the building's Location.
			if (passenger->WhatAmI() == AbstractType::Unit) { // slot 11
				CoordStruct centre;
				spot = *MapClass::Instance.GetTargetCell(Point2D{spot.X, spot.Y})->GetCoords(&centre); // cell slot 18
			} else {
				CoordStruct free;
				spot = *MapClass::Instance.GetTargetCell(Point2D{spot.X, spot.Y})
							->FindInfantrySubposition(&free, spot, false, false, false); // 0x481180
			}
			(void)spot;

			++Unsorted::ScenarioInit; // 0xA8E7AC
			passenger->OnBridge = OnBridge; // +0x8C
			CoordStruct out = Location; // +0x9C
			CoordStruct ground;
			out.Z = GetCell()->GetCoords(&ground)->Z; // slot 111, cell slot 18
			if (!NoCrew && passenger->Unlimbo(out, static_cast<DirType>((((PrimaryFacing.Current().Raw >> 7) + 1) >> 1) & 0xFF))) { // +0x6E0; +0x388; slot 54
				if (!passenger->CountedAsOwnedSpecial) { // +0x438
					// Counted as infantry whatever it is (kept).
					++passenger->Owner->OwnedInfantry; // +0x2F4
					passenger->CountedAsOwnedSpecial = true;
				}
				passenger->Absorbed = false; // +0x439
				passenger->Scatter(Zero, true, false); // slot 93
				if (!Owner->IsControlledByHuman()) { // 0x50B730
					passenger->QueueMission(Mission::Hunt, false); // slot 122
				}
			} else {
				TechnoClass * const destroyer = source != nullptr
						&& (source->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
					? source
					: nullptr; // +0x14
				passenger->RegisterDestruction(destroyer); // slot 56
				passenger->UnInit(); // slot 62
			}
			--Unsorted::ScenarioInit;
		}
	}

	if (survivors == 0) {
		return;
	}
	while (!IsListEnd(*offset)) {
		CellStruct const at{static_cast<short>(here.X + offset->X), static_cast<short>(here.Y + offset->Y)};
		++offset;
		CellClass * const cell = MapClass::Instance.GetCellAt(at); // 0x5657A0

		if (!Owner->IsGameOver && survivors > 0 && random.RandomRanged(0, weight) == 1) { // +0x1F6
			InfantryTypeClass * const crew = GetCrew(); // slot 195
			InfantryClass * const soldier = crew != nullptr ? GameNew<InfantryClass>(crew, Owner) : nullptr; // 0x517A50
			// A debug print (0x4068E0, empty) follows; it reads the
			// soldier's type unchecked, so the executable faults when no
			// soldier was made (no crew type, or no memory).
			if constexpr (Fixes::Enabled) {
				// FIX BuildingSurvivorNoSoldier: the executable reads the
				// type of a null soldier for the print (a fault); this
				// leaves the read out.
			} else {
				bool skipped = false;
				if constexpr (Library::Points) {
					// LIBRARY Gamma3 (0.3): no print for a survivor not
					// made.
					skipped = Library::Gamma3::Survivor_Print_Skipped(soldier);
				}
				if (skipped) {
				} else {
					InfantryTypeClass * volatile const * const type = &soldier->Type; // +0x6C0
					(void)*type;
				}
			}
			if (soldier != nullptr) {
				if (HasBuildUp && soldier->Type->Nominal) { // +0x6E9; +0x6C0, +0xC9E
					soldier->Technician = true; // +0x6D9
				}
				++Unsorted::ScenarioInit;
				CoordStruct const spot{static_cast<int>(at.X) * 256 + 0x80, static_cast<int>(at.Y) * 256 + 0xA4, 0};
				CoordStruct free;
				CoordStruct const place = *MapClass::Instance.GetTargetCell(Point2D{spot.X, spot.Y})
												->FindInfantrySubposition(&free, spot, false, false, false);
				bool const none = place.X == Zero.X && place.Y == Zero.Y && place.Z == Zero.Z;
				if (none || !soldier->Unlimbo(place, static_cast<DirType>(0))) { // slot 54
					delete soldier; // slot 8
				} else {
					--survivors;
					soldier->Health = random.RandomRanged(5, soldier->Type->Strength); // +0x6C; +0xA0
					soldier->Scatter(Zero, true, false); // slot 93
					if (source != nullptr && !Owner->CanOverpower(source)) { // 0x4F9AF0
						soldier->QueueMission(Mission::Attack, false); // slot 122
						soldier->SetTarget(source); // slot 242
					} else if (Owner->IsControlledByHuman()) {
						soldier->QueueMission(Mission::Move, false);
					} else {
						soldier->QueueMission(Mission::Hunt, false);
					}
				}
				--Unsorted::ScenarioInit;
			}
		}

		if (cell->IsClearToMove(1, true, true, -1, static_cast<MovementZone>(0), -1, true)) { // 0x4834A0
			int const roll = random.RandomRanged(0, 99);
			CoordStruct near;
			MapClass::GetRandomCoordsNear(near, CellMiddle(at), 0x80, false); // 0x49F420
			CoordStruct const mark = CellMiddle(CellUnder(near));
			if (roll < 50) {
				SmudgeTypeClass::CreateRandomBurn(mark, 100, 100, false); // 0x6B59A0
			} else {
				SmudgeTypeClass::CreateRandomCrater(mark, 100, 100, false); // 0x6B5C90
			}
		}
	}
}
