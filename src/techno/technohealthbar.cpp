#include "techno/technoclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "drawing/shapedraw.h"
#include "graphics/pipshapes.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/pending.h"
#include "tactical/tacticalclass.h"
#include "types/technotypeclass.h"
#include "ui/shapebuttonclass.h"

namespace {

// One pip of PIPS.SHP (or the bracket of PIPBRD.SHP) the way the health
// bar draws it: no remap, depth or tint, full brightness.
void DrawPip(SHPStruct * shape, int frame, Point2D const & where, RectangleStruct const * bounds, unsigned flags)
{
	CC_Draw_Shape(DSurface::Temp, ShapeButtonClass::PalettePal, shape, frame, &where, bounds, flags, nullptr, 0, 0,
		1000, 0, nullptr, 0, 0, 0); // 0x4AED70; 0x887314, 0x87F6C4
}

// The pip count for a health fraction of `most` pips: the product rounded
// toward zero (fimul, then the truncating conversion), at least 1, at most
// `most` (which wins when it is below 1).
int FilledPips(double health, int most)
{
	int filled = FPU::Ftol(FPU::Chop_Multiply(health, static_cast<double>(most))); // 0x7C5F00
	if (filled <= 1) {
		filled = 1;
	}
	if (filled >= most) {
		filled = most;
	}
	return filled;
}

// Whether the player sees this techno's pip-scale pips: its owner is
// allied with the player, or the player's house type has its bit in
// DisplayProductionTo. The original reads the player's house type
// unchecked; with no player here nothing is shown.
bool ShownToPlayer(TechnoClass const & techno)
{
	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	if (techno.Owner->IsAlliedWith(player)) { // +0x21C; 0x4F9A50
		return true;
	}
	if (player == nullptr) {
		return false;
	}
	unsigned const bit = 1u << (player->Type->ArrayIndex & 31); // +0x34; +0xB8 (shl takes the low five bits)
	return (techno.DisplayProductionTo & bit) != 0; // +0x210
}

} // namespace

