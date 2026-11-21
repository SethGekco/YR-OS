// TechnoClass's line drawings (wave 17a): the flickering line, the action
// line with its end boxes, and the mark of a techno behind something.

#include "techno/technoclass.h"

#include "anim/animclass.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "drawing/clip.h"
#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "rules/rulesclass.h"
#include "runtime/color.h"
#include "runtime/randomizer.h"
#include "tactical/tacticalclass.h"
#include "types/technotypeclass.h"
#include "ui/shapebuttonclass.h"

namespace {

// `color` packed with the Drawing shifts (each shift count taken mod 32,
// as the shift instructions do).
unsigned PackColor(ColorStruct const & color)
{
	return (static_cast<unsigned>(color.R) >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31)
		| (static_cast<unsigned>(color.G) >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31)
		| (static_cast<unsigned>(color.B) >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31);
}

// Entry `index` of a palette's colours: a byte at one byte per pixel, else
// a word.
unsigned PaletteEntry(ConvertClass const * palette, int index)
{
	if (palette->BytesPerPixel == 1) { // +0x04
		return static_cast<unsigned char const *>(palette->PaletteData)[index]; // +0x174
	}
	return static_cast<unsigned short const *>(palette->PaletteData)[index];
}

// A 3 x 3 box at `point` less 2 each way, cut to DSurface::ViewBounds and
// filled on `surface` (slot 5), DSurface::Composite unless given.
void FillEndBox(Point2D const & point, unsigned color, Surface * surface = nullptr)
{
	Point2D const corner = Point2D{-2, -2} + point; // 0x437F10
	RectangleStruct const box(corner, 3, 3);        // 0x45A130
	RectangleStruct cut;
	Drawing::Intersect(&cut, DSurface::ViewBounds, box, nullptr, nullptr); // 0x421B60; 0x886FA0
	(surface != nullptr ? surface : DSurface::Composite)->FillRect(cut, color); // 0x88731C
}

// The alternating dash pattern at 0x84310C: on, off, eight times.
bool const DotPattern[16] = {
	true, false, true, false, true, false, true, false,
	true, false, true, false, true, false, true, false,
};

} // namespace

// gamemd 0x705860 TechnoClass::DrawFlickerLine(CoordStruct, CoordStruct) (?)
void TechnoClass::DrawFlickerLine(CoordStruct from, CoordStruct to)
{
	Point2D start;
	Point2D end;
	TacticalClass::Instance->CoordsToClient(&from, &start); // 0x887324, 0x6D2140
	TacticalClass::Instance->CoordsToClient(&to, &end);
	int nearZ = -0x20 - TacticalClass::AdjustForZ(from.Z); // 0x6D20E0
	int const farZ = -0x20 - TacticalClass::AdjustForZ(to.Z);
	int const width = end.X - start.X < 0 ? start.X - end.X : end.X - start.X;
	int const height = end.Y - start.Y < 0 ? start.Y - end.Y : end.Y - start.Y;
	Surface * const surface = DSurface::Temp; // 0x887314
	if (!surface->IsDSurface()) { // slot 33
		return;
	}

	int const shade = Randomizer::Global.RandomRanged(0xBE, 0x10E); // 0x886B88, 0x65C7E0
	ColorStruct color{0, 0, 0};
	if (shade > 0xFF) {
		color.R = 0xFF;
		color.G = static_cast<unsigned char>((shade * 11 - 0xB00) * 10 / 14);
		color.B = static_cast<unsigned char>((shade * 3 - 0x300) * 10 / 14);
	} else {
		color.R = static_cast<unsigned char>(shade);
	}

	if (end.Y < start.Y) {
		unsigned const red = PackColor(ColorStruct{0xFF, 0, 0});
		Point2D const across1a{end.X - 2, end.Y + 1};
		Point2D const across1b{end.X + 1, end.Y + 1};
		surface->DrawLine(&across1a, &across1b, red); // slot 12
		Point2D const across0a{end.X - 2, end.Y};
		Point2D const across0b{end.X + 1, end.Y};
		surface->DrawLine(&across0a, &across0b, red);
		Point2D const down0a{end.X - 1, end.Y - 1};
		Point2D const down0b{end.X - 1, end.Y + 2};
		surface->DrawLine(&down0a, &down0b, red);
		Point2D const down1a{end.X, end.Y - 1};
		Point2D const down1b{end.X, end.Y + 2};
		surface->DrawLine(&down1a, &down1b, red);
	}

	int const spanX = end.X - start.X;
	int const spanY = end.Y - start.Y;
	int const spanZ = farZ - nearZ;
	int sumX = spanX;
	int sumY = spanY;
	int sumZ = spanZ;
	int fade = 0;
	int side = 100;
	Point2D near = start;
	do {
		Point2D const far{start.X + sumX / 4, start.Y + sumY / 4};
		int const farDepth = sumZ / 4 + nearZ; // quirk: from the previous segment's far depth
		DSurface::DrawBlendedLine_AZ(surface, &DSurface::ViewBounds, &near, &far, &color, fade / 4 + 0xFF, nearZ,
			farDepth); // 0x4BEAC0; 0x886FA0
		Point2D a;
		Point2D b;
		if (width > height) {
			a = Point2D{near.X, near.Y + 1};
			b = Point2D{far.X, far.Y + 1};
			DSurface::DrawBlendedLine_AZ(surface, &DSurface::ViewBounds, &a, &b, &color, side, nearZ, farDepth);
			a = Point2D{near.X, near.Y - 1};
			b = Point2D{far.X, far.Y - 1};
		} else {
			a = Point2D{near.X + 1, near.Y};
			b = Point2D{far.X + 1, far.Y};
			DSurface::DrawBlendedLine_AZ(surface, &DSurface::ViewBounds, &a, &b, &color, side, nearZ, farDepth);
			a = Point2D{near.X - 1, near.Y};
			b = Point2D{far.X - 1, far.Y};
		}
		DSurface::DrawBlendedLine_AZ(surface, &DSurface::ViewBounds, &a, &b, &color, side, nearZ, farDepth);
		near = far;
		nearZ = farDepth;
		sumX += spanX;
		sumY += spanY;
		fade -= 0xFF;
		side -= 0x19;
		sumZ += spanZ;
	} while (fade >= -0x2FD);
}

