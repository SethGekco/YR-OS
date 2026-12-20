#include "graphics/surface.h"

#include "drawing/clip.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "drawing/videomodeset.h"
#include "graphics/blitters.h"
#include "game/initialvalues.h"
#include "movie/movie.h"
#include "platform/ddrawpalette.h"
#include "platform/windowops.h"
#include "library/library.h"
#include "library/performance.h"
#include "runtime/fixes.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

// The four words the initializer 0x40DA20 stores: {0, 0, 640, 400}.
RectangleStruct DSurface::ViewBounds = {InitialValues::DSurface_ViewBounds, InitialValues::g_886fa4,
	InitialValues::g_886fa8, InitialValues::g_886fac};

// The four words the initializer 0x40DA80 stores: all 0.
RectangleStruct DSurface::SidebarBounds = {InitialValues::DSurface_SidebarBounds, InitialValues::g_886f94,
	InitialValues::g_886f98, InitialValues::g_886f9c};

// The four words the initializer 0x40DA50 stores: {0, 0, 640, 400}.
RectangleStruct DSurface::WindowBounds = {InitialValues::DSurface_WindowBounds, InitialValues::g_886fb4,
	InitialValues::g_886fb8, InitialValues::g_886fbc};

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
	if constexpr (Library::Points) {
		// LIBRARY Performance (Udo's Revenge): a 16-bit colour on rows 32
		// pixels or wider stored with SSE2 or AVX2 (the same pixels as the
		// loops below; a colour above 0xFFFF keeps the loops).
		if (Library::Performance::Fill16(row, width, height, pitch, color)) {
			Unlock(); // slot 24
			return true;
		}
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
Surface * DSurface::Sidebar = nullptr;                     // 0x887300
Surface * DSurface::Hidden = nullptr;                      // 0x88730C
Surface * DSurface::Temp = nullptr;                        // 0x887314
Surface * DSurface::Composite = nullptr;                   // 0x88731C

int Drawing::RenderWidth = 0;  // 0x8A00A4
int Drawing::RenderHeight = 0; // 0x8A00A8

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

namespace {

// The copier the two copy slots hand Drawing::BitBlit: the plain or the
// transparent one for the surface's pixel size; built on the stack (in
// the slot of an argument) in the original.
bool BlitWith(XSurface * dest, RectangleStruct const & to, Surface * source, RectangleStruct const & from,
	bool transparent)
{
	if (transparent) {
		if (dest->GetBytesPerPixel() == 1) { // slot 28
			BlitTrans<unsigned char> blitter; // 0x7F7C0C
			return Drawing::BitBlit(dest, &to, source, &from, &blitter, 0, 3, 1000, 0); // 0x437350
		}
		BlitTrans<unsigned short> blitter; // 0x7F7BF4
		return Drawing::BitBlit(dest, &to, source, &from, &blitter, 0, 3, 1000, 0);
	}
	if (dest->GetBytesPerPixel() == 1) {
		BlitPlain<unsigned char> blitter; // 0x7F7BDC
		return Drawing::BitBlit(dest, &to, source, &from, &blitter, 0, 3, 1000, 0);
	}
	BlitPlain<unsigned short> blitter; // 0x7F7BC4
	return Drawing::BitBlit(dest, &to, source, &from, &blitter, 0, 3, 1000, 0);
}

} // namespace

// gamemd 0x7BBB90 XSurface::CopyFromPart(RectangleStruct *, Surface *, RectangleStruct *, bool, bool)
bool XSurface::CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect,
	bool transparent, bool unknown2)
{
	(void)unknown2; // not read
	RectangleStruct sourceBuffer;
	RectangleStruct const & sourceWhole = *source->GetRect(&sourceBuffer); // slot 30
	RectangleStruct ownBuffer;
	RectangleStruct const & ownWhole = *GetRect(&ownBuffer);
	RectangleStruct to = *toRect;
	RectangleStruct from = *fromRect;
	if (!Drawing::BlitClip(to, ownWhole, from, sourceWhole)) { // 0x7BBE20
		return false;
	}
	return BlitWith(this, to, source, from, transparent);
}

// gamemd 0x7BBCF0 XSurface::CopyFrom(RectangleStruct *, RectangleStruct *, Surface *, RectangleStruct *, RectangleStruct *, bool, bool)
bool XSurface::CopyFrom(RectangleStruct const * toClip, RectangleStruct const * toRect, Surface * source,
	RectangleStruct const * fromClip, RectangleStruct const * fromRect, bool transparent, bool unknown2)
{
	(void)unknown2; // not read
	RectangleStruct to = *toRect;
	RectangleStruct from = *fromRect;
	if (!Drawing::BlitClip(to, *toClip, from, *fromClip)) { // 0x7BBE20
		return false;
	}
	return BlitWith(this, to, source, from, transparent);
}

// gamemd 0x7BAB90 XSurface::PlotLine(RectangleStruct *, Point2D *, Point2D *, bool (__fastcall *)(int *))
bool XSurface::PlotLine(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
	bool (*plot)(Point2D * point))
{
	RectangleStruct whole;
	RectangleStruct area;
	Drawing::Intersect(&area, *clip, *GetRect(&whole), nullptr, nullptr); // slot 30; 0x421B60
	Point2D from{start->X + area.X, start->Y + area.Y};
	Point2D to{end->X + area.X, end->Y + area.Y};
	if (!Line_In_Bounds(&from, &to, &area)) { // 0x7BC2B0
		return false;
	}
	if (from.X > to.X) {
		Point2D const swap = from;
		from = to;
		to = swap;
	}
	Point2D point;
	if (from.Y == to.Y) {
		for (int i = 0; i <= to.X - from.X; ++i) {
			point = Point2D{from.X + i, to.Y};
			plot(&point);
		}
	} else if (from.X == to.X) {
		int const span = std::abs(from.Y - to.Y);
		int const top = from.Y > to.Y ? to.Y : from.Y;
		for (int i = 0; i <= span; ++i) {
			point = Point2D{from.X, top + i};
			plot(&point);
		}
	} else {
		int const dx = to.X - from.X;
		int const dy = std::abs(to.Y - from.Y);
		int const step = to.Y - from.Y < 0 ? -1 : 1;
		int x = from.X;
		int y = from.Y;
		if (dx > dy) {
			int error = 2 * dy - dx;
			for (; x <= to.X; ++x) {
				point = Point2D{x, y};
				plot(&point);
				if (error > 0) {
					error -= 2 * dx;
					y += step;
				}
				error += 2 * dy;
			}
		} else {
			int error = 2 * dx - dy;
			for (int left = dy + 1; left != 0; --left) {
				point = Point2D{x, y};
				plot(&point);
				if (error > 0) {
					++x;
					error -= 2 * dy;
				}
				error += 2 * dx;
				y += step;
			}
		}
	}
	Unlock(); // slot 24, unpaired
	return true;
}