// gamemd 0x6F64A0 TechnoClass::DrawHealthBar(Point2D *, RectangleStruct *, bool) const
void TechnoClass::DrawHealthBar(Point2D const * location, RectangleStruct const * bounds, bool infoPanel) const
{
	(void)infoPanel; // not read
	if (WhatAmI() == AbstractType::Building) {
		GetHeight(); // slot 114; the answer is not used
		CoordStruct extent{};
		GetTechnoType()->Dimension2(&extent); // slot 33; type slot 31
		// Vector3D(int, int, int) (0x41C230) over the halves, each divided
		// rounding toward zero.
		CoordStruct const half{extent.X / 2, extent.Y / 2, extent.Z / 2};
		int const farX = extent.X - half.X;
		int const farY = extent.Y - half.Y;
		TacticalClass const * const tactical = TacticalClass::Instance; // 0x887324
		Point2D top{};
		CoordStruct corner{-farX, farY, extent.Z};
		tactical->CoordsToScreen(&top, &corner); // 0x6D1F10
		Point2D side{};
		corner.Y = -farY;
		tactical->CoordsToScreen(&side, &corner);
		Point2D ground{};
		corner.Y = farY;
		corner.Z = 0;
		tactical->CoordsToScreen(&ground, &corner);

		int const bars = (top.Y - side.Y) / 2;
		int const filled = FilledPips(GetHealthPercentage(), bars); // 0x5F5C60
		int frame = 1;
		if (IsYellowHP()) { // 0x5F5D20
			frame = 2;
		} else if (IsRedHP()) { // 0x5F5CD0
			frame = 4;
		}
		int const startX = location->X + top.X + 3 + bars * 4;
		int const startY = location->Y + top.Y + 2 + (2 - bars * 2);
		for (int i = 0; i < filled; ++i) {
			DrawPip(FileSystem::PIPS_SHP, frame, Point2D{startX - i * 4, startY + i * 2}, bounds, 0x600); // 0xAC147C
		}
		for (int i = filled; i < bars; ++i) {
			DrawPip(FileSystem::PIPS_SHP, 0, Point2D{startX - i * 4, startY + i * 2}, bounds, 0x600);
		}

		bool shown = ShownToPlayer(*this);
		// The building cast is written out again (a null `this` tested,
		// the type asked twice).
		if (WhatAmI() == AbstractType::Building
			&& static_cast<BuildingClass const *>(this)->Type->CanBeOccupied) { // +0x520; +0x157B
			shown = true;
		}
		if (GetTechnoType()->PipsDrawForAll || shown) { // +0x3D8
			Point2D const pips{location->X + ground.X, location->Y + ground.Y};
			DrawPipScalePips(&pips, location, bounds); // slot 276
		}
		return;
	}

	bool const infantry = WhatAmI() == AbstractType::Infantry;
	int offsetX = 0;
	int offsetY = 0;
	int most = 0;
	if (infantry) {
		if (IsSelected) { // +0x83
			int const delta = GetTechnoType()->PixelSelectionBracketDelta; // +0x3E0
			DrawPip(FileSystem::PIPBRD_SHP, 1, Point2D{location->X + 11, location->Y + delta - 25}, bounds, 0xE00); // 0xAC1478
		}
		offsetX = -5;
		offsetY = GetTechnoType()->PixelSelectionBracketDelta - 24;
		most = 8;
	} else {
		if (IsSelected) {
			int const delta = GetTechnoType()->PixelSelectionBracketDelta;
			DrawPip(FileSystem::PIPBRD_SHP, 0, Point2D{location->X + 1, location->Y + delta - 26}, bounds, 0xE00);
		}
		offsetX = -15;
		offsetY = GetTechnoType()->PixelSelectionBracketDelta - 25;
		most = 17;
	}
	int const filled = FilledPips(GetHealthPercentage(), most);
	// Each compare asks for the health afresh; at or below a condition
	// (an unordered compare included) takes its frame.
	int frame = 16;
	if (!(GetHealthPercentage() > RulesClass::Instance->ConditionYellow)) { // +0x1700
		frame = 17;
	}
	if (!(GetHealthPercentage() > RulesClass::Instance->ConditionRed)) { // +0x1708
		frame = 18;
	}
	for (int i = 0; i < filled; ++i) {
		DrawPip(FileSystem::PIPS_SHP, frame, Point2D{location->X + offsetX + i * 2, location->Y + offsetY}, bounds, 0x600);
	}
	if (ShownToPlayer(*this)) {
		Point2D const pips{location->X - 10, location->Y + 10};
		DrawPipScalePips(&pips, location, bounds); // slot 276
	}
}

// pending 0x709A90 TechnoClass::DrawPipScalePips(Point2D *, Point2D *, RectangleStruct *) const
void TechnoClass::DrawPipScalePips(Point2D const * location, Point2D const * original, RectangleStruct const * bounds) const
{
	Pending::Call<void>(0x709A90, this, location, original, bounds);
}

// gamemd 0x70A990 TechnoClass::DrawVeterancyPips(Point2D *, RectangleStruct *) const
void TechnoClass::DrawVeterancyPips(Point2D const * location, RectangleStruct const * bounds) const
{
	GetType(); // slot 34; the answer is not used
	SHPStruct * const shape = FileSystem::PIPS_SHP; // 0xAC147C
	int frame = -1;
	if (Veterancy.IsVeteran()) { // +0x150; 0x74FF90
		frame = 14;
	}
	if (Veterancy.IsElite()) { // 0x750010
		frame = 15;
	}
	if (Veterancy.IsNegative()) { // 0x74FFF0
		frame = 19;
	} else if (frame == -1) {
		return;
	}
	Point2D where{location->X + 5, location->Y + 2};
	if (WhatAmI() != AbstractType::Infantry) {
		where.X += 5;
		where.Y += 4;
	}
	CC_Draw_Shape(DSurface::Temp, ShapeButtonClass::PalettePal, shape, frame, &where, bounds, 0xE00, nullptr, -2, 0,
		1000, 0, nullptr, 0, 0, 0); // 0x4AED70
}