// gamemd 0x7049C0 TechnoClass::DrawActionLine(CoordStruct, CoordStruct, ColorStruct, bool, bool) (?)
void TechnoClass::DrawActionLine(CoordStruct from, CoordStruct to, ColorStruct color, bool dashed, bool shadow)
{
	Point2D start;
	Point2D end;
	TacticalClass::Instance->CoordsToClient(&from, &start); // 0x887324, 0x6D2140
	TacticalClass::Instance->CoordsToClient(&to, &end);
	start.Y += DSurface::ViewBounds.Y; // 0x886FA4; X is not moved
	end.Y += DSurface::ViewBounds.Y;
	Point2D shadowStart{start.X, start.Y + 1};
	Point2D shadowEnd{end.X, end.Y + 1};

	if (shadow) {
		// The palette entry read again for each box.
		FillEndBox(shadowStart, PaletteEntry(ShapeButtonClass::PalettePal, 0)); // 0x87F6C4
		FillEndBox(shadowEnd, PaletteEntry(ShapeButtonClass::PalettePal, 0));
	}
	RectangleStruct const bounds = DSurface::ViewBounds; // a copy
	if (shadow && Line_In_Bounds(&shadowStart, &shadowEnd, &bounds)) { // 0x7BC2B0
		DSurface::Composite->DrawLine(&shadowStart, &shadowEnd, PaletteEntry(ShapeButtonClass::PalettePal, 0)); // slot 12
	}

	unsigned const packed = PackColor(color);
	FillEndBox(start, packed);
	FillEndBox(end, packed);
	if (dashed) {
		int const offset = static_cast<int>(0x7FFFFFFFu - static_cast<unsigned>(Unsorted::CurrentFrame)) % 15; // 0xA8ED84
		if (Line_In_Bounds(&start, &end, &bounds)) {
			DSurface::Composite->DrawDashedLine_(&start, &end, static_cast<int>(packed), Surface::PatternLong, offset,
				false); // slot 19; 0x843128
		}
	} else if (Line_In_Bounds(&start, &end, &bounds)) {
		DSurface::Composite->DrawLine(&start, &end, packed); // slot 12
	}
}

// gamemd 0x70F1D0 TechnoClass::DrawBehindMark(Point2D const *, RectangleStruct const *) (?)
void TechnoClass::DrawBehindMark(Point2D const * location, RectangleStruct const * bounds)
{
	(void)bounds;
	if (VisualCharacter(0, nullptr) != 0 || BehindAnim != nullptr) { // slot 26; +0x12C
		return;
	}
	AnimTypeClass * const behind = RulesClass::Instance->Behind; // 0x8871E0, +0xB8
	if (behind != nullptr) {
		CoordStruct where;
		// operator new(0x1C8), then the constructor (0x421EA0) with
		// GetCoords (slot 18); a failed allocation leaves null.
		AnimClass * const anim = new AnimClass(behind, *GetCoords(&where), 0, 1, 0x600, 0, false);
		BehindAnim = anim;
		if (anim == nullptr) {
			return;
		}
		anim->SetOwnerObject(this); // 0x424B50
		if (!GameOptionsClass::Instance.ShowHidden) { // 0xA8EB7F
			BehindAnim->Invisible = true; // +0x19D
		}
		return;
	}

	unsigned color = PaletteEntry(ShapeButtonClass::PalettePal, 12); // 0x87F6C4
	int x = location->X;
	int y = location->Y;
	int const size = (Unsorted::CurrentFrame & 8) != 0 ? 12 : 10; // 0xA8ED84, its low byte
	int const inner = (Unsorted::CurrentFrame & 8) != 0 ? 8 : 6;
	for (int pass = 0; pass < 2; ++pass) {
		Point2D const lines[10][2] = {
			{{x - size, y - size}, {x - inner, y - size}},  // the top left corner, across
			{{x + inner, y - size}, {x + size, y - size}},  // the top right, across
			{{x + size, y - size}, {x + size, y - inner}},  // and down
			{{x + size, y + inner}, {x + size, y + size}},  // the bottom right, down
			{{x + size, y + size}, {x + inner, y + size}},  // and across
			{{x - inner, y + size}, {x - size, y + size}},  // the bottom left, across
			{{x - size, y + size}, {x - size, y + inner}},  // and up
			{{x - size, y - inner}, {x - size, y - size}},  // the top left, up
			{{x - 4, y}, {x + 4, y}},                       // the cross
			{{x, y - 4}, {x, y + 4}},
		};
		for (auto const & line : lines) {
			DSurface::Temp->DrawLine(&line[0], &line[1], color); // 0x887314, read for each line; slot 12
		}
		++x;
		++y;
		ColorScheme const * const scheme =
			ColorScheme::Array.Items[HouseClass::CurrentPlayer->ColorSchemeIndex]; // 0xA83D4C, +0x16054; 0xB054D4
		HsvColor const hsv{scheme->BaseColor.R, scheme->BaseColor.G, scheme->BaseColor.B}; // +0x308
		ColorStruct rgb;
		hsv.ToRgb(&rgb); // 0x517440
		color = PackColor(rgb);
	}
}

