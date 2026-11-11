#include "graphics/surface.h"

#include "drawing/drawing.h"
#include "game/initialvalues.h"

#include <cstdint>
#include <cstring>

// The four words the initializer 0x40DA20 stores: {0, 0, 640, 400}.
RectangleStruct DSurface::ViewBounds = {InitialValues::DSurface_ViewBounds, InitialValues::g_886fa4,
	InitialValues::g_886fa8, InitialValues::g_886fac};

// gamemd 0x7BB050 XSurface::FillRectEx(RectangleStruct const &, RectangleStruct const &, unsigned)
bool XSurface::FillRectEx(RectangleStruct const & clip, RectangleStruct const & rect, unsigned color)
{
	if (rect.Width <= 0 || rect.Height <= 0) {
		return false;
	}
	// The clip, cut to the surface (slot 30).
	RectangleStruct whole;
	RectangleStruct area;
	Drawing::Intersect(&area, clip, *GetRect(&whole), nullptr, nullptr);
	// The rectangle, moved to the clip's corner and cut to that.
	RectangleStruct const moved(Point2D(clip.X + rect.X, rect.Y + clip.Y), rect.Width, rect.Height);
	RectangleStruct fill;
	Drawing::Intersect(&fill, area, moved, nullptr, nullptr);
	int const width = fill.Width;
	int const height = fill.Height;
	if (width <= 0 || height <= 0) {
		return false;
	}
	int const pitch = GetPitch(); // slot 29
	Point2D const corner = fill.TopLeft();
	char * row = static_cast<char *>(Lock(corner.X, corner.Y)); // slot 23
	if (row == nullptr) {
		// Quirk: the failed lock is not given back (an XSurface counts it
		// all the same).
		return false;
	}
	if (GetBytesPerPixel() == 1) { // slot 28
		for (int y = 0; y < height; ++y) {
			std::memset(row, static_cast<unsigned char>(color), static_cast<unsigned>(width));
			row += pitch;
		}
		Unlock(); // slot 24
		return true;
	}

	// Sixteen bits per pixel. The original has three loops, picked by the
	// address of the first pixel, and two of them store pairs of pixels as
	// the dword `color << 16 | color`. Quirk: with a colour above 0xFFFF
	// the upper word of that dword is the colour's low word OR its high
	// word, so every second pixel of the paired part differs; a 16-bit
	// colour gives `width` equal words per row on every path.
	unsigned short const word = static_cast<unsigned short>(color);
	unsigned const pair = color << 16 | color;
	unsigned short const pairLow = static_cast<unsigned short>(pair);
	unsigned short const pairHigh = static_cast<unsigned short>(pair >> 16);
	auto put = [](char * at, unsigned short value) { std::memcpy(at, &value, sizeof value); };
	std::uintptr_t const alignment = reinterpret_cast<std::uintptr_t>(row) & 3;
	for (int y = 0; y < height; ++y) {
		char * at = row;
		if (alignment == 0) {
			// Pairs from the first pixel, then the odd one.
			for (int i = width >> 1; i > 0; --i) {
				put(at, pairLow);
				put(at + 2, pairHigh);
				at += 4;
			}
			if ((width & 1) != 0) {
				put(at, word);
			}
		} else if (alignment == 2) {
			// One pixel to reach a dword boundary, pairs, the odd one.
			put(at, word);
			at += 2;
			for (int i = (width - 1) >> 1; i > 0; --i) {
				put(at, pairLow);
				put(at + 2, pairHigh);
				at += 4;
			}
			if (((width - 1) & 1) != 0) {
				put(at, word);
			}
		} else {
			// An odd address: the 16-bit colour for every pixel.
			for (int i = 0; i < width; ++i) {
				put(at, word);
				at += 2;
			}
		}
		row += pitch;
	}
	Unlock(); // slot 24
	return true;
}

// gamemd 0x7BB020 XSurface::FillRect(RectangleStruct const &, unsigned)
bool XSurface::FillRect(RectangleStruct const & rect, unsigned color)
{
	RectangleStruct whole;
	return XSurface::FillRectEx(rect, *GetRect(&whole), color); // a direct call, not through slot 4
}

// gamemd 0x7BBAB0 XSurface::Fill(unsigned)
bool XSurface::Fill(unsigned color)
{
	// The surface's rectangle is asked twice (slot 30), once for each
	// argument.
	RectangleStruct rect;
	RectangleStruct clip;
	RectangleStruct const * const rectAnswer = GetRect(&rect);
	RectangleStruct const * const clipAnswer = GetRect(&clip);
	return FillRectEx(*clipAnswer, *rectAnswer, color); // slot 4
}

namespace {

bool Inside(Point2D const & point, RectangleStruct const & clip)
{
	return clip.X <= point.X && point.X < clip.Width + clip.X && clip.Y <= point.Y && point.Y < clip.Height + clip.Y;
}

} // namespace

