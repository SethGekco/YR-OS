#include "techno/technoclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "drawing/drawing.h"
#include "drawing/textprint.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "platform/wprintf.h"
#include "text/stringtable.h"

#include <cstdarg>

namespace {

// swprintf (0x7CA564) into the original's stack buffer; unbounded there,
// cut at 127 characters here.
void Format(WideChar (&out)[128], WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, 128, format, args);
	va_end(args);
}

// The text in its box: black, outlined in `color`, the box cut to
// `bounds`; then the text itself, centred on `at`.
void DrawLabel(WideChar const * text, Point2D const * at, RectangleStruct const * bounds, unsigned color)
{
	RectangleStruct dimensions;
	Drawing::GetTextDimensions(&dimensions, text, *at, 0x149, 4, 2); // 0x4A59E0
	RectangleStruct box;
	Drawing::Intersect(&box, dimensions, *bounds, nullptr, nullptr); // 0x421B60
	Surface * const surface = DSurface::Temp; // 0x887314
	surface->FillRect(box, 0);      // slot 5
	surface->DrawRect(&box, color); // slot 22
	Point2D printed;
	Simple_Text_Print_Wide(&printed, text, surface, bounds, at, color, 0, 0x149, true); // 0x4A5EB0
}

} // namespace

// gamemd 0x70AA60 TechnoClass::DrawExtraInfo(Point2D const *, Point2D const *, RectangleStruct const *)
void TechnoClass::DrawExtraInfo(Point2D const * location, Point2D const * original, RectangleStruct const * bounds) const
{
	(void)location; // not read
	// The owner's colour packed for the display (the shifts at 0x8A0DD0).
	ColorStruct const & colour = Owner->Color; // +0x21C, +0x56F9
	if constexpr (Library::Points) {
		// LIBRARY Gamma7 Fake= (Ares 0.B): TXT_FAKE.
		if (WideChar const * const extra = Library::Gamma7::Extra_Label(this)) {
			DrawLabel(extra, original, bounds, Drawing::RGB_To_Int(colour.R, colour.G, colour.B));
			return;
		}
	}
	if (WhatAmI() == AbstractType::Building // slot 11
		&& static_cast<BuildingClass const *>(this)->Type->Power > 0 // +0x520, +0xEE0
		&& !IsPrimaryFactory) { // +0x3D3
		WideChar text[128];
		// IHouse slots 8 and 9 (Power_Output, Power_Drain) on the
		// interface at +0x24; the drain is asked first.
		long const drain = Owner->Power_Drain();
		long const output = Owner->Power_Output();
		// Pushed as the dwords they are (`long` is wider on the host).
		Format(text, StringTable::LoadString("TXT_POWER_DRAIN2", nullptr, "D:\\ra2mdpost\\Techno.CPP", 0x3C7B), // 0x843164; 0x734E60
			static_cast<int>(output), static_cast<int>(drain));
		DrawLabel(text, original, bounds, Drawing::RGB_To_Int(colour.R, colour.G, colour.B));
	}
	if (!IsPrimaryFactory) {
		return;
	}
	WideChar const * label = StringTable::LoadString("TXT_PRIMARY", nullptr, "D:\\ra2mdpost\\Techno.CPP", 0x3C8E); // 0x843158
	if (WhatAmI() == AbstractType::Building && static_cast<BuildingClass const *>(this)->Type->GetFoundationWidth() == 1) { // 0x45EC90
		label = StringTable::LoadString("TXT_PRI", nullptr, "D:\\ra2mdpost\\Techno.CPP", 0x3C90); // 0x843150
	}
	DrawLabel(label, original, bounds, Drawing::RGB_To_Int(colour.R, colour.G, colour.B));
}