// gamemd 0x6FF960 TechnoClass::DrawTargetLine() (?)
void TechnoClass::DrawTargetLine()
{
	if (Target == nullptr) { // +0x2B4
		return;
	}
	CoordStruct turret;
	CoordStruct const from = *vt_entry_300(&turret, 0); // slot 192
	CoordStruct aim;
	CoordStruct const to = *GetLeadAimCoords(&aim); // 0x70BCB0
	Point2D start;
	Point2D end;
	TacticalClass::Instance->CoordsToClient(&from, &start); // 0x887324, 0x6D2140
	TacticalClass::Instance->CoordsToClient(&to, &end);
	start.Y += DSurface::ViewBounds.Y; // 0x886FA4; X is not moved
	end.Y += DSurface::ViewBounds.Y;
	// The corners inline here (no Point2D addition); the palette entry is
	// read again for each box and for the line.
	FillEndBox(start, PaletteEntry(ShapeButtonClass::PalettePal, 8), DSurface::Temp); // 0x87F6C4; 0x887314
	FillEndBox(end, PaletteEntry(ShapeButtonClass::PalettePal, 8), DSurface::Temp);
	RectangleStruct const bounds = DSurface::ViewBounds; // a copy
	if (Line_In_Bounds(&start, &end, &bounds)) { // 0x7BC2B0
		// The frame times 7 (lea / sub, wrapping), its signed remainder
		// by 16.
		int const offset = static_cast<int>(static_cast<unsigned>(Unsorted::CurrentFrame) * 7u) % 16; // 0xA8ED84
		DSurface::Temp->DrawDashedLine(&start, &end, static_cast<int>(PaletteEntry(ShapeButtonClass::PalettePal, 8)),
			DotPattern, offset); // slot 18
	}
}

// gamemd 0x6F60D0 TechnoClass::DrawBehind(Point2D *, RectangleStruct *) const
void TechnoClass::DrawBehind(Point2D const * location, RectangleStruct const * bounds) const
{
	(void)location;
	(void)bounds;
	// The class is asked twice; the second test (not infantry) always
	// passes after the first.
	if (WhatAmI() != AbstractType::Building || !IsSelected || WhatAmI() == AbstractType::Infantry) { // slot 11; +0x83
		return;
	}
	int const colour = GetHeight() < -4 ? 12 : 15; // slot 114
	// Deliberate change: the executable asks the type unchecked; without
	// one nothing is drawn here.
	TechnoTypeClass const * const type = GetTechnoType(); // slot 33
	if (type == nullptr) {
		return;
	}
	CoordStruct extent;
	type->Dimension2(&extent); // type slot 31
	int const halfX = extent.X / 2;
	int const halfY = extent.Y / 2;
	unsigned const color = PaletteEntry(ShapeButtonClass::PalettePal, colour); // 0x87F6C4
	CoordStruct where;
	CoordStruct const centre = *GetCoords(&where); // slot 18
	// Each corner made with Vector3D<int>'s constructor (0x41C230), the
	// offset first, then the sum.
	CoordStruct const low{centre.X - halfX, centre.Y - halfY, centre.Z};
	CoordStruct const high{centre.X - halfX, centre.Y - halfY, centre.Z + extent.Z};
	Draw_Quarter_Lines(low, high, color); // 0x6F5EF0
	Draw_Quarter_Lines(low, CoordStruct{centre.X + halfX, centre.Y - halfY, centre.Z}, color);
	Draw_Quarter_Lines(low, CoordStruct{centre.X - halfX, centre.Y + halfY, centre.Z}, color);
	Draw_Quarter_Lines(high, CoordStruct{centre.X - halfX, centre.Y + halfY, centre.Z + extent.Z}, color);
	Draw_Quarter_Lines(high, CoordStruct{centre.X + halfX, centre.Y - halfY, centre.Z + extent.Z}, color);
}
