#include "crate/crate.h"

#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "overlay/overlayclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"

#include <cstring>
#include <new>

namespace
{
	// The upper range's RulesClass members the crate code reads, each
	// reached only when rules/rulesclass.h declares it under YRpp's name
	// (MERGE). Until then: no crate picture (so PutOverlay makes no
	// overlay and RemoveOverlay finds none) and a CrateRegen of 0.

	// RulesClass::WoodCrateImg (+0xF8).
	template <typename Rules>
	OverlayTypeClass * Rules_WoodCrateImg(Rules const * rules)
	{
		if constexpr (requires { rules->WoodCrateImg; }) {
			return rules->WoodCrateImg;
		} else {
			(void)rules;
			return nullptr;
		}
	}

	// RulesClass::CrateImg (+0xFC).
	template <typename Rules>
	OverlayTypeClass * Rules_CrateImg(Rules const * rules)
	{
		if constexpr (requires { rules->CrateImg; }) {
			return rules->CrateImg;
		} else {
			(void)rules;
			return nullptr;
		}
	}

	// RulesClass::WaterCrateImg (+0x100).
	template <typename Rules>
	OverlayTypeClass * Rules_WaterCrateImg(Rules const * rules)
	{
		if constexpr (requires { rules->WaterCrateImg; }) {
			return rules->WaterCrateImg;
		} else {
			(void)rules;
			return nullptr;
		}
	}

	// RulesClass::CrateRegen (+0x1678, a double).
	template <typename Rules>
	double Rules_CrateRegen(Rules const * rules)
	{
		if constexpr (requires { rules->CrateRegen; }) {
			return rules->CrateRegen;
		} else {
			(void)rules;
			return 0.0;
		}
	}

	template <typename Rules>
	constexpr bool Rules_HasCrateImages(Rules const * rules)
	{
		return requires { rules->WoodCrateImg; rules->CrateImg; rules->WaterCrateImg; };
	}

	// The cell's picture rectangles joined: GetContainingRect with
	// ShapeRect, the rectangle union of 0x487F40 inlined in both callers.
	RectangleStruct Cell_Redraw_Rect(CellClass * cell)
	{
		RectangleStruct shape;
		cell->ShapeRect(&shape);
		RectangleStruct containing;
		cell->GetContainingRect(&containing);
		RectangleStruct both;
		Drawing::Union(&both, containing, shape);
		return both;
	}
}

// gamemd 0x4A1AA0 Crate::RemoveOverlay(CellStruct const &) (?)
bool Crate::RemoveOverlay(CellStruct const & cell)
{
	if (!MapClass::Instance.CoordinatesLegal(cell)) {
		return false;
	}
	CellClass * const where = MapClass::Instance.GetCellAt(cell);
	if (where->OverlayTypeIndex == -1) {
		return false;
	}
	RulesClass const * const rules = RulesClass::Instance;
	OverlayTypeClass const * const overlay = OverlayTypeClass::ArrayItems[where->OverlayTypeIndex];
	if (overlay != Rules_WoodCrateImg(rules) && overlay != Rules_CrateImg(rules) && overlay != Rules_WaterCrateImg(rules)) {
		return false;
	}
	if (!Rules_HasCrateImages(rules)) {
		// MERGE: without the three fields nothing is a crate picture (a
		// null entry of the overlay array must not count as one).
		return false;
	}
	RectangleStruct const rect = Cell_Redraw_Rect(where);
	// Quirk kept: X is not made relative to the view here.
	TacticalClass::Instance->RegisterDirtyArea(
		RectangleStruct{rect.X, rect.Y - DSurface::ViewBounds.Y, rect.Width, rect.Height}, false);
	where->OverlayTypeIndex = -1;
	where->OverlayData = 0;
	return true;
}

