// CellClass: the vein overlay (overlay type 0x7E) and what a collapsed
// bridge does to the things under it. Converted from the pseudocode and,
// where it is degraded (0x485AF0's rectangle arithmetic, the arguments of
// the slot 107 calls), from the disassembly.
#include "cell/cellclass.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "drawing/drawing.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "ground/groundtype.h"
#include "graphics/surface.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "pending/seams_lower.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "terrain/veinholemonsterclass.h"
#include "types/technotypeclass.h"

namespace {

// The overlay type index the vein code is written against.
constexpr int VeinOverlay = 0x7E;

bool Is_Veins_Type(int overlay)
{
	return OverlayTypeClass::ArrayItems[overlay]->IsVeins; // +0x2AE
}

// Water, rock, ice and beach: land veins never grow on or next to.
bool Is_Vein_Hostile_Land(LandType land)
{
	return land == LandType::Water || land == LandType::Rock || land == LandType::Ice || land == LandType::Beach;
}

// |n| as the executable computes it (cdq / xor / sub: the most negative
// number stays as it is).
int Abs_Wrapping(int n)
{
	unsigned const sign = static_cast<unsigned>(n >> 31);
	return static_cast<int>((static_cast<unsigned>(n) ^ sign) - sign);
}

} // namespace

// gamemd 0x485390 CellClass::GetVeinNeighbours() const (?)
unsigned CellClass::GetVeinNeighbours() const
{
	unsigned mask = 0;
	for (int i = 0; i < 4; ++i) {
		CellStruct const & step = Unsorted::AdjacentCell[(i * 2) & 7]; // 0x89F688
		CellStruct const where{static_cast<short>(MapCoords.X + step.X), static_cast<short>(MapCoords.Y + step.Y)};
		CellClass const * const cell = MapClass::Instance.GetCellAt(where);
		int const overlay = cell->OverlayTypeIndex;
		if (overlay == -1) {
			continue;
		}
		if (cell->SlopeIndex != 0 && !Is_Veins_Type(overlay)) {
			continue;
		}
		if (overlay == VeinOverlay) {
			// The vein overlay itself counts only from frame 0x30 on.
			if (cell->OverlayData < 0x30) {
				continue;
			}
		} else if (!Is_Veins_Type(overlay)) {
			continue;
		}
		mask |= 1u << i;
	}
	return mask;
}

// gamemd 0x485460 CellClass::CanVeinsGrowHere() const (?)
bool CellClass::CanVeinsGrowHere() const
{
	if (SlopeIndex >= 5 || Is_Vein_Hostile_Land(Land)) {
		return false;
	}
	if (OverlayTypeIndex != -1 && !Is_Veins_Type(OverlayTypeIndex)) {
		return false;
	}
	for (unsigned facing = 0; facing < 8; facing += 2) {
		CellStruct const & step = Unsorted::AdjacentCell[facing & 7];
		CellStruct const where{static_cast<short>(MapCoords.X + step.X), static_cast<short>(MapCoords.Y + step.Y)};
		CellClass const * const cell = MapClass::Instance.GetCellAt(where);
		bool const veinless = cell->OverlayTypeIndex == -1 || !Is_Veins_Type(cell->OverlayTypeIndex);
		// A steep ramp without veins next to a flat cell.
		if (cell->SlopeIndex > 4 && SlopeIndex == 0 && veinless) {
			return false;
		}
		if (Is_Vein_Hostile_Land(cell->Land)) {
			return false;
		}
		if (cell->OverlayTypeIndex != -1 && !Is_Veins_Type(cell->OverlayTypeIndex)) {
			return false;
		}
	}
	return true;
}

// gamemd 0x486920 CellClass::ActivateVeins()
void CellClass::ActivateVeins()
{
	if (OverlayTypeIndex != VeinOverlay || OverlayData < 0x30 || SlopeIndex != 0
		|| (Flags & static_cast<unsigned>(CellFlag::AnimAttached)) != 0) {
		return;
	}
	// The cell's conditions are not asked again: every object that
	// qualifies gets its own animation.
	for (ObjectClass * object = FirstObject; object != nullptr; object = object->NextObject) {
		if (object->GetHeight() >= 6) { // slot 114
			continue;
		}
		if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
			continue;
		}
		TechnoClass * const techno = static_cast<TechnoClass *>(object);
		if (techno->GetTechnoType()->ImmuneToVeins) { // slot 33; +0xC91
			continue;
		}
		if (techno->HasAbility(8)) {
			continue;
		}
		Point2D const centre{0x80, 0x80};
		int const z = GetFloorHeight(centre);
		CoordStruct const at{MapCoords.X * 256, MapCoords.Y * 256, z};
		// [AudioVisual] VeinAttack. The flag is set whether or not the
		// allocation gave an animation.
		GameNew<AnimClass>(RulesClass::Instance->VeinAttack, at, 0, 1, 0x600u, 0, false); // +0xE8
		Flags |= static_cast<unsigned>(CellFlag::AnimAttached);
	}
}

