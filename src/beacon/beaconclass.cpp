#include "beacon/beaconclass.h"

#include "beacon/beaconmanagerclass.h"
#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "lighting/lightconvertclass.h"
#include "messagelist/messagelistclass.h"
#include "platform/time.h"
#include "radar/radarclass.h"
#include "runtime/color.h"
#include "runtime/fixes.h"
#include "tactical/tacticalclass.h"

#include <cstring>
#include <string>

// gamemd 0x430210 BeaconClass::BeaconClass()
BeaconClass::BeaconClass()
{
	// The position is copied from the CoordStruct at 0x89C430, storage
	// nothing initializes: (0, 0, 0). Only the two low bits of the flags
	// are cleared; the rest keep their memory (zero for a fresh object).
	Coord = CoordStruct{0, 0, 0};
	Bitfield &= static_cast<unsigned char>(~(HasHouse | Flag2));
	for (WideChar & c : Text) {
		c = 0;
	}
}

// gamemd 0x430590 BeaconClass::SetCoordAndHouse(CoordStruct, int)
void BeaconClass::SetCoordAndHouse(CoordStruct coords, int houseIndex)
{
	if (coords.X != 0 || coords.Y != 0 || coords.Z != 0) {
		Coord = coords;
	}
	if (houseIndex < 8) {
		HouseID = houseIndex;
		Bitfield |= HasHouse;
	}
}

// gamemd 0x430580 BeaconClass::Ignore7(int, int, int, int, int, int, int) (?)
void BeaconClass::Ignore7(int, int, int, int, int, int, int)
{
}

// gamemd 0x4305E0 BeaconClass::SetSelected(bool) (?)
void BeaconClass::SetSelected(bool selected)
{
	Bitfield = static_cast<unsigned char>((Bitfield & 0xFD) | ((static_cast<unsigned char>(selected) & 1) << 1)); // +0x0C
}

// gamemd 0x430600 BeaconClass::Nothing() (?)
void BeaconClass::Nothing()
{
}

// gamemd 0x430610 BeaconClass::ClearHasHouse() (?)
void BeaconClass::ClearHasHouse()
{
	Bitfield &= static_cast<unsigned char>(~HasHouse); // +0x0C
}

// gamemd 0x430620 BeaconClass::SetText(const wchar_t*)
void BeaconClass::SetText(WideChar const * text)
{
	for (WideChar & c : Text) {
		c = 0;
	}
	if (text != nullptr) {
		// wcsncpy(Text, text, 0x7F): up to 127 characters; the zero fill
		// above is what its padding would leave, and the 128th character
		// stays the terminator.
		for (int i = 0; i < 0x7F && text[i] != 0; ++i) {
			Text[i] = text[i];
		}
	}
}

#include "house/houseclass.h"

// gamemd 0x4308B0 BeaconClass::VisibleToPlayer()
bool BeaconClass::VisibleToPlayer() const
{
	if ((Bitfield & HasHouse) == 0) {
		return false;
	}
	HouseClass const * const player = HouseClass::CurrentPlayer;
	if (!player->IsAlliedWith(HouseID)) {
		return false;
	}
	HouseClass const * const house = HouseClass::ArrayItems[HouseID];
	if (!house->IsAlliedWith(player)) {
		return false;
	}
	return !house->Defeated;
}

namespace {

// wcslen (0x7CA405).
int WideLength(WideChar const * text)
{
	return static_cast<int>(std::char_traits<WideChar>::length(text));
}

// wcsrchr (0x7CA3C5): the last `c` in `text`, null when there is none.
WideChar * WideFindLast(WideChar * text, WideChar c)
{
	WideChar * found = nullptr;
	for (WideChar * at = text; *at != 0; ++at) {
		if (*at == c) {
			found = at;
		}
	}
	return found;
}

// A trailing `c` (the last `c`, and nothing after it).
WideChar * Trailing(WideChar * text, WideChar c)
{
	WideChar * const last = WideFindLast(text, c);
	return last != nullptr && WideLength(last) == 1 ? last : nullptr;
}

} // namespace