// gamemd 0x7BAF90 XSurface::PutPixelClip(Point2D const &, unsigned short, RectangleStruct const &)
bool XSurface::PutPixelClip(Point2D const & point, unsigned short color, RectangleStruct const & clip)
{
	if (!Inside(point, clip)) {
		return false;
	}
	void * const pixel = Lock(point.X, point.Y); // slot 23
	if (pixel == nullptr) {
		return false; // the failed lock is not given back, as in FillRectEx
	}
	if (GetBytesPerPixel() == 2) { // slot 28
		std::memcpy(pixel, &color, sizeof color);
	} else {
		*static_cast<unsigned char *>(pixel) = static_cast<unsigned char>(color);
	}
	Unlock(); // slot 24
	return true;
}

// gamemd 0x7BAF10 XSurface::GetPixelClip(Point2D const &, RectangleStruct const &)
unsigned short XSurface::GetPixelClip(Point2D const & point, RectangleStruct const & clip)
{
	if (!Inside(point, clip)) {
		return 0;
	}
	void const * const pixel = Lock(point.X, point.Y); // slot 23
	if (pixel == nullptr) {
		return 0;
	}
	unsigned short value;
	if (GetBytesPerPixel() == 2) { // slot 28
		std::memcpy(&value, pixel, sizeof value);
	} else {
		value = *static_cast<unsigned char const *>(pixel);
	}
	Unlock(); // slot 24
	return value;
}

#include "convert/convertclass.h"

// MERGE: see the header; the pointers themselves are still
// convert/convertclass.cpp's.
Surface *& DSurface::Primary = ScreenSurface::Primary;     // 0x887308
Surface *& DSurface::Alternate = ScreenSurface::Alternate; // 0x887310
Surface * DSurface::Temp = nullptr;                        // 0x887314

// gamemd 0x7BBAF0 XSurface::CopyFromWhole(Surface *, bool, bool)
bool XSurface::CopyFromWhole(Surface * source, bool unknown1, bool unknown2)
{
	RectangleStruct buffer;
	RectangleStruct to = *GetRect(&buffer); // slot 30
	to.X = 0;
	to.Y = 0;
	RectangleStruct from = *source->GetRect(&buffer);
	from.X = 0;
	from.Y = 0;
	return CopyFromPart(&to, source, &from, unknown1, unknown2); // slot 2
}

// gamemd 0x7BAEB0 XSurface::SetPixel(Point2D *, COLORREF)
bool XSurface::SetPixel(Point2D const * point, unsigned color)
{
	void * const pixel = Lock(point->X, point->Y); // slot 23
	if (pixel == nullptr) {
		return false;
	}
	if (GetBytesPerPixel() == 2) { // slot 28
		unsigned short const word = static_cast<unsigned short>(color);
		std::memcpy(pixel, &word, sizeof word);
	} else {
		*static_cast<unsigned char *>(pixel) = static_cast<unsigned char>(color);
	}
	Unlock(); // slot 24
	return true;
}

// gamemd 0x7BAE60 XSurface::GetPixel(Point2D *)
unsigned XSurface::GetPixel(Point2D const * point)
{
	unsigned short value = 0;
	void const * const pixel = Lock(point->X, point->Y); // slot 23
	if (pixel != nullptr) {
		if (GetBytesPerPixel() == 2) { // slot 28
			std::memcpy(&value, pixel, sizeof value);
		} else {
			value = *static_cast<unsigned char const *>(pixel);
		}
		Unlock(); // slot 24
	}
	return value;
}

// gamemd 0x7BADC0 XSurface::DrawRectEx(RectangleStruct *, RectangleStruct *, int)
bool XSurface::DrawRectEx(RectangleStruct const * clip, RectangleStruct const * rect, unsigned color)
{
	int const right = rect->Width - 1 + rect->X;
	int const bottom = rect->Height - 1 + rect->Y;
	Point2D const topLeft{rect->X, rect->Y};
	Point2D const topRight{right, rect->Y};
	Point2D const bottomRight{right, bottom};
	Point2D const bottomLeft{rect->X, bottom};
	DrawLineEx(clip, &topLeft, &topRight, color);        // slot 11
	DrawLineEx(clip, &topLeft, &bottomLeft, color);
	DrawLineEx(clip, &topRight, &bottomRight, color);
	DrawLineEx(clip, &bottomLeft, &bottomRight, color);
	return true;
}

// gamemd 0x7BAD90 XSurface::DrawRect(RectangleStruct *, DWORD)
bool XSurface::DrawRect(RectangleStruct const * rect, unsigned color)
{
	RectangleStruct whole;
	return XSurface::DrawRectEx(GetRect(&whole), rect, color); // slot 30; a direct call of 0x7BADC0
}