// gamemd 0x485AF0 CellClass::GrowVeins() (?)
void CellClass::GrowVeins()
{
	if (!CanVeinsGrowHere()) {
		return;
	}
	// What has to be drawn again: the cell's pictures before the change,
	// joined later with those after it. (The executable inlines 0x487F40
	// twice here; the second union starts from an empty rectangle.)
	RectangleStruct shape;
	RectangleStruct containing;
	RectangleStruct both;
	RectangleStruct redraw{0, 0, 0, 0};
	ShapeRect(&shape);
	GetContainingRect(&containing);
	Drawing::Union(&both, containing, shape);
	Drawing::Union(&redraw, RectangleStruct{redraw}, both);

	RadarClass::Instance.QueueCell(&MapCoords);
	OverlayTypeIndex = VeinOverlay;
	Randomizer & random = ScenarioClass::Instance->Random; // +0x218
	if (SlopeIndex == 0) {
		OverlayData = static_cast<unsigned char>(Abs_Wrapping(random.Random()) % 3 + 0x30);
		for (int facing = 0; facing < 8; facing += 2) {
			CellClass * const cell = GetNeighbourCell(static_cast<FacingType>(facing));
			int const overlay = cell->OverlayTypeIndex;
			// A neighbour that is the centre of veins already (frame 0x30
			// or more), or holds another veins-type overlay, is left alone.
			if (overlay == VeinOverlay) {
				if (cell->OverlayData >= 0x30) {
					continue;
				}
			} else if (overlay != -1 && Is_Veins_Type(overlay)) {
				continue;
			}
			if (cell->SlopeIndex == 0) {
				// A flat neighbour shows the edge picture for the sides
				// its own neighbours hold veins on: three pictures a side
				// mask. One that shows the right picture already (or
				// whose mask is over 15) is only sent to the radar.
				unsigned const mask = cell->GetVeinNeighbours();
				bool const settled = cell->OverlayTypeIndex != -1
					&& (static_cast<int>(mask) > 0xF || static_cast<unsigned>(cell->OverlayData / 3) == mask);
				if (!settled) {
					RectangleStruct before{0, 0, 0, 0};
					cell->ShapeRect(&shape);
					cell->GetContainingRect(&containing);
					Drawing::Union(&both, containing, shape);
					Drawing::Union(&before, RectangleStruct{before}, both);

					cell->OverlayTypeIndex = VeinOverlay;
					// The remainder first, then its magnitude; the mask
					// times three is added in a byte.
					int const pick = Abs_Wrapping(random.Random() % 3);
					cell->OverlayData = static_cast<unsigned char>(pick + static_cast<unsigned char>(mask * 3));
					cell->RecalcAttributes(-1);

					RectangleStruct after;
					cell->GetContainingRect(&containing);
					cell->ShapeRect(&shape);
					Drawing::Union(&after, containing, shape);
					RectangleStruct all;
					Drawing::Union(&all, before, after);
					TacticalClass::Instance->RegisterDirtyArea(
						RectangleStruct{all.X - DSurface::ViewBounds.X, all.Y - DSurface::ViewBounds.Y, all.Width, all.Height},
						false);
				}
			} else {
				// A ramp gets one of the ramp's two vein pictures. Quirk
				// kept: the rectangle is taken before and after the
				// change, but the cell's attributes are not worked out
				// again here.
				RectangleStruct before{0, 0, 0, 0};
				cell->ShapeRect(&shape);
				cell->GetContainingRect(&containing);
				Drawing::Union(&both, containing, shape);
				Drawing::Union(&before, RectangleStruct{before}, both);

				cell->OverlayTypeIndex = VeinOverlay;
				cell->OverlayData = static_cast<unsigned char>(
					(Abs_Wrapping(random.Random()) & 1) + cell->SlopeIndex * 2 + 0x33);

				cell->ShapeRect(&shape);
				cell->GetContainingRect(&containing);
				Drawing::Union(&both, containing, shape);
				RectangleStruct all;
				Drawing::Union(&all, before, both);
				TacticalClass::Instance->RegisterDirtyArea(
					RectangleStruct{all.X - DSurface::ViewBounds.X, all.Y - DSurface::ViewBounds.Y, all.Width, all.Height},
					false);
			}
			RadarClass::Instance.QueueCell(&cell->MapCoords);
		}
		ActivateVeins();
	} else {
		OverlayData = static_cast<unsigned char>((Abs_Wrapping(random.Random()) & 1) + SlopeIndex * 2 + 0x33);
	}

	ShapeRect(&shape);
	GetContainingRect(&containing);
	Drawing::Union(&both, containing, shape);
	RectangleStruct all;
	Drawing::Union(&all, redraw, both);
	TacticalClass::Instance->RegisterDirtyArea(
		RectangleStruct{all.X - DSurface::ViewBounds.X, all.Y - DSurface::ViewBounds.Y, all.Width, all.Height}, false);
	RecalcAttributes(-1);
}