// gamemd 0x4A18F0 Crate::PutOverlay(CellStruct const &) (?)
bool Crate::PutOverlay(CellStruct const & cell)
{
	int const savedInit = Unsorted::ScenarioInit;
	Unsorted::ScenarioInit = 0;
	if (!MapClass::Instance.IsWithinUsableArea(cell, true)) {
		Unsorted::ScenarioInit = savedInit;
		return false;
	}
	CellClass * const where = MapClass::Instance.GetCellAt(cell);
	if (where->OverlayTypeIndex != -1) {
		Unsorted::ScenarioInit = savedInit;
		return false;
	}
	RulesClass const * const rules = RulesClass::Instance;
	OverlayTypeClass * const type = MapClass::Instance.GetCellAt(cell)->Land == LandType::Water
		? Rules_WaterCrateImg(rules) : Rules_WoodCrateImg(rules);
	if (Rules_HasCrateImages(rules)) {
		// The overlay registers itself (OverlayClass::Array) and goes on
		// the map in its constructor; a failed allocation is passed over
		// as in the executable. (MERGE: no overlay at all until
		// RulesClass declares the crate pictures.)
		OverlayClass * const overlay = new (std::nothrow) OverlayClass(type, cell, -1);
		(void)overlay;
	}
	RectangleStruct const rect = Cell_Redraw_Rect(where);
	TacticalClass::Instance->RegisterDirtyArea(
		RectangleStruct{rect.X - DSurface::ViewBounds.X, rect.Y - DSurface::ViewBounds.Y, rect.Width, rect.Height}, false);
	Unsorted::ScenarioInit = savedInit;
	return true;
}

// gamemd 0x4A1750 Crate::Take() (?)
bool Crate::Take()
{
	if (Location.X == 0 && Location.Y == 0) { // the "no cell" value at 0x89F7F8
		return false;
	}
	RemoveOverlay(Location);
	Location = CellStruct{0, 0};
	// CDTimerClass's stop, inlined: a running timer keeps what was left.
	if (CrateTimer.StartTime != -1) {
		int const elapsed = Unsorted::CurrentFrame - CrateTimer.StartTime;
		CrateTimer.TimeLeft = elapsed < CrateTimer.TimeLeft ? CrateTimer.TimeLeft - elapsed : 0;
		CrateTimer.StartTime = -1;
	}
	return true;
}

// gamemd 0x4A17C0 Crate::Place(CellStruct const &) (?)
bool Crate::Place(CellStruct const & cell)
{
	// Take's body, inlined in the executable.
	if (Location.X != 0 || Location.Y != 0) {
		RemoveOverlay(Location);
		Location = CellStruct{0, 0};
		if (CrateTimer.StartTime != -1) {
			int const elapsed = Unsorted::CurrentFrame - CrateTimer.StartTime;
			CrateTimer.TimeLeft = elapsed < CrateTimer.TimeLeft ? CrateTimer.TimeLeft - elapsed : 0;
			CrateTimer.StartTime = -1;
		}
	}

	CellStruct const where = cell;
	if (!PutOverlay(where)) {
		return false;
	}
	TacticalClass::Instance->RegisterCellAsVisible(MapClass::Instance.GetCellAt(cell));
	Location = where;

	// x87, rounding toward zero: both products are stored as doubles, a
	// number 0 .. 0x7FFFFFFE is drawn and scaled by 1 / 0x7FFFFFFE (the
	// double at 0x7E3570, bits 0x3E00000000400000), and the time is
	// low + (high - low) * fraction, truncated.
	double const regen = Rules_CrateRegen(RulesClass::Instance);
	double const high = FPU::Chop_Multiply(regen, 1800.0);
	double const low = FPU::Chop_Multiply(regen, 450.0);
	int const drawn = ScenarioClass::Instance->Random.RandomRanged(0, 0x7FFFFFFE);
	int const frame = Unsorted::CurrentFrame; // read before the conversion
	double const fraction = FPU::Chop_Multiply(static_cast<double>(drawn), 0x1.0000000400000p-31);
	int const duration = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Subtract(high, low), fraction), low));

	CrateTimer.StartTime = frame;
	// Quirk kept: the clock word is the high half of `high`'s bits.
	unsigned long long highBits;
	std::memcpy(&highBits, &high, sizeof highBits);
	CrateTimer.Clock = static_cast<int>(static_cast<unsigned>(highBits >> 32));
	CrateTimer.TimeLeft = duration;
	if (CrateTimer.StartTime == -1) {
		CrateTimer.StartTime = Unsorted::CurrentFrame;
	}
	return true;
}
