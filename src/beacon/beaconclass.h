#pragma once

#include "runtime/structures.h"

class Surface;

// A beacon a player placed on the map (YRpp BeaconClass.h), 0x114 bytes:
// where, which house and the text shown with it.
class BeaconClass
{
public:
	// Bits of Bitfield (?), named by behavior.
	enum : unsigned char
	{
		HasHouse = 0x1,  // SetCoordAndHouse set a house
		Flag2 = 0x2,     // selected: BeaconManagerClass::SelectBeaconAt sets it, DeselectAll clears it
	};

	// No position (the zero coordinates), the two flag bits cleared and an
	// empty text. The house is left as the memory held it.
	BeaconClass();

	// Stores the position unless it is the zero coordinates, and the house
	// when its index is below 8 (which also sets HasHouse).
	void SetCoordAndHouse(CoordStruct coords, int houseIndex);

	// Up to 127 characters of `text` (null: an empty text).
	void SetText(WideChar const * text);

	// (?) A bare `ret 0x1C`: seven words of arguments, nothing done. No
	// caller in the executable; the arguments' meaning is not known.
	void Ignore7(int, int, int, int, int, int, int);

	// (?) Flag2 (selected) set from bit 0 of `selected`, the other bits
	// kept. No caller in the executable.
	void SetSelected(bool selected);

	// (?) A bare `ret`. No caller in the executable.
	void Nothing();

	// (?) HasHouse cleared. No caller in the executable.
	void ClearHasHouse();

	// Whether the player at this computer sees the beacon: it has a house,
	// the two are allied both ways and that house is not defeated.
	bool VisibleToPlayer() const;

	// The beacon on the battlefield (YRpp's name and parameters): nothing
	// when its position is not in the view (TacticalClass::CoordsToClient).
	// The beacon shape (BeaconManagerClass::BeaconArt) is drawn there in
	// its house's colours (CC_Draw_Shape on `surface` within `bounds`,
	// flags 0x600, brightness 1000): frame game frame modulo half the
	// frame count, in the second half when the beacon is selected (Flag2).
	// Then its text, when it has one: a copy of it loses its last
	// character when that is a '_' or else a ' ' (the edit cursor), except
	// while the beacon is selected and the message list is being edited
	// (MessageListClass::IsEdit), when a last '_' blinks to a ' ' in the
	// first 250 ms of every 500 (timeGetTime). The text's size in the font
	// (BitFont::Instance, at most 200 wide) plus 8 gives a box centred 4
	// left of the beacon and 32 below it; that box cut to `bounds` is
	// filled with black (slot 5) and outlined (slot 22) in the house
	// colour's base colour (HSV to RGB, packed with the Drawing shifts),
	// and the text drawn 4 in from the box's corner in that colour (the
	// font's bounds `bounds`, last row and column inclusive; field 41 set;
	// BitText::DrawText, 200 wide, the box's height). With fewer than two
	// beacon frames (the art not loaded) the executable divides by zero;
	// FIX BeaconDrawNoFrames in the body draws nothing then.
	void Draw(Surface * surface, RectangleStruct bounds);

	// The beacon on the radar (YRpp's name and parameters): the radar
	// beacon shape's frame is the game frame modulo the manager's
	// RadarBeaconAnimPeriod; past the last frame plus one nothing is done
	// unless `toClear`. The beacon's radar pixel (RadarClass::GetCrdOnRadar,
	// clamped) gets the shape's frame drawn there in its house's colours
	// (CC_Draw_Shape on `surface` within `bounds`, flags 0x600, brightness
	// 1000) when the frame is a real one and not `toClear`. Then the box
	// of RadarBeaconSize centred there (half sizes toward zero) is moved
	// by the radar picture's corner and joined to the radar's redrawn
	// rectangle (unknown_rect_120C; quirk kept: a box past its right or
	// bottom edge widens it one pixel further), that cut to the picture's
	// rectangle (unknown_rect_149C), and every radar pixel of the box is
	// refreshed (RefreshCrd), row by row. With no animation period (the
	// art not loaded) the executable divides by zero; FIX
	// BeaconRadarNoPeriod in the body does nothing then.
	void DrawRadar(Surface * surface, RectangleStruct bounds, bool toClear);

	CoordStruct Coord{};            // +0x00
	unsigned char Bitfield = 0;     // +0x0C
	unsigned char gapD = 0;         // +0x0D
	WideChar Text[128] = {};        // +0x0E
	unsigned char field_10E = 0;    // +0x10E
	unsigned char field_10F = 0;    // +0x10F
	int HouseID = 0;                // +0x110
};