// gamemd 0x487A10 CellClass::KillStranded(bool) (?)
void CellClass::KillStranded(bool jumpjets)
{
	auto const kill = [](ObjectClass * object) {
		int damage = object->Health; // +0x6C
		object->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, true, nullptr); // slot 91; +0xFA8
	};

	ObjectClass * next = FirstObject;
	while (ObjectClass * const object = next) {
		// The next link is read before the object is hurt.
		next = object->NextObject;
		// Slot 107 with (this cell, facing -1, level -1, no source, the
		// bridge): 7 is "cannot be here".
		if (object->IsCellOccupied(this, static_cast<FacingType>(-1), -1, nullptr, true) == 7) {
			kill(object);
			continue;
		}
		if (jumpjets && (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
			&& static_cast<TechnoClass *>(object)->GetTechnoType()->JumpJet) { // +0xD94
			kill(object);
			continue;
		}
		if (object->WhatAmI() == AbstractType::Aircraft) {
			kill(object);
		}
	}

	Point2D const centre{0x80, 0x80};
	CoordStruct const here{MapCoords.X * 256 + 0x80, MapCoords.Y * 256 + 0x80, GetFloorHeight(centre)};
	for (int dx = -2; dx < 3; ++dx) {
		for (int dy = -2; dy < 3; ++dy) {
			CellStruct const where{static_cast<short>(MapCoords.X + dx), static_cast<short>(MapCoords.Y + dy)};
			CellClass * const cell = MapClass::Instance.GetCellAt(where);
			if (cell == this) {
				continue;
			}
			// Here the next link is read after the object was hurt, as
			// in the original.
			for (ObjectClass * object = cell->FirstObject; object != nullptr; object = object->NextObject) {
				if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
					continue;
				}
				FootClass * const foot = static_cast<FootClass *>(object);
				// A foot without a locomotor raises E_POINTER in the
				// executable; here it is passed over.
				if (foot->Locomotor == nullptr) { // +0x674
					continue;
				}
				if (foot->Locomotor->Is_Moving_Here(here) // ILocomotion +0xA0
					&& foot->IsCellOccupied(this, static_cast<FacingType>(-1), -1, nullptr, true) == 7) {
					kill(foot);
				}
			}
		}
	}
}

// gamemd 0x487C10 CellClass::IsGroundBuildable() const (?)
bool CellClass::IsGroundBuildable() const
{
	if (SlopeIndex != 0) { // +0x11C
		return false;
	}
	if (Game::IsActive) { // 0xA8E9A0
		for (ObjectClass const * object = FirstObject; object != nullptr; object = object->NextObject) {
			if (object->WhatAmI() == AbstractType::Building) { // slot 11
				return false;
			}
		}
	}
	return GroundType::Array[static_cast<int>(Land)].Buildable; // 0x89EA60, 0x24 bytes an entry
}

// gamemd 0x486D90 CellClass::GetBaseSpacerNeighbours(int) const (?)
// (Ghidra's FUN_00486D90. Named by behavior.)
unsigned CellClass::GetBaseSpacerNeighbours(int houseIndex) const
{
	unsigned const mask = 1u << (static_cast<unsigned>(houseIndex) & 0x1F); // shl by cl
	if ((mask & BaseSpacerOfHouses) == 0) { // +0xDC
		return 0xFFFFFFFFu;
	}
	unsigned neighbours = 0;
	for (int facing = 0; facing < 8; ++facing) {
		// GetNeighbourCell inlined, with its "out of range gives the cell
		// itself" branch (never taken here).
		CellClass const * const cell = GetNeighbourCell(static_cast<FacingType>(facing));
		if ((cell->BaseSpacerOfHouses & mask) != 0) {
			neighbours |= 1u << facing;
		}
	}
	return neighbours;
}

