#include "spotlight/spotlightclass.h"

#include "drawing/drawing.h"
#include "game/fpscounter.h"
#include "graphics/cliplock.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "spotlight/spotlightblend.h"
#include "tactical/tacticalclass.h"

int SpotlightClass::PixelLayout = -1; // 0x833588

signed char SpotlightClass::RadiusScale[90] = { // 0x83358C (90 bytes, then 2 of padding)
	5, 10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 61, 62, 63, 63, 63, 62, 61, 60,
	59, 58, 57, 56, 55, 54, 53, 52, 51, 50, 49, 48, 47, 46, 45, 44, 43, 42, 41, 40,
	39, 38, 37, 36, 35, 34, 33, 32, 31, 30, 29, 28, 27, 26, 25, 24, 23, 22, 21, 20,
	19, 18, 17, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0,
	64, 65, 66, 67, 68, 69, 70, 71, 72, 73, // the building lights' radii 80..89
};

namespace {

// A channel out of a pixel: the 16-bit pixel shifted right (shr cl, bx),
// then the byte shifted left (shl cl, bl); the processor takes the counts
// modulo 32.
unsigned Channel(unsigned pixel, int right, int left)
{
	return (((pixel & 0xFFFF) >> (right & 31)) << (left & 31)) & 0xFF;
}

// A channel back into place: shifted right, then left (sar, shl).
unsigned Place(unsigned channel, int right, int left)
{
	return (channel >> (right & 31)) << (left & 31);
}

unsigned Pack(unsigned red, unsigned green, unsigned blue)
{
	return Place(red, Drawing::RedShiftRight, Drawing::RedShiftLeft)
		| Place(green, Drawing::GreenShiftRight, Drawing::GreenShiftLeft)
		| Place(blue, Drawing::BlueShiftRight, Drawing::BlueShiftLeft);
}

unsigned Scale(unsigned channel, unsigned factor)
{
	unsigned const scaled = (channel * factor) >> 8;
	return scaled > 0xFF ? 0xFF : scaled;
}

} // namespace