// gamemd 0x430250 BeaconClass::Draw(Surface*, RectangleStruct)
void BeaconClass::Draw(Surface * surface, RectangleStruct bounds)
{
	HouseClass const * const house = HouseClass::ArrayItems[HouseID]; // 0xA8022C, +0x110
	ColorScheme const * const scheme = ColorScheme::Array.Items[house->ColorSchemeIndex]; // 0xB054D4, +0x16054
	Point2D point;
	if (!TacticalClass::Instance->CoordsToClient(&Coord, &point)) { // 0x887324, 0x6D2140
		return;
	}
	int const half = BeaconManagerClass::Instance.BeaconFrameCount / 2; // 0x89C41C, toward zero
	if constexpr (Fixes::Enabled) {
		// FIX BeaconDrawNoFrames: the executable divides the frame by half
		// the beacon frames, 0 with fewer than two (the art not loaded: an
		// idiv fault); this draws nothing then.
		if (half == 0) {
			return;
		}
	}
	int const frame = ((Bitfield & Flag2) != 0 ? half : 0) + Unsorted::CurrentFrame % half; // +0x0C, 0xA8ED84
	CC_Draw_Shape(surface, scheme->LightConvert, BeaconManagerClass::BeaconArt, frame, &point, &bounds, 0x600, nullptr,
		0, 0, 1000, 0, nullptr, 0, 0, 0); // 0x4AED70; +0x30C, 0x89C474
	if (WideLength(Text) == 0) { // +0x0E
		return;
	}

	WideChar text[128];
	std::memcpy(text, Text, sizeof text); // rep movsd, 0x40 words
	bool keepCursor = false;
	if ((Bitfield & Flag2) != 0) {
		if (MessageListClass::Instance.IsEdit && Platform_TimeGetTime() % 500 < 250) { // 0xA8BC79; 0x7E1530
			WideChar * const cursor = Trailing(text, u'_');
			if (cursor != nullptr) {
				*cursor = u' ';
			}
		}
		keepCursor = (Bitfield & Flag2) != 0 && MessageListClass::Instance.IsEdit; // both read again
	}
	if (!keepCursor) {
		WideChar * last = Trailing(text, u'_');
		if (last == nullptr) {
			last = Trailing(text, u' ');
		}
		if (last != nullptr) {
			*last = 0;
		}
	}

	BitFont * const font = BitFont::Instance; // 0x89C4D0
	int width = 0;
	int height = 0;
	font->GetTextDimension(text, &width, &height, 200); // 0x433CF0
	RectangleStruct const box{point.X - width / 2 - 4, point.Y + 32, width + 8, height + 8};
	HsvColor const hsv{scheme->BaseColor.R, scheme->BaseColor.G, scheme->BaseColor.B}; // +0x308
	ColorStruct rgb;
	hsv.ToRgb(&rgb); // 0x517440
	RectangleStruct cut;
	Drawing::Intersect(&cut, box, bounds, nullptr, nullptr); // 0x421B60
	unsigned const color = (static_cast<unsigned>(rgb.B) >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31)
		| (static_cast<unsigned>(rgb.G) >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31)
		| (static_cast<unsigned>(rgb.R) >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31);
	surface->FillRect(cut, 0);       // slot 5
	surface->DrawRect(&cut, color);  // slot 22
	font->SetField41(true);          // 0x433C90
	LTRBStruct const area{bounds.X, bounds.Y, bounds.X + bounds.Width - 1, bounds.Y + bounds.Height - 1};
	font->SetBounds(&area);          // 0x433CA0
	font->SetColor(static_cast<unsigned short>(color)); // 0x433C70
	BitText::Instance.DrawText(font, surface, text, box.X + 4, box.Y + 4, 200, box.Height, 0, 0, 0); // 0x89C4B8, 0x434CD0
}

// gamemd 0x430650 BeaconClass::DrawRadar(Surface*, RectangleStruct, bool)
void BeaconClass::DrawRadar(Surface * surface, RectangleStruct bounds, bool toClear)
{
	BeaconManagerClass const & manager = BeaconManagerClass::Instance; // 0x89C3B0
	if constexpr (Fixes::Enabled) {
		// FIX BeaconRadarNoPeriod: the executable divides the frame by a
		// RadarBeaconAnimPeriod of 0 (the art not loaded: an idiv fault);
		// this does nothing then.
		if (manager.RadarBeaconAnimPeriod == 0) { // 0x89C42C
			return;
		}
	}
	int const frame = Unsorted::CurrentFrame % manager.RadarBeaconAnimPeriod; // 0xA8ED84
	if (frame >= manager.RadarBeaconFrameCount + 1 && !toClear) { // 0x89C428
		return;
	}
	RadarClass & radar = RadarClass::Instance; // 0x87F7E8
	Point2D buffer;
	Point2D const point = *radar.GetCrdOnRadar(&buffer, &Coord, true); // 0x6557F0; the beacon's +0x00
	if (frame < manager.RadarBeaconFrameCount && !toClear) {
		HouseClass const * const house = HouseClass::ArrayItems[HouseID]; // 0xA8022C, +0x110
		ConvertClass * const convert = ColorScheme::Array.Items[house->ColorSchemeIndex]->LightConvert; // 0xB054D4; +0x16054, +0x30C
		CC_Draw_Shape(surface, convert, BeaconManagerClass::RadarBeaconArt, frame, &point, &bounds, 0x600, nullptr, 0, 0,
			1000, 0, nullptr, 0, 0, 0); // 0x4AED70; 0x89C478
	}

	int const width = manager.RadarBeaconSize.X;  // 0x89C420
	int const height = manager.RadarBeaconSize.Y; // 0x89C424
	int const left = point.X - width / 2;
	int const top = point.Y - height / 2;
	int const screenX = radar.unknown_rect_149C.X + left; // 0x880C84
	int const screenY = radar.unknown_rect_149C.Y + top;  // 0x880C88
	RectangleStruct const & dirty = radar.unknown_rect_120C; // 0x8809F4
	RectangleStruct joined;
	if (dirty.Width <= 0 || dirty.Height <= 0) {
		joined = RectangleStruct{screenX, screenY, width, height};
	} else if (width <= 0 || height <= 0) {
		joined = dirty;
	} else {
		int x = dirty.X;
		int y = dirty.Y;
		int w = dirty.Width;
		int h = dirty.Height;
		if (x > screenX) {
			w += x - screenX;
			x = screenX;
		}
		if (y > screenY) {
			h += y - screenY;
			y = screenY;
		}
		// Quirk kept: one pixel more than the box needs.
		if (w + x < screenX + width) {
			w = screenX - x + 1 + width;
		}
		if (h + y < screenY + height) {
			h = screenY - y + 1 + height;
		}
		joined = RectangleStruct{x, y, w, h};
	}
	RectangleStruct cut;
	Drawing::Intersect(&cut, joined, radar.unknown_rect_149C, nullptr, nullptr); // 0x421B60
	radar.unknown_rect_120C = cut;

	for (int y = top; y < top + height; ++y) {
		for (int x = left; x < left + width; ++x) {
			Point2D const pixel{x, y};
			radar.RefreshCrd(&pixel); // 0x6562D0
		}
	}
}