// gamemd 0x485590 CellClass::RemoveVeins() (?)
// (Ghidra's FUN_00485590. Named by behavior; the rectangle arithmetic and
// the objects of the calls are from the disassembly.)
void CellClass::RemoveVeins()
{
	// What has to be drawn again: the cell's pictures before the change,
	// joined at the end with those after it. (The executable inlines
	// 0x487F40 twice here; the second union starts from an empty
	// rectangle.)
	RectangleStruct shape;
	RectangleStruct containing;
	RectangleStruct both;
	RectangleStruct redraw{0, 0, 0, 0};
	ShapeRect(&shape);
	GetContainingRect(&containing);
	Drawing::Union(&both, containing, shape);
	Drawing::Union(&redraw, RectangleStruct{redraw}, both);

	Randomizer & random = ScenarioClass::Instance->Random; // +0x218
	OverlayData = 0; // +0x11E
	unsigned const mask = GetVeinNeighbours();
	if (mask == 0 || SlopeIndex != 0) { // +0x11C
		OverlayTypeIndex = -1; // +0x44
	} else {
		// The remainder first, then its magnitude; the mask times three is
		// added in a byte.
		int const pick = Abs_Wrapping(random.Random() % 3);
		OverlayData = static_cast<unsigned char>(pick + static_cast<unsigned char>(mask * 3));
	}
	RadarClass::Instance.QueueCell(&MapCoords);

	for (int facing = 0; facing < 8; facing += 2) {
		CellClass * const cell = GetNeighbourCell(static_cast<FacingType>(facing));
		// Only a flat neighbour that shows a vein edge.
		if (cell->SlopeIndex != 0 || cell->OverlayTypeIndex != VeinOverlay || cell->OverlayData >= 0x30) {
			continue;
		}
		unsigned const edges = cell->GetVeinNeighbours();
		RectangleStruct before{0, 0, 0, 0};
		cell->ShapeRect(&shape);
		cell->GetContainingRect(&containing);
		Drawing::Union(&both, containing, shape);
		Drawing::Union(&before, RectangleStruct{before}, both);

		if (edges == 0) {
			cell->OverlayTypeIndex = -1;
		} else {
			int const pick = Abs_Wrapping(random.Random() % 3);
			cell->OverlayData = static_cast<unsigned char>(pick + static_cast<unsigned char>(edges * 3));
		}
		cell->RecalcAttributes(-1);

		RectangleStruct after;
		cell->ShapeRect(&shape);
		cell->GetContainingRect(&containing);
		Drawing::Union(&after, containing, shape);
		RectangleStruct all;
		Drawing::Union(&all, before, after);
		// RectangleStruct(TopLeft() - the view's corner, width, height).
		TacticalClass::Instance->RegisterDirtyArea(
			RectangleStruct{all.X - DSurface::ViewBounds.X, all.Y - DSurface::ViewBounds.Y, all.Width, all.Height}, false);
		RadarClass::Instance.QueueCell(&cell->MapCoords);
	}

	ShapeRect(&shape);
	GetContainingRect(&containing);
	Drawing::Union(&both, containing, shape);
	RectangleStruct all;
	Drawing::Union(&all, redraw, both);
	TacticalClass::Instance->RegisterDirtyArea(
		RectangleStruct{all.X - DSurface::ViewBounds.X, all.Y - DSurface::ViewBounds.Y, all.Width, all.Height}, false);
	RecalcAttributes(-1);
}

// gamemd 0x486E30 CellClass::ReduceVeins() (?)
// (Ghidra's FUN_00486E30. Named by behavior.)
int CellClass::ReduceVeins()
{
	VeinholeMonsterClass * const monster = VeinholeMonsterClass::GetVeinholeMonsterAt(&MapCoords); // +0x24
	if (monster != nullptr) {
		Seam::VeinholeMonsterClass_RemoveFrom(monster, this); // 0x74EF10
		return 0;
	}
	// Not `this`: the map's cell at these coordinates.
	MapClass::Instance.GetCellAt(MapCoords)->RemoveVeins();
	return 0;
}