// gamemd 0x5FF850 SpotlightClass::Draw()
void SpotlightClass::Draw()
{
	unsigned const flags = DisableFlags & 0xF; // +0x14
	if ((flags & 0xE) == 0) {
		unsigned const minimum = Detail::GetMinFrameRate(); // 0x55AF60
		if (FPSCounter::CurrentFrameRate < minimum) {      // 0xABCD44
			return;
		}
	}
	Point2D client;
	if (!TacticalClass::Instance->CoordsToClient(&Coords, &client)) { // 0x887324, 0x6D2140
		return;
	}
	if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0 // 0xA8B230
		&& MapClass::Instance.IsLocationFogged(Coords)) {                                          // 0x5865E0
		return;
	}
	RectangleStruct destRect(client.X - 0x80, client.Y - 0x40, 0xFF, 0x7F);
	RectangleStruct const destClip = DSurface::ViewBounds; // 0x886FA0
	Surface * const dest = DSurface::Temp;                  // 0x887314
	if constexpr (Fixes::Enabled) {
		// FIX SpotlightRadiusBound: the executable reads the scale table
		// at a radius outside its 90 bytes (the data around it); this
		// draws nothing then.
		if (MovementRadius < 0 || MovementRadius >= 90) { // +0x0C
			return;
		}
	}
	int index = RadiusScale[MovementRadius];
	if (index < 0x40) {
		index = (Size * index) / 64; // +0x10; cdq, and 0x3F, add, sar 6: toward zero
	}
	if constexpr (Fixes::Enabled) {
		// FIX SpotlightPictureBound: the executable indexes the 74
		// pictures unchecked and calls through what it finds there (a
		// stray pointer past them, null for a picture not made), and
		// through a null DSurface::Temp; this draws nothing then.
		if (index < 0 || index >= 74 || dest == nullptr || SurfaceCache[index] == nullptr) {
			return;
		}
	}
	Surface * const picture = SurfaceCache[index]; // 0xAC1698
	int const pitch = dest->GetPitch();             // slot 29
	RectangleStruct const pictureBounds(0, 0, 0xFF, 0x7F);
	RectangleStruct pictureRect(0, 0, 0xFF, 0x7F);
	bool overlap = false;
	void * destPixels = nullptr;
	void * picturePixels = nullptr;
	if (!Drawing::ClipAndLock(dest, &destClip, &destRect, picture, &pictureBounds, &pictureRect, &overlap,
			&destPixels, &picturePixels)) { // 0x7BC040
		return;
	}
	unsigned char const * strengths = static_cast<unsigned char const *>(picturePixels);
	unsigned short * pixels = static_cast<unsigned short *>(destPixels);
	int const width = pictureRect.Width;
	int const height = pictureRect.Height;
	unsigned char const * const table = static_cast<unsigned char const *>(DrawBuffer); // 0xAC1838
	bool blitted = false;
	if (flags == 0) {
		blitted = true;
		switch (PixelLayout) { // 0x833588
		case 0:
			if (table != nullptr) {
				SpotlightBlend::BrightenTable555(strengths, pixels, 0x100, pitch, width, height, table); // 0x7DF3C2
			} else {
				SpotlightBlend::Brighten555(strengths, pixels, 0x100, pitch, width, height); // 0x7DF191
			}
			break;
		case 1:
			if (table != nullptr) {
				SpotlightBlend::BrightenTable556(strengths, pixels, 0x100, pitch, width, height, table); // 0x7DF500
			} else {
				SpotlightBlend::Brighten556(strengths, pixels, 0x100, pitch, width, height); // 0x7DF0B4
			}
			break;
		case 2:
			if (table != nullptr) {
				SpotlightBlend::BrightenTable565(strengths, pixels, 0x100, pitch, width, height, table); // 0x7DF280
			} else {
				SpotlightBlend::Brighten565(strengths, pixels, 0x100, pitch, width, height); // 0x7DEEFA
			}
			break;
		case 3:
			if (table != nullptr) {
				SpotlightBlend::BrightenTable655(strengths, pixels, 0x100, pitch, width, height, table); // 0x7DF640
			} else {
				SpotlightBlend::Brighten655(strengths, pixels, 0x100, pitch, width, height); // 0x7DEFD7
			}
			break;
		default:
			blitted = false;
			break;
		}
	}
	if (!blitted) {
		// The plain loops: the picture's rows are 0x100 bytes apart.
		bool const darken = (DisableFlags & 1) != 0; // +0x14, read again here
		for (int row = 0; row < height; ++row) {
			unsigned char const * strength = strengths;
			unsigned short * pixel = pixels;
			for (int column = 0; column < width; ++column, ++strength, ++pixel) {
				unsigned const a = *strength;
				if (a == 0) {
					continue;
				}
				unsigned const value = *pixel;
				unsigned red = Channel(value, Drawing::RedShiftLeft, Drawing::RedShiftRight);
				unsigned green = Channel(value, Drawing::GreenShiftLeft, Drawing::GreenShiftRight);
				unsigned blue = Channel(value, Drawing::BlueShiftLeft, Drawing::BlueShiftRight);
				if (darken) {
					unsigned const factor = 0x100 - a;
					red = (red * factor) >> 8;
					green = (green * factor) >> 8;
					blue = (blue * factor) >> 8;
				} else {
					// The flags are read again for every pixel (+0x14).
					unsigned const kept = DisableFlags;
					unsigned const factor = a + 0x100;
					if ((kept & 2) == 0) {
						red = Scale(red, factor);
					}
					if ((kept & 4) == 0) {
						green = Scale(green, factor);
					}
					if ((kept & 8) == 0) {
						blue = Scale(blue, factor);
					}
				}
				*pixel = static_cast<unsigned short>(Pack(red, green, blue));
			}
			strengths += 0x100;
			pixels = reinterpret_cast<unsigned short *>(reinterpret_cast<unsigned char *>(pixels) + pitch);
		}
	}
	dest->Unlock();    // slot 24
	picture->Unlock(); // slot 24
}

// gamemd 0x5FFFA0 SpotlightClass::DrawAll()
void SpotlightClass::DrawAll()
{
	for (int i = Array.Count - 1; i >= 0; --i) { // 0xAC1688, read once
		SpotlightClass * const light = Array.Items[i]; // 0xAC167C
		// FIX SpotlightDrawAllNullEntry: the executable calls Draw on a
		// null entry; this passes it over.
		if (!Fixes::Enabled || light != nullptr) {
			light->Draw(); // 0x5FF850
		}
	}
}
