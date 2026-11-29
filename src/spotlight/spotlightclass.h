#pragma once

#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class Surface;

// A searchlight circle drawn on the map (YRpp SpotlightClass.h), 0x18
// bytes. Converted from gamemd 0x5FF250 / 0x5FF2D0 / 0x5FF320; Draw
// (0x5FF850) in wave 14a; UpdateAll (0x5FF390) and DrawAll (0x5FFFA0)
// later.
class SpotlightClass
{
public:
	// A spotlight of `size` at `coords`, appended to Array (when the
	// vector takes it).
	SpotlightClass(CoordStruct coords, int size);

	// Leaves Array.
	~SpotlightClass();

	// Widens the movement radius by 8; at 80 the spotlight deletes itself
	// (it must have been made with `new`, and is gone when this returns).
	void Update();

	// Lightens the frame on DSurface::Temp under the spotlight's circle.
	// Nothing is drawn when none of the flags 2, 4, 8 is set and
	// FPSCounter::CurrentFrameRate is below Detail::GetMinFrameRate(),
	// when TacticalClass::CoordsToClient finds the spot off the view, or
	// when the scenario has fog of war and MapClass::IsLocationFogged is
	// true there. The circle is the picture SurfaceCache[i] (i from
	// RadiusScale[MovementRadius]: below 64 it is scaled by Size / 64,
	// toward zero), 255 x 127 pixels of strengths with its corner 128 left
	// and 64 above the spot, clipped to DSurface::ViewBounds by
	// Drawing::ClipAndLock. Without flags and with PixelLayout 0..3 one of
	// the SpotlightBlend blitters lightens (the table one when DrawBuffer
	// is there). Otherwise each pixel under a strength `a` above 0 is
	// split by the Drawing shifts into three bytes and packed back: flag 1
	// darkens all three to c * (256 - a) >> 8; else with any of 2, 4, 8
	// each channel whose flag is clear (2 red, 4 green, 8 blue) becomes
	// c * (256 + a) >> 8 held to 255 and the others stay; else all three
	// do. Both surfaces are unlocked after (slot 24). Without
	// DSurface::Temp, with a picture index outside the 74 or a picture
	// that is not made, the executable calls through a null or a stray
	// pointer (the fix SpotlightPictureBound draws nothing; a radius
	// outside the scale table, read past it, too: SpotlightRadiusBound).
	void Draw();

	// (?) Update for every spotlight, the last first (the count is read
	// once; a spotlight that goes leaves the ones before it in place).
	// Update's body is inlined in the executable. A null entry's radius is
	// read and written before the executable's null test, a fault (FIX
	// SpotlightUpdateAllNullEntry, see UpdateAll: it is passed over). Named
	// by behavior.
	static void UpdateAll();

	// Draw for every spotlight, the last first (the count is read once).
	// A null entry has Draw called on it (the fix
	// SpotlightDrawAllNullEntry passes it over).
	static void DrawAll();

	// (?) Frees the drawing cache: the buffer DrawBuffer (plain operator
	// delete) and each of the 74 pictures of SurfaceCache (through its
	// deleting destructor); all become null. Quirk kept: CacheBuilt
	// (0xAC1834) is left as it is. Named by behavior.
	static void FreeCache();

	// (?) The drawing cache made (0x5FF420; the start-up's
	// Game::Init_Bulk_Data calls it). Unless CacheBuilt: the 74 pictures
	// of SurfaceCache (BSurfaces of 256 x 128, one byte a pixel, made when
	// missing, filled with 0), each the even rows of a 256 x 256 picture of
	// filled circles centred at (128, 128): the first 64 for the sizes 1,
	// 3, ... 127, each a pile of circles from the size down by 2 with the
	// colours 12, 16, ... (held to 255); the last ten one circle each of
	// the colours 0x80, 0x7A, ... 0x4A and the radius i less
	// RulesClass SpotlightRadius x 60 x -5/1792 (x87, truncated); then
	// CacheBuilt set. Each time: PixelLayout from Drawing::GetColorMode;
	// with MMX (Game::IdentifyProcessor) and no DrawBuffer the
	// 0x40000-byte table made: for each 16-bit pixel value the three
	// channels unpacked with the Drawing shifts as 0x00RRGGBB. Named by
	// behavior.
	static void Build_Cache();

	static DynamicVectorClass<SpotlightClass *> Array; // 0xAC1678

	// (?) The pictures of the circles, one per size, made by Build_Cache
	// when CacheBuilt is clear: BSurfaces of 256 x 128.
	// Named by behavior.
	static Surface * SurfaceCache[74]; // 0xAC1698
	// (?) Whether 0x5FF420 has made SurfaceCache. Named by behavior.
	static bool CacheBuilt;            // 0xAC1834
	// (?) The lookup table of Draw's table blitters (SpotlightBlend:
	// four bytes per 16-bit pixel value); without it Draw uses the
	// bit-field blitters. Named by behavior.
	static void * DrawBuffer;          // 0xAC1838
	// (?) The screen's pixel layout as Build_Cache (0x5FF420) reads it
	// (0 555, 1 556, 2 565, 3 655); -1 in the executable's data, which
	// leaves Draw on its plain loops. Named by behavior.
	static int PixelLayout;            // 0x833588
	// (?) The picture of each movement radius 0..89 (the executable's
	// data: 5 to 60 in fives, 61, 62, 63, 63, 63, then 62 down to 0 for
	// the radii a spotlight grows through, then 64 to 73 for 80..89, the
	// building lights' circles (BuildingLightClass::DrawIt), unscaled).
	// Named by behavior.
	static signed char RadiusScale[90]; // 0x83358C

	CoordStruct Coords;       // +0x00
	int MovementRadius = 0;   // +0x0C
	int Size = 0;             // +0x10
	unsigned DisableFlags = 0; // +0x14  YRpp SpotlightFlags
};
