#include "particle/particleclass.h"

#include "drawing/drawing.h"
#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "drawing/shapedraw.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "tactical/screendirection.h"
#include "tactical/tacticalclass.h"

ConvertClass * ParticleClass::AnimPalette = nullptr; // 0x87F6C0

// gamemd 0x62D830 ParticleClass::vt_entry_1E8()
int ParticleClass::vt_entry_1E8()
{
	int const start = static_cast<signed char>(StartStateAI); // +0x12E, movsx
	switch (Type->BehavesLike) { // +0x314
	case 0:
	case 1:
		return start;
	case 2: {
		Point2D from{};
		Point2D to{};
		TacticalClass::Instance->CoordsToClient(&StartCoords, &from); // +0xF4; 0x887324
		TacticalClass::Instance->CoordsToClient(&TargetCoords, &to); // +0xE8
		int const step = static_cast<signed char>(Type->EndStateAI); // +0x309, movsx
		switch (ScreenDirection8(&from, &to)) { // 0x75F230
		case 0:
		case 4:
			return start;
		case 1:
		case 5:
			return start + step;
		case 2:
		case 6:
			return start + step * 2;
		case 3:
		case 7:
			return start + step * 3;
		default:
			return 0;
		}
	}
	default:
		return 0;
	}
}

namespace {

// One colour component of the spark: second * factor + first * (1 - factor)
// at the x87's 53 bits, chopping (fild / fmul / faddp), then _ftol.
int BlendComponent(unsigned char first, unsigned char second, double factor, double rest)
{
	double const toward = FPU::Chop_Multiply(static_cast<double>(second), factor);
	double const from = FPU::Chop_Multiply(static_cast<double>(first), rest);
	return FPU::Ftol(FPU::Chop_Add(toward, from)); // 0x7C5F00
}

} // namespace

// gamemd 0x62CEC0 ParticleClass::DrawIt(Point2D const *, RectangleStruct const *) const
void ParticleClass::DrawIt(Point2D const * location, RectangleStruct const * bounds) const
{
	if (FPSCounter::CurrentFrameRate < Detail::GetMinFrameRate() && Type->Damage == 0) { // 0xABCD44, 0x55AF60; +0x2E8
		return;
	}
	if (GameOptionsClass::Instance.DetailLevel == 0 && (Type->BehavesLike == 1 || Type->BehavesLike == 3)) { // 0xA8EB78
		return;
	}
	if (!Unsorted::ArmageddonMode && Game::hWnd != nullptr // 0xA8ED6B, 0xB73550
		&& (ScenarioClass::Instance->SpecialFlags & 0x1000u) != 0) { // 0xA8B230, +0x00
		CoordStruct const where = Location; // +0x9C, copied
		if (MapClass::Instance.IsLocationFogged(where)) { // 0x5865E0
			return;
		}
	}

	if (Type->BehavesLike == 3 || Type->BehavesLike == 4) {
		// One pixel at the particle's own position; `location` is not read.
		CoordStruct const where = Location;
		Point2D point{};
		TacticalClass::Instance->CoordsToClient(&where, &point); // 0x6D2140, the answer not read
		point.Y += DSurface::ViewBounds.Y; // 0x886FA4
		if (point.X < bounds->X || point.X >= bounds->X + bounds->Width || point.Y < bounds->Y
			|| point.Y >= bounds->Y + bounds->Height) {
			return;
		}
		int const alpha =
			*static_cast<unsigned short *>(ABuffer::Instance->GetBuffer(point.X, point.Y - ABuffer::Instance->Bounds.Y)); // 0x87E8A4; 0x4114B0
		if (alpha == 0) {
			return;
		}
		ZBuffer * const zbuffer = ZBuffer::Instance; // 0x887644
		int const zRow = point.Y - zbuffer->Bounds.Y;
		int const lift = TacticalClass::AdjustForZ(Location.Z); // 0x6D20E0
		// 16-bit sum and difference, then zero-extended.
		int const depth = static_cast<unsigned short>(static_cast<unsigned short>(zbuffer->Unknown24 + zbuffer->Bounds.Y) - point.Y)
			- lift - 0x32;
		if (depth >= *static_cast<unsigned short *>(zbuffer->GetBuffer(point.X, zRow))) { // 0x7BD130
			return;
		}
		// The colours: ColorIndex 0 blends from Color, else from that entry
		// of the type's list; always toward the entry after it. The
		// original reads the list unchecked (a fault without one, stale
		// bytes past its end); nothing is drawn here then.
		if (Type->ColorList.Items == nullptr || ColorIndex < 0 || ColorIndex + 1 >= Type->ColorList.Count) { // +0x2BC, +0x2C8
			return;
		}
		ColorStruct const first = ColorIndex == 0 ? Color : Type->ColorList.Items[ColorIndex]; // +0xB4, +0xB0
		ColorStruct const second = Type->ColorList.Items[ColorIndex + 1];
		double const rest = FPU::Chop_Subtract(1.0, ColorFactor); // 1.0 at 0x7E1718; +0xB8
		int red = BlendComponent(first.R, second.R, ColorFactor, rest);
		int green = BlendComponent(first.G, second.G, ColorFactor, rest);
		int blue = BlendComponent(first.B, second.B, ColorFactor, rest);
		if (alpha < 0x7F) {
			red = (red * alpha) >> 7;
			green = (green * alpha) >> 7;
			blue = (blue * alpha) >> 7;
		}
		unsigned const pixel = (static_cast<unsigned>((blue >> Drawing::BlueShiftRight) << Drawing::BlueShiftLeft) & 0xFFFFu)
			| (static_cast<unsigned>((green >> Drawing::GreenShiftRight) << Drawing::GreenShiftLeft) & 0xFFFFu)
			| (static_cast<unsigned>((red >> Drawing::RedShiftRight) << Drawing::RedShiftLeft) & 0xFFFFu);
		DSurface::Temp->SetPixel(&point, pixel); // 0x887314, slot 9
		return;
	}

	int const lift = TacticalClass::AdjustForZ(GetZ()); // slot 116; 0x6D20E0
	SHPStruct * const image = GetImage(); // slot 27
	if (image == nullptr) {
		return;
	}
	int const frame = const_cast<ParticleClass *>(this)->vt_entry_1E8(); // slot 122
	unsigned flags = 0x2800;
	if (GameOptionsClass::Instance.DetailLevel == 2) {
		unsigned char const translucency = Translucency; // +0x12F, compared signed
		if (translucency == 0x19) {
			flags = 0x2802;
		} else if (translucency == 0x32) {
			flags = 0x2804;
		} else if (static_cast<signed char>(translucency) >= 0x4B) {
			flags = 0x2806;
		}
	}
	// LIBRARY Gamma8 Palette= (Ares 0.C): the type's palette.
	CC_Draw_Shape(DSurface::Temp, Library::Points ? Library::Gamma8::Particle_Palette(Type, AnimPalette) : AnimPalette,
		image, frame, location, bounds, flags | 0xE00, nullptr, -15 - lift, 2,
		1000, 0, nullptr, 0, 0, 0); // 0x4AED70; 0x887314, 0x87F6C0
}