// gamemd 0x7BA8C0 XSurface::DrawDashedLine(Point2D *, Point2D *, int, bool *, int)
int XSurface::DrawDashedLine(Point2D const * start, Point2D const * end, int color, bool const * pattern, int offset)
{
	int x0 = start->X;
	int y0 = start->Y;
	int x1 = end->X;
	int y1 = end->Y;
	int direction = 1;
	int index = offset;
	if (x0 > x1) {
		x0 = end->X;
		y0 = end->Y;
		x1 = start->X;
		y1 = start->Y;
		int span = std::abs(x0 - x1);
		int const tall = std::abs(y0 - y1) + 1;
		if (span < tall) {
			span = tall;
		}
		index = (span + offset) % 16; // and 0x8000000F with the sign fix-up
		direction = -1;
	}
	int const bytesPerPixel = GetBytesPerPixel(); // slot 28
	unsigned char * pixel = static_cast<unsigned char *>(Lock(x0, y0)); // slot 23
	if (pixel == nullptr) {
		return index;
	}
	// The index is wrapped into 0..15 before each read.
	auto const on = [&]() {
		if (index < 0) {
			index += 0x10;
		}
		if (index >= 0x10) {
			index -= 0x10;
		}
		return pattern[index];
	};
	auto const put = [&](unsigned char * at, int column) {
		if (bytesPerPixel == 1) {
			at[column] = static_cast<unsigned char>(color);
		} else {
			unsigned short const word = static_cast<unsigned short>(color);
			std::memcpy(at + column * 2, &word, 2);
		}
	};
	if (y0 == y1) {
		// Quirk: two-byte pixels whatever the surface's size (on a one-byte
		// surface the run reaches twice as far as the line).
		for (int left = x1 - x0 + 1; left > 0; --left) {
			if (on()) {
				unsigned short const word = static_cast<unsigned short>(color);
				std::memcpy(pixel, &word, 2);
			}
			pixel += 2;
			index += direction;
		}
	} else if (x0 == x1) {
		int const pitch = y0 > y1 ? -GetPitch() : GetPitch(); // slot 29
		for (int left = std::abs(y1 - y0) + 1; left > 0; --left) {
			if (on()) {
				put(pixel, 0);
			}
			pixel += pitch;
			index += direction;
		}
	} else {
		int const dy = y1 - y0;
		int const dx = x1 - x0;
		int row = GetPitch();
		if (dy < 0) {
			row = -row;
		}
		int const tall = std::abs(dy);
		if (dx > tall) {
			int error = 2 * tall - dx;
			for (int i = 0; i < dx; ++i) {
				if (on()) {
					put(pixel, i);
				}
				if (error > 0) {
					pixel += row;
					error -= 2 * dx;
				}
				error += 2 * tall;
				index += direction;
			}
		} else {
			int error = 2 * dx - tall;
			int column = 0;
			for (int left = tall; left > 0; --left) {
				if (on()) {
					put(pixel, column);
				}
				if (error > 0) {
					++column;
					error -= 2 * tall;
				}
				error += 2 * dx;
				pixel += row;
				index += direction;
			}
		}
	}
	Unlock(); // slot 24
	return index;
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

namespace {

// One pixel of a line: a byte or a little-endian word.
void PutLinePixel(unsigned char * at, int bytesPerPixel, unsigned color)
{
	if (bytesPerPixel == 1) {
		*at = static_cast<unsigned char>(color);
	} else {
		unsigned short const word = static_cast<unsigned short>(color);
		std::memcpy(at, &word, sizeof word);
	}
}

} // namespace

// gamemd 0x7BA5E0 XSurface::DrawLine(Point2D *, Point2D *, COLORREF)
bool XSurface::DrawLine(Point2D const * start, Point2D const * end, unsigned color)
{
	RectangleStruct whole;
	return XSurface::DrawLineEx(GetRect(&whole), start, end, color); // slot 30; 0x7BA610
}

// gamemd 0x7BA610 XSurface::DrawLineEx(RectangleStruct *, Point2D *, Point2D *, COLORREF)
bool XSurface::DrawLineEx(RectangleStruct const * clip, Point2D const * start, Point2D const * end, unsigned color)
{
	RectangleStruct whole;
	RectangleStruct area;
	Drawing::Intersect(&area, *clip, *GetRect(&whole), nullptr, nullptr); // slot 30; 0x421B60
	Point2D from{start->X + area.X, start->Y + area.Y};
	Point2D to{end->X + area.X, end->Y + area.Y};
	if (!Line_In_Bounds(&from, &to, &area)) { // 0x7BC2B0
		return false;
	}
	if (from.X > to.X) {
		Point2D const swap = from;
		from = to;
		to = swap;
	}
	int const bytesPerPixel = GetBytesPerPixel(); // slot 28
	unsigned char * pixel = static_cast<unsigned char *>(Lock(from.X, from.Y)); // slot 23
	if (pixel == nullptr) {
		return false;
	}
	if (from.Y == to.Y) {
		// A row: rep stos of the colour byte on one byte per pixel.
		int const last = to.X - from.X;
		for (int i = 0; i <= last; ++i) {
			PutLinePixel(pixel + i * (bytesPerPixel == 1 ? 1 : 2), bytesPerPixel, color);
		}
	} else if (from.X == to.X) {
		// A column, up or down.
		int const step = from.Y > to.Y ? -GetPitch() : GetPitch(); // slot 29
		int const span = to.Y - from.Y;
		int const count = span < 0 ? -span : span;
		for (int i = 0; i <= count; ++i) {
			PutLinePixel(pixel, bytesPerPixel, color);
			pixel += step;
		}
	} else {
		int const dy = to.Y - from.Y;
		int const dx = to.X - from.X;
		int step = GetPitch(); // slot 29
		if (dy < 0) {
			step = -step;
		}
		int const ady = dy < 0 ? -dy : dy;
		int const stride = bytesPerPixel == 1 ? 1 : 2;
		if (dx > ady) {
			// Along the row: dx pixels, the last one not drawn.
			int error = 2 * ady - dx;
			for (int i = 0; i < dx; ++i) {
				PutLinePixel(pixel + i * stride, bytesPerPixel, color);
				if (error > 0) {
					pixel += step;
					error -= 2 * dx;
				}
				error += 2 * ady;
			}
		} else {
			// Along the column: |dy| pixels, the last one not drawn.
			int error = 2 * dx - ady;
			int column = 0;
			for (int i = 0; i < ady; ++i) {
				PutLinePixel(pixel + column * stride, bytesPerPixel, color);
				if (error > 0) {
					++column;
					error -= 2 * ady;
				}
				error += 2 * dx;
				pixel += step;
			}
		}
	}
	Unlock(); // slot 24
	return true;
}

// gamemd 0x7BB920 XSurface::FillCircle(int, int, int, RectangleStruct, unsigned) (?)
// (from the disassembly; the pseudocode loses the stack slots the original
// reuses for the points)
void XSurface::FillCircle(int x, int y, int radius, RectangleStruct clip, unsigned color)
{
	int a = radius;
	int b = 0;
	int decision = 3 - 2 * radius;
	do {
		Point2D start{x - a, y + b};
		Point2D end{x + a, y + b};
		DrawLineEx(&clip, &start, &end, color); // slot 11
		start = Point2D{x - b, y + a};
		end = Point2D{x + b, y + a};
		DrawLineEx(&clip, &start, &end, color);
		start = Point2D{x - a, y - b};
		end = Point2D{x + a, y - b};
		DrawLineEx(&clip, &start, &end, color);
		start = Point2D{x - b, y - a};
		end = Point2D{x + b, y - a};
		DrawLineEx(&clip, &start, &end, color);
		if (decision < 0) {
			decision += 6 + 4 * b;
		} else {
			decision += 10 + 4 * (b - a);
			--a;
		}
		++b;
	} while (a >= b);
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

// ---------------------------------------------------------------------------
// DSurface (vtable 0x7E85D4)
// ---------------------------------------------------------------------------

bool DSurface::AllowDirect3D = false;          // 0x8A0DEF
bool DSurface::AllowSoftwareBlitFills = true;  // 0x8205D4, set in the executable's data
bool DSurface::WindowedMode = false;           // 0x89F978
bool DSurface::IsFocused = false;              // 0xA8ED80

namespace {

// The bytes per pixel and the video-memory flag a description gives (the
// two stores that follow every GetSurfaceDesc and Lock).
void TakeDescription(DSurface & surface, Platform::DDSurfaceDesc const & desc)
{
	surface.BytesPerPixel = static_cast<int>((desc.PixelFormat.RGBBitCount + 7) >> 3); // +0x54
	surface.IsInVideoRam = ((desc.Caps >> 14) & 1) != 0;                              // +0x68
}

// A description as the executable starts one: zeroed, dwSize 0x6C.
Platform::DDSurfaceDesc * NewDescription()
{
	auto * desc = new Platform::DDSurfaceDesc{};
	desc->Size = 0x6C;
	return desc;
}

} // namespace

// gamemd 0x4BA5A0 DSurface::DSurface(int, int, bool, bool)
DSurface::DSurface(int width, int height, bool system, bool video) : XSurface(width, height)
{
	// The original stores the XSurface fields itself (0x5FE020 inlined).
	VideoSurfaceDescription = new Platform::DDSurfaceDesc{};
	Platform::DDSurfaceDesc & desc = *VideoSurfaceDescription;
	desc.Size = 0x6C;
	desc.Flags = Platform::DDSD_CAPS | Platform::DDSD_HEIGHT | Platform::DDSD_WIDTH; // 7
	desc.Width = static_cast<unsigned>(width);
	desc.Height = static_cast<unsigned>(height);
	if (system) {
		desc.Caps = Platform::DDSCAPS_SYSTEMMEMORY; // 0x800
	}
	if (AllowDirect3D && video) {
		desc.Caps = Platform::DDSCAPS_3DDEVICE | Platform::DDSCAPS_OFFSCREENPLAIN; // 0x2040
	}
	if constexpr (Fixes::Enabled) {
		// FIX DSurfaceNoDirectDraw: the executable calls CreateSurface
		// through a null DirectDraw object (a fault); this makes no
		// DirectDraw surface then.
		if (Platform::DirectDraw == nullptr) {
			return;
		}
	}
	Platform::DirectDraw->CreateSurface(&desc, &VideoSurfacePtr, nullptr); // +0x18; the answer is not read
	if (VideoSurfacePtr != nullptr) {
		desc = Platform::DDSurfaceDesc{};
		desc.Size = 0x6C;
		VideoSurfacePtr->GetSurfaceDesc(&desc); // +0x58; the answer is not read
		TakeDescription(*this, desc);
	}
}

// gamemd 0x4BA720 DSurface::DSurface() (?)
DSurface::DSurface() : XSurface(0, 0)
{
	VideoSurfaceDescription = NewDescription();
}

// gamemd 0x4BAC60 DSurface::DSurface(IDirectDrawSurface *) (?)
DSurface::DSurface(Platform::IDirectDrawSurface * surface) : XSurface(0, 0)
{
	VideoSurfacePtr = surface;
	if (surface == nullptr) {
		return;
	}
	VideoSurfaceDescription = NewDescription();
	if (surface->GetSurfaceDesc(VideoSurfaceDescription) == Platform::DD_OK) { // +0x58
		TakeDescription(*this, *VideoSurfaceDescription);
		Width = static_cast<int>(VideoSurfaceDescription->Width);
		Height = static_cast<int>(VideoSurfaceDescription->Height);
	}
}

// gamemd 0x4BA6B0 DSurface::~DSurface()
// gamemd 0x4C1AC0 DSurface::~DSurface() (deleting)
DSurface::~DSurface()
{
	if (IsAllocated && VideoSurfacePtr != nullptr && Platform::Clipper != nullptr) {
		VideoSurfacePtr->SetClipper(nullptr); // +0x70
		Platform::Clipper->Release();         // +0x08
		Platform::Clipper = nullptr;
	}
	delete VideoSurfaceDescription;
	VideoSurfaceDescription = nullptr;
	if (VideoSurfacePtr != nullptr) {
		VideoSurfacePtr->Release(); // +0x08
	}
	VideoSurfacePtr = nullptr;
}

namespace {

// One component's shifts from its mask in the primary's pixel format:
// `left` counts the mask's trailing zero bits (shifting it down, an
// arithmetic shift, at most 16 times); `right` how often the mask so
// moved goes up by one before bit 7 is set (only its low byte tested; at
// most 8).
void MaskShifts(unsigned mask, int & left, int & right)
{
	int value = static_cast<int>(mask);
	left = 0;
	while (left < 16 && (value & 1) == 0) {
		value >>= 1; // sar
		++left;
	}
	unsigned up = static_cast<unsigned>(value);
	right = 0;
	while (right < 8 && (up & 0x80u) == 0) {
		up <<= 1;
		++right;
	}
}

// A translucency mask: `bits` per component, moved right by its right
// shift and left by its left one, the three ORed (kept as a word).
unsigned short TranslucencyMask(unsigned bits)
{
	unsigned const blue = (bits >> Drawing::BlueShiftRight) << Drawing::BlueShiftLeft;
	unsigned const green = (bits >> Drawing::GreenShiftRight) << Drawing::GreenShiftLeft;
	unsigned const red = (bits >> Drawing::RedShiftRight) << Drawing::RedShiftLeft;
	return static_cast<unsigned short>(blue | green | red);
}

// The number Drawing::ColorMode gets for the shifts just taken (the
// branches as the executable has them); -1 when they match none.
int ColorModeOfShifts()
{
	using namespace Drawing;
	if (BlueShiftLeft != 0) {
		return -1;
	}
	if (BlueShiftRight == 3) {
		if (GreenShiftLeft != 5) {
			return -1;
		}
		if (GreenShiftRight == 3) {
			if (RedShiftLeft == 10) {
				return RedShiftRight == 3 ? 0 : -1; // 5-5-5
			}
			return RedShiftLeft == 11 && RedShiftRight == 2 ? 1 : -1;
		}
		if (GreenShiftRight == 2) {
			return RedShiftLeft == 11 && RedShiftRight == 3 ? 2 : -1; // 5-6-5
		}
		// (The executable tests GreenShiftRight == 3 again here: never
		// true.)
		return -1;
	}
	if (BlueShiftRight == 2) {
		return GreenShiftLeft == 6 && GreenShiftRight == 3 && RedShiftLeft == 11 && RedShiftRight == 3 ? 1 : -1;
	}
	return -1;
}

} // namespace

// gamemd 0x4BA770 DSurface::Create_Primary(DSurface **) (?)
DSurface * DSurface::Create_Primary(DSurface ** backBuffer)
{
	// "DSurface::Create_Primary" (0x4068E0, the compiled-out log; every
	// log line here is dropped).
	int const caps = Video_Hardware_Caps(); // 0x4A4620
	Game::CanStretchBlit = (caps & 0x40) != 0; // 0x8A0DEE
	// "DSurface::AllowStretchBlits = %s" (dropped).
	if ((caps & 0x10) == 0) {
		AllowSoftwareBlitFills = false; // 0x8205D4
	}
	// "DSurface::AllowHWFill = %s" (dropped).

	// operator new(0x24) and DSurface() (0x4BA720) in line: a zeroed
	// description of size 0x6C.
	auto * const surface = new DSurface();
	Platform::DDSurfaceDesc & desc = *surface->VideoSurfaceDescription; // +0x20
	bool const chain = backBuffer != nullptr;
	desc.Flags = Platform::DDSD_CAPS;             // +0x04
	desc.Caps = Platform::DDSCAPS_PRIMARYSURFACE; // +0x68
	if (chain) {
		desc.Caps |= Platform::DDSCAPS_FLIP | Platform::DDSCAPS_COMPLEX; // 0x18
		desc.Flags |= Platform::DDSD_BACKBUFFERCOUNT;
		desc.BackBufferCount = 1; // +0x14
	}
	// "DSurface::Create_Primary - Creating surface" (dropped).
	if constexpr (Fixes::Enabled) {
		// FIX PrimaryNoDirectDraw: the executable calls CreateSurface
		// through a null DirectDraw object (0x8A0094, a fault); this deletes
		// the new surface and answers null then.
		if (Platform::DirectDraw == nullptr) {
			delete surface;
			return nullptr;
		}
	}
	int const made = Platform::DirectDraw->CreateSurface(&desc, &surface->VideoSurfacePtr, nullptr); // +0x18
	if (made != Platform::DD_OK) {
		Report_DirectDraw_Result(made, true); // 0x4A3DD0
		// "CreateSurface failed with error code %08x" (dropped).
		delete surface; // slot 0 with 1
		return nullptr;
	}
	// "CreateSurface OK" (dropped).
	if (chain) {
		Platform::DDSCaps wanted;
		wanted.Caps = Platform::DDSCAPS_BACKBUFFER; // 4
		Platform::IDirectDrawSurface * attached = nullptr; // a stack word the call writes
		if (surface->VideoSurfacePtr->GetAttachedSurface(&wanted, &attached) == Platform::DD_OK) { // +0x30
			*backBuffer = new DSurface(attached); // operator new(0x24), 0x4BAC60
		}
	}

	desc = Platform::DDSurfaceDesc{};
	desc.Size = 0x6C;
	if (surface->VideoSurfacePtr->GetSurfaceDesc(&desc) != Platform::DD_OK) { // +0x58
		// "Failed to get description of primary surface" (dropped); the
		// code goes on with what the description holds.
	}
	TakeDescription(*surface, desc);  // +0x10 from +0x54, +0x19 from +0x68
	surface->IsAllocated = true;      // +0x18
	surface->Width = static_cast<int>(desc.Width);   // +0x04 from +0x0C
	surface->Height = static_cast<int>(desc.Height); // +0x08 from +0x08
	Platform::PaletteSurface = surface->VideoSurfacePtr; // 0x8A009C

	if (Platform::DirectDraw->CreateClipper(0, &Platform::Clipper, nullptr) == Platform::DD_OK) { // +0x10; 0x8A0DCC
		void * const window = Platform::Get_Active_Window(); // 0x7E13AC
		if (Platform::Clipper->SetHWnd(0, window) == Platform::DD_OK) { // +0x20
			surface->VideoSurfacePtr->SetClipper(Platform::Clipper); // +0x70; the answer is not read
		}
	}

	Platform::PrimaryPixelFormat = desc.PixelFormat; // 0x8A0948 from +0x48, eight words
	if (surface->GetBytesPerPixel() == 2) { // slot 28
		Platform::DDPixelFormat const & format = Platform::PrimaryPixelFormat;
		MaskShifts(format.RBitMask, Drawing::RedShiftLeft, Drawing::RedShiftRight);     // 0x8A0958
		MaskShifts(format.GBitMask, Drawing::GreenShiftLeft, Drawing::GreenShiftRight); // 0x8A095C
		MaskShifts(format.BBitMask, Drawing::BlueShiftLeft, Drawing::BlueShiftRight);   // 0x8A0960
		Drawing::ColorMode = -1; // 0x8205D0
		Drawing::HalfbrightMask = TranslucencyMask(0x7F);    // 0x8A0DE8
		Drawing::QuarterbrightMask = TranslucencyMask(0x3F); // 0x8A0DEA
		Drawing::EighthbrightMask = TranslucencyMask(0x1F);  // 0x8A0DEC
		Drawing::ColorMode = ColorModeOfShifts();
	}
	// "DSurface::Create_Primary done" (dropped).
	return surface;
}

// gamemd 0x4BAD60 DSurface::GetBytesPerPixel() const
int DSurface::GetBytesPerPixel() const
{
	return BytesPerPixel;
}

// gamemd 0x4BAD70 DSurface::GetPitch() const
int DSurface::GetPitch() const
{
	return VideoSurfaceDescription->Pitch; // unchecked, as the original
}

// gamemd 0x4C1AB0 DSurface::IsDSurface() const
bool DSurface::IsDSurface() const
{
	return true;
}

// gamemd 0x4BAFE0 DSurface::IsSurfaceLost() const (?)
bool DSurface::IsSurfaceLost() const
{
	return VideoSurfacePtr != nullptr && VideoSurfacePtr->IsLost() == Platform::DDERR_SURFACELOST; // +0x60
}

// gamemd 0x4BB000 DSurface::RestoreIfLost() (?)
bool DSurface::RestoreIfLost()
{
	if (!WindowedMode && !IsFocused) {
		return false;
	}
	if (VideoSurfacePtr == nullptr || VideoSurfacePtr->IsLost() != Platform::DDERR_SURFACELOST) { // +0x60
		return true;
	}
	if (VideoSurfacePtr->Restore() != Platform::DD_OK || VideoSurfacePtr->IsLost() != Platform::DD_OK) { // +0x6C
		return false;
	}
	// A lost surface lost its lock as well: lock it again under the
	// same count.
	int const saved = LockLevel;
	if (saved > 0) {
		LockLevel = 0;
		Lock(0, 0); // slot 23
		++LockLevel;
		Unlock(); // slot 24
		LockLevel = saved;
	}
	return true;
}

// gamemd 0x4BACF0 DSurface::GetDC() (?)
void * DSurface::GetDC()
{
	void * dc = nullptr;
	if (!IsLocked()) { // slot 27 (+0x6C)
		if (VideoSurfacePtr->GetDC(&dc) != Platform::DD_OK) { // +0x1C, +0x44; unchecked
			return nullptr;
		}
		++LockLevel; // +0x0C
	}
	return dc;
}

// gamemd 0x4BAD30 DSurface::ReleaseDC(void *) (?)
bool DSurface::ReleaseDC(void * dc)
{
	if (VideoSurfacePtr->ReleaseDC(dc) == Platform::DD_OK && LockLevel > 0) { // +0x1C, +0x68
		--LockLevel;
	}
	return true;
}

// gamemd 0x4BAD80 DSurface::Lock(int, int)
void * DSurface::Lock(int x, int y)
{
	// The lost check is RestoreIfLost (0x4BB000) inlined.
	if (!RestoreIfLost()) {
		return nullptr;
	}
	if (x < 0 || y < 0) {
		return nullptr;
	}
	if (LockLevel == 0) {
		if constexpr (Fixes::Enabled) {
			// FIX DSurfaceLockNoSurface: the executable calls Lock through
			// a null DirectDraw surface (a fault); this answers null then.
			if (VideoSurfacePtr == nullptr) {
				return nullptr;
			}
		}
		Platform::DDSurfaceDesc desc{};
		desc.Size = 0x6C;
		if (VideoSurfacePtr->Lock(nullptr, &desc, Platform::DDLOCK_WAIT, nullptr) != Platform::DD_OK) { // +0x64
			return nullptr;
		}
		*VideoSurfaceDescription = desc;
		TakeDescription(*this, *VideoSurfaceDescription);
		Buffer = VideoSurfaceDescription->Surface; // +0x24
	}
	++LockLevel;
	int const pitch = GetPitch();                 // slot 29
	int const bytesPerPixel = GetBytesPerPixel(); // slot 28
	return static_cast<char *>(Buffer) + pitch * y + bytesPerPixel * x;
}

// gamemd 0x4BAF40 DSurface::Unlock()
bool DSurface::Unlock()
{
	// Unlike RestoreIfLost, a failed restore does not stop the unlock.
	if ((WindowedMode || IsFocused) && VideoSurfacePtr != nullptr
		&& VideoSurfacePtr->IsLost() == Platform::DDERR_SURFACELOST) { // +0x60
		if (VideoSurfacePtr->Restore() == Platform::DD_OK && VideoSurfacePtr->IsLost() == Platform::DD_OK) {
			int const saved = LockLevel;
			if (saved > 0) {
				LockLevel = 0;
				Lock(0, 0); // slot 23
				++LockLevel;
				Unlock(); // slot 24
				LockLevel = saved;
			}
		}
	}
	if (LockLevel <= 0) {
		return false;
	}
	if (--LockLevel == 0) {
		VideoSurfacePtr->Unlock(Buffer); // +0x80, unchecked as the original
		Buffer = nullptr;
	}
	return true;
}

// gamemd 0x4BAEC0 DSurface::CanLock(unsigned, unsigned)
bool DSurface::CanLock(unsigned unknown1, unsigned unknown2)
{
	(void)unknown1;
	(void)unknown2;
	if (LockLevel != 0) {
		return true;
	}
	Platform::DDSurfaceDesc desc{};
	desc.Size = 0x6C;
	if (VideoSurfacePtr->Lock(nullptr, &desc, 0, nullptr) != Platform::DD_OK) { // +0x64, no wait
		return false;
	}
	VideoSurfacePtr->Unlock(desc.Surface); // +0x80
	return true;
}

// gamemd 0x4BAF20 DSurface::CanBlit()
bool DSurface::CanBlit()
{
	return VideoSurfacePtr->GetBltStatus(Platform::DDGBS_CANBLT) == Platform::DD_OK; // +0x34
}

// gamemd 0x4C1A90 DSurface::CopyFromWhole(Surface *, bool, bool)
bool DSurface::CopyFromWhole(Surface * source, bool unknown1, bool unknown2)
{
	return XSurface::CopyFromWhole(source, unknown1, unknown2); // 0x7BBAF0
}

// gamemd 0x4BB080 DSurface::CopyFromPart(RectangleStruct *, Surface *, RectangleStruct *, bool, bool)
bool DSurface::CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect,
	bool transparent, bool unknown2)
{
	RectangleStruct sourceBuffer;
	RectangleStruct const * const sourceWhole = source->GetRect(&sourceBuffer); // slot 30, asked first
	RectangleStruct ownBuffer;
	RectangleStruct const * const ownWhole = GetRect(&ownBuffer);
	return CopyFrom(ownWhole, toRect, source, sourceWhole, fromRect, transparent, unknown2); // slot 3
}

namespace {

// The rectangle cut inlined twice in DSurface::CopyFrom: `rect` kept
// within `clip`, or a zero rectangle when either is empty or nothing is
// left (Drawing::Intersect without its deltas).
RectangleStruct CutTo(RectangleStruct const & rect, RectangleStruct const & clip)
{
	RectangleStruct const none{0, 0, 0, 0};
	if (clip.Width <= 0 || clip.Height <= 0 || rect.Width <= 0 || rect.Height <= 0) {
		return none;
	}
	RectangleStruct cut = rect;
	if (cut.X < clip.X) {
		cut.Width += cut.X - clip.X;
		cut.X = clip.X;
	}
	if (cut.Width < 1) {
		return none;
	}
	if (cut.Y < clip.Y) {
		cut.Height += cut.Y - clip.Y;
		cut.Y = clip.Y;
	}
	if (cut.Height < 1) {
		return none;
	}
	if (cut.X + cut.Width > clip.X + clip.Width) {
		cut.Width = clip.X - cut.X + clip.Width;
	}
	if (cut.Width < 1) {
		return none;
	}
	if (cut.Y + cut.Height > clip.Y + clip.Height) {
		cut.Height = clip.Y + clip.Height - cut.Y;
	}
	if (cut.Height < 1) {
		return none;
	}
	return cut;
}

// A Windows RECT for `rect` moved by `corner`.
Platform::DDRect ToDDRect(RectangleStruct const & rect, RectangleStruct const & corner)
{
	Platform::DDRect result;
	result.Left = corner.X + rect.X;
	result.Top = corner.Y + rect.Y;
	result.Right = rect.Width + corner.X + rect.X;
	result.Bottom = rect.Height + corner.Y + rect.Y;
	return result;
}

} // namespace

// gamemd 0x4BB0D0 DSurface::CopyFrom(RectangleStruct *, RectangleStruct *, Surface *, RectangleStruct *, RectangleStruct *, bool, bool)
// (from the disassembly; the pseudocode loses the stack slots)
bool DSurface::CopyFrom(RectangleStruct const * toClip, RectangleStruct const * toRect, Surface * source,
	RectangleStruct const * fromClip, RectangleStruct const * fromRect, bool transparent, bool unknown2)
{
	if (toClip->Width <= 0 || toClip->Height <= 0 || fromClip->Width <= 0 || fromClip->Height <= 0
		|| toRect->Width <= 0 || toRect->Height <= 0 || fromRect->Width <= 0 || fromRect->Height <= 0) {
		return false;
	}
	bool software = false;
	if (!source->IsDSurface() || source->IsLocked() || transparent) { // slots 33, 27
		software = true;
	} else if (source->GetBytesPerPixel() != GetBytesPerPixel()) { // slot 28, the source asked first
		software = true;
	}
	bool const preferSoftware = (IsAllocated && WindowedMode) ? false : unknown2;
	if (!software && preferSoftware) {
		// Not both in video memory (a non-DSurface source never gets here),
		// and no stretch: copied by hand.
		auto const * const other = static_cast<DSurface const *>(source);
		if ((!IsInVideoRam || (source->IsDSurface() && !other->IsInVideoRam)) && fromRect->Width == toRect->Width
			&& fromRect->Height == toRect->Height) {
			software = true;
		}
	}
	if (!RestoreIfLost()) { // inlined in the original
		return false;
	}
	if (software) {
		return XSurface::CopyFromPart(toRect, source, fromRect, transparent, true); // 0x7BBB90
	}
	RectangleStruct to = *toRect;
	RectangleStruct from = *fromRect;
	RectangleStruct sourceBuffer;
	RectangleStruct const fromArea = CutTo(*source->GetRect(&sourceBuffer), *fromClip); // slot 30
	RectangleStruct ownBuffer;
	RectangleStruct const toArea = CutTo(*GetRect(&ownBuffer), *toClip);
	if (!Drawing::BlitClip(to, toArea, from, fromArea)) { // 0x7BBE20
		return false;
	}
	Platform::DDRect destRect = ToDDRect(to, toArea);
	Platform::DDRect sourceRect = ToDDRect(from, fromArea);
	auto * const other = static_cast<DSurface *>(source);
	return VideoSurfacePtr->Blt(&destRect, other->VideoSurfacePtr, &sourceRect, Platform::DDBLT_WAIT, nullptr) // +0x14
		== Platform::DD_OK;
}

// gamemd 0x4BB5F0 DSurface::FillRect(RectangleStruct const &, unsigned)
bool DSurface::FillRect(RectangleStruct const & rect, unsigned color)
{
	RectangleStruct whole;
	return DSurface::FillRectEx(*GetRect(&whole), rect, color); // slot 30; a direct call of 0x4BB620
}

// gamemd 0x4BB620 DSurface::FillRectEx(RectangleStruct const &, RectangleStruct const &, unsigned)
bool DSurface::FillRectEx(RectangleStruct const & clip, RectangleStruct const & rect, unsigned color)
{
	if (VideoSurfacePtr == nullptr || rect.Width <= 0 || rect.Height <= 0) {
		return false;
	}
	if (!AllowSoftwareBlitFills || IsLocked() // slot 27
		|| VideoSurfacePtr->GetBltStatus(Platform::DDGBS_CANBLT) != Platform::DD_OK) { // +0x34
		return XSurface::FillRectEx(clip, rect, color); // 0x7BB050
	}
	if (!RestoreIfLost()) { // inlined in the original
		return false;
	}
	RectangleStruct whole;
	RectangleStruct area;
	Drawing::Intersect(&area, clip, *GetRect(&whole), nullptr, nullptr); // slot 30; 0x421B60
	RectangleStruct const moved{clip.X + rect.X, clip.Y + rect.Y, rect.Width, rect.Height};
	RectangleStruct fill;
	Drawing::Intersect(&fill, moved, area, nullptr, nullptr);
	if (fill.Width <= 0 || fill.Height <= 0) {
		return false;
	}
	Platform::DDRect target{fill.X, fill.Y, fill.X + fill.Width, fill.Y + fill.Height};
	Platform::DDBltFX fx;
	fx.Size = 100;
	fx.FillColor = color;
	return VideoSurfacePtr->Blt(&target, nullptr, nullptr, Platform::DDBLT_WAIT | Platform::DDBLT_COLORFILL, &fx) // +0x14
		== Platform::DD_OK;
}

// gamemd 0x4BB830 DSurface::FillRectTrans(RectangleStruct *, ColorStruct *, int)
// (from the disassembly; the pseudocode loses the pixel loop)
bool DSurface::FillRectTrans(RectangleStruct const * clip, ColorStruct const * color, int opacity)
{
	if (GetBytesPerPixel() < 2) { // slot 28
		return false;
	}
	if (clip->Width <= 0 || clip->Height <= 0) {
		return false;
	}
	RectangleStruct whole;
	RectangleStruct area;
	Drawing::Intersect(&area, *GetRect(&whole), *clip, nullptr, nullptr); // slot 30; 0x421B60
	if (area.Width <= 0 || area.Height <= 0) {
		return false;
	}
	// The component masks of the display's packing (the right shift on a
	// 16-bit register, the left one on 32 bits).
	unsigned const redMask = (0xFFu >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31);
	unsigned const greenMask = (0xFFu >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31);
	unsigned const blueMask = (0xFFu >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31);
	Point2D const corner = area.TopLeft(); // 0x437F30
	char * const pixels = static_cast<char *>(Lock(corner.X, corner.Y)); // slot 23
	if (pixels == nullptr) {
		return false;
	}
	// The opacity is compared unsigned: a negative one counts as 100.
	unsigned const percent = static_cast<unsigned>(opacity) > 100 ? 100u : static_cast<unsigned>(opacity);
	unsigned const alpha = percent * 255 / 100;
	unsigned const rest = (255 - alpha) & 0xFFFF;
	unsigned const packed = (((static_cast<unsigned>(color->B) >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31))
		| ((static_cast<unsigned>(color->G) >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31))
		| ((static_cast<unsigned>(color->R) >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31)))
		& 0xFFFF;
	unsigned const red16 = redMask & 0xFFFF;
	unsigned const green16 = greenMask & 0xFFFF;
	unsigned const blue16 = blueMask & 0xFFFF;
	unsigned const redShare = (packed & red16) * alpha;
	unsigned const greenShare = (packed & green16) * alpha;
	unsigned const blueShare = (packed & blue16) * alpha;
	for (int y = 0; y < area.Height; ++y) {
		int const rowWords = GetPitch() / 2; // slot 29, asked every row
		char * at = pixels + static_cast<std::ptrdiff_t>(rowWords) * y * 2;
		for (int x = 0; x < area.Width; ++x) {
			unsigned short word;
			std::memcpy(&word, at, 2);
			unsigned const pixel = word;
			unsigned const red = (((pixel & red16) * rest + redShare) >> 8) & redMask;
			unsigned const green = (((pixel & green16) * rest + greenShare) >> 8) & greenMask;
			unsigned const blue = ((pixel & blue16) * rest + blueShare) >> 8; // not masked
			unsigned short const result = static_cast<unsigned short>(red | green | blue);
			std::memcpy(at, &result, 2);
			at += 2;
		}
	}
	Unlock(); // slot 24
	return true;
}

// gamemd 0x4BBC30 Drawing::GetRedShiftLeft() (?)
int Drawing::GetRedShiftLeft()
{
	return Drawing::RedShiftLeft;
}

// gamemd 0x4BBC40 Drawing::GetRedShiftRight() (?)
int Drawing::GetRedShiftRight()
{
	return Drawing::RedShiftRight;
}

// gamemd 0x4BBC50 Drawing::GetGreenShiftLeft() (?)
int Drawing::GetGreenShiftLeft()
{
	return Drawing::GreenShiftLeft;
}

// gamemd 0x4BBC60 Drawing::GetGreenShiftRight() (?)
int Drawing::GetGreenShiftRight()
{
	return Drawing::GreenShiftRight;
}

// gamemd 0x4BBC70 Drawing::GetBlueShiftLeft() (?)
int Drawing::GetBlueShiftLeft()
{
	return Drawing::BlueShiftLeft;
}

// gamemd 0x4BBC80 Drawing::GetBlueShiftRight() (?)
int Drawing::GetBlueShiftRight()
{
	return Drawing::BlueShiftRight;
}

// gamemd 0x7BB350 XSurface::DrawEllipse(int, int, int, int, RectangleStruct, unsigned)
// (from the disassembly; the pseudocode loses the loop state)
bool XSurface::DrawEllipse(int xOffset, int yOffset, int radiusX, int radiusY, RectangleStruct clip, unsigned color)
{
	// 32-bit sums and products as the original's registers keep them.
	auto const add = [](int a, int b) { return static_cast<int>(static_cast<unsigned>(a) + static_cast<unsigned>(b)); };
	auto const mul = [](int a, int b) { return static_cast<int>(static_cast<unsigned>(a) * static_cast<unsigned>(b)); };
	int const rowWords = GetPitch() >> 1; // slot 29
	auto const inside = [&](int x, int y) {
		return x >= clip.X && x < clip.X + clip.Width && y >= clip.Y && y < clip.Y + clip.Height;
	};
	auto const setPixel = [&](int x, int y) {
		if (inside(x, y)) {
			Point2D point{x, y};
			SetPixel(&point, color); // slot 9
		}
	};
	setPixel(xOffset, add(yOffset, radiusY));
	setPixel(xOffset, yOffset - radiusY);

	int const ry2 = mul(radiusY, radiusY);
	int const rx2 = mul(radiusX, radiusX);
	auto * const base = static_cast<char *>(Lock(0, 0)); // slot 23; unchecked in the original
	long long const limit = static_cast<long long>(rowWords) * 2 * Height;
	auto const put = [&](int x, int y) {
		if (!inside(x, y)) {
			return;
		}
		long long const offset = (static_cast<long long>(y) * rowWords + x) * 2;
		if constexpr (Fixes::Enabled) {
			// FIX EllipseNullLock: the executable writes the words through
			// a null pointer from Lock (a fault); this writes none then.
			if (base == nullptr) {
				return;
			}
			// FIX EllipseSurfaceBound: the executable writes a point the
			// clip lets through even outside the surface's memory; this
			// leaves such a point alone.
			if (offset < 0 || offset + 2 > limit) {
				return;
			}
		}
		// The word's address as the executable forms it (from a null
		// pointer too).
		auto * const at = reinterpret_cast<char *>(
			reinterpret_cast<std::uintptr_t>(base) + static_cast<std::uintptr_t>(offset));
		auto const word = static_cast<unsigned short>(color);
		std::memcpy(at, &word, 2);
	};

	// The region near the top and bottom: x steps every time.
	int y = radiusY;
	int stepX = 0;                      // 2 ry^2 x
	int stepY = mul(mul(rx2, radiusY), 2); // 2 rx^2 y
	int decision = rx2 / 4 - mul(rx2, radiusY);
	int right = xOffset;
	int left = xOffset;
	for (;;) {
		decision = add(decision, add(stepX, ry2));
		if (decision >= 0) {
			stepY = add(stepY, mul(rx2, -2));
			decision = decision - stepY;
			--y;
		}
		stepX = add(stepX, mul(ry2, 2));
		++right;
		--left;
		if (stepX >= stepY) {
			break;
		}
		put(right, yOffset + y);
		put(left, yOffset - y);
		put(right, yOffset - y);
		put(left, yOffset + y);
	}

	// The region near the sides: y steps every time.
	right = xOffset + radiusX;
	left = xOffset - radiusX;
	setPixel(right, yOffset);
	setPixel(left, yOffset);
	y = 0;
	stepY = 0;                          // 2 rx^2 y
	stepX = mul(mul(ry2, radiusX), 2);  // 2 ry^2 x
	decision = ry2 / 4 - mul(ry2, radiusX);
	for (;;) {
		decision = add(decision, add(stepY, rx2));
		if (decision >= 0) {
			stepX = add(stepX, mul(ry2, -2));
			decision = decision - stepX;
			--right;
			++left;
		}
		stepY = add(stepY, mul(rx2, 2));
		++y;
		if (stepY > stepX) {
			break;
		}
		put(right, yOffset + y);
		put(left, yOffset - y);
		put(right, yOffset - y);
		put(left, yOffset + y);
	}
	return Unlock(); // slot 24
}

bool Surface::PatternLong[16] = {true, true, true, true, true, false, false, false,
	true, true, true, true, true, false, false, false}; // 0x843128
