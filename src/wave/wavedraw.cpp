#include "wave/waveclass.h"

#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "library/beta2.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "wave/wavepolygon.h"

#include <algorithm>
#include <cstdint>
#include <new>

namespace {

// The shader a ripple drawer calls for each pixel it touches.
using Shader = void (WaveClass::*)(int x, int y, int row, unsigned short * pixel);

// cltd / xor / sub.
int Abs(int value)
{
	return value < 0 ? static_cast<int>(0u - static_cast<unsigned>(value)) : value;
}

// Whether the words from `start` on, `count` of them, end before the depth
// buffer's tail: lea (start, count, 2) against BufferTail, an unsigned
// compare of addresses (the sum wraps).
bool BeforeTail(unsigned short const * start, int count)
{
	std::uintptr_t const end = reinterpret_cast<std::uintptr_t>(start)
		+ static_cast<std::uintptr_t>(static_cast<std::intptr_t>(count)) * 2u;
	return end < reinterpret_cast<std::uintptr_t>(ZBuffer::Instance->BufferTail); // +0x1C
}

unsigned short * DepthRow(int y)
{
	return static_cast<unsigned short *>(ZBuffer::Instance->GetBuffer(0, y)); // 0x7BD130
}

unsigned short DepthAt(int x, int y)
{
	return *static_cast<unsigned short *>(ZBuffer::Instance->GetBuffer(x, y));
}

// ConvexPolygonSpans over the wave's own fields: the original hands it
// PointData_Counter (+0x148) and PointData2_X (+0x1A0) as the two lists,
// whose fields lie in the same order; here they are copied in and the
// rows copied back.
void FindRows(WaveClass & wave)
{
	PolygonPointList const polygon{wave.PointData_Counter, wave.PointData_Pointer};
	PolygonSpanList rows{wave.PointData2_X, wave.PointData2_Y, wave.PointData2_Pointer};
	ConvexPolygonSpans(&polygon, &rows); // 0x63F080
	wave.PointData2_X = rows.Length;
	wave.PointData2_Y = rows.YStart;
	wave.PointData2_Pointer = rows.Spans;
}

// The rows are given back (operator delete, 0x7C8B3D) after every draw.
void FreeRows(WaveClass & wave)
{
	if (wave.PointData2_Pointer != nullptr) { // +0x1A8
		::operator delete(wave.PointData2_Pointer);
		wave.PointData2_Pointer = nullptr;
	}
}

// One component of a 16-bit pixel as 8 bits: a 16-bit shift right by the
// component's left shift, then an 8-bit shift left by its right shift.
// x86 shifts mask their count to five bits.
int Unpack8(unsigned short pixel, int shiftLeft, int shiftRight)
{
	unsigned const word = static_cast<unsigned>(pixel) >> (shiftLeft & 31);
	return static_cast<int>(static_cast<unsigned char>((word & 0xFFFFu) << (shiftRight & 31)));
}

// A component back into place: sar by its right shift, shl by its left.
int Pack8(int value, int shiftLeft, int shiftRight)
{
	return static_cast<int>(static_cast<unsigned>(value >> (shiftRight & 31)) << (shiftLeft & 31));
}

int Cut255(int value)
{
	return value > 0xFF ? 0xFF : value;
}

// A pixel of a laser's beam, inline in the drawer: red raised by
// (laser << 6) >> 8 and blue by (laser * 96) >> 8 (arithmetic shifts),
// each cut to 255, green kept.
void ShadeLaserPixel(unsigned short * pixel, int laser)
{
	unsigned short const source = *pixel;
	int const red = Unpack8(source, Drawing::RedShiftLeft, Drawing::RedShiftRight);       // 0x8A0DD0, 0x8A0DD4
	int const green = Unpack8(source, Drawing::GreenShiftLeft, Drawing::GreenShiftRight); // 0x8A0DE0, 0x8A0DE4
	int const blue = Unpack8(source, Drawing::BlueShiftLeft, Drawing::BlueShiftRight);    // 0x8A0DD8, 0x8A0DDC
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Wave.Color=, Wave.IsHouseColor= (Ares 0.1).
		if (Library::Gamma1::Wave_Tint() != nullptr) {
			int r = red;
			int g = green;
			int b = blue;
			Library::Gamma1::Tint_Laser(laser, r, g, b);
			*pixel = static_cast<unsigned short>(Pack8(r, Drawing::RedShiftLeft, Drawing::RedShiftRight)
				| Pack8(g, Drawing::GreenShiftLeft, Drawing::GreenShiftRight)
				| Pack8(b, Drawing::BlueShiftLeft, Drawing::BlueShiftRight));
			return;
		}
	}
	int const redder = Cut255(((laser << 6) >> 8) + red);
	int const bluer = Cut255(((laser * 3 << 5) >> 8) + blue);
	*pixel = static_cast<unsigned short>(Pack8(redder, Drawing::RedShiftLeft, Drawing::RedShiftRight)
		| Pack8(Cut255(green), Drawing::GreenShiftLeft, Drawing::GreenShiftRight)
		| Pack8(bluer, Drawing::BlueShiftLeft, Drawing::BlueShiftRight));
}

// The ripple drawers' one body: 0x75FA90 and 0x7602E0 are the same code
// instruction for instruction but for the shader they call.
void DrawRipple(WaveClass & wave, Point2D const & location, RectangleStruct const & bounds, Shader shade)
{
	int const adjust = TacticalClass::AdjustForZ(wave.LimboCoords.Z); // 0x6D20E0; +0xBC
	Surface * const surface = DSurface::Temp;                          // 0x887314
	auto * const pixels = static_cast<unsigned short *>(surface->Lock(0, 0)); // slot 23
	if (pixels == nullptr) {
		return;
	}
	// The straight walks keep three pixels inside the bounds; the others
	// two.
	// LIBRARY Delta6 (Phobos 0.6): three too (a pixel reads up to three away).
	int const edge = Library::Points ? Library::Delta6::Ripple_Edge() : 2;
	int const top = bounds.Y + 3;
	int const bottom = bounds.Y - 3 + bounds.Height;
	int const left = bounds.X + 3;
	int const right = bounds.X - 3 + bounds.Width;
	int const dx = location.X - wave.WaveStartMiddle.X; // +0xCC
	int const dy = location.Y - wave.WaveStartMiddle.Y; // +0xD0
	FindRows(wave);
	if (wave.PointData2_Pointer != nullptr) {
		int const first = wave.PointData2_Y + DSurface::ViewBounds.Y + dy; // +0x1A4; 0x886FA4
		int last = wave.PointData2_X - 1 + first;                          // +0x1A0
		if (!(last < bounds.Y + bounds.Height)) {
			last = bounds.Y + bounds.Height;
		}
		wave.SetPixelOffsets(); // 0x75F140
		ZBuffer const & depthBuffer = *ZBuffer::Instance; // 0x887644
		PolygonSpan const * const spans = wave.PointData2_Pointer;
		if (wave.FacingIndex > 1 && wave.FacingIndex < 6) { // +0x1CC
			// Down the rows, each left to right: the neighbour the ripple
			// reads (east to south-west) is drawn after it.
			// The row's depth as a word (+0x24), one less a row.
			auto depth = static_cast<unsigned short>(depthBuffer.Unknown24 - adjust - first - 2);
			unsigned short * depthRow = DepthRow(first - DSurface::ViewBounds.Y);
			int const width = surface->GetWidth(); // slot 31
			int const stride = depthBuffer.Width;  // +0x28
			if (BeforeTail(depthRow, (last - first + 1) * stride + width)) {
				int const pitch = surface->GetPitch() >> 1; // slot 29
				unsigned short * row = pixels + pitch * first;
				PolygonSpan const * span = spans;
				for (int y = first; y <= last; ++y) {
					if (y >= top && y <= bottom) {
						int const to = std::min(span->XEnd + dx, right);
						int const from = std::max(span->XStart + dx, left);
						int const across = Abs(y - dy - wave.WaveStartMiddle.Y);
						for (int x = from; x <= to; ++x) {
							if (depthRow[x] > depth) {
								(wave.*shade)(x, dx, across, row + x);
							}
						}
					}
					row += pitch;
					depthRow += stride;
					--depth;
					++span;
				}
			} else {
				// Two pixels inside the bounds (Delta 6: three), each depth
				// word asked for.
				for (int y = first; y <= last; ++y) {
					if (y >= bounds.Y + edge && y <= bounds.Y - edge + bounds.Height) {
						PolygonSpan const & span = spans[y - first];
						int const to = std::min(span.XEnd + dx, bounds.X - edge + bounds.Width);
						int const from = std::max(span.XStart + dx, bounds.X + edge);
						int const pitch = surface->GetPitch() >> 1;
						unsigned short * pixel = pixels + (pitch * y + from);
						int const depthY = y - DSurface::ViewBounds.Y;
						int const across = Abs(y - dy - wave.WaveStartMiddle.Y);
						for (int x = from; x <= to; ++x, ++pixel) {
							if (DepthAt(x, depthY) > depth) {
								(wave.*shade)(x, dx, across, pixel);
							}
						}
					}
					--depth;
				}
			}
		} else {
			// Up the rows, each right to left: the neighbour the ripple
			// reads (north-west to north-east) is drawn after it.
			unsigned short const * const firstRow = DepthRow(first - DSurface::ViewBounds.Y);
			int const width = surface->GetWidth();
			int const stride = depthBuffer.Width;
			int const rows = last - first;
			if (BeforeTail(firstRow, (rows + 1) * stride + width)) {
				int const pitch = surface->GetPitch() >> 1;
				unsigned short * row = pixels + pitch * last;
				PolygonSpan const * span = spans + rows;
				auto depth = static_cast<unsigned short>(depthBuffer.Unknown24 - last - adjust - 2);
				unsigned short * depthRow = DepthRow(last - DSurface::ViewBounds.Y);
				for (int y = last; y >= first; --y) {
					if (y >= top && y <= bottom) {
						int const to = std::min(span->XEnd + dx, right);
						int const from = std::max(span->XStart + dx, left);
						int const across = Abs(y - dy - wave.WaveStartMiddle.Y);
						for (int x = to; x >= from; --x) {
							if (depthRow[x] > depth) {
								(wave.*shade)(x, dx, across, row + x);
							}
						}
					}
					depthRow -= stride;
					--span;
					row -= pitch;
					++depth;
				}
			} else {
				auto depth = static_cast<unsigned short>(depthBuffer.Unknown24 - last - adjust - 2);
				for (int y = last; y >= first; --y) {
					if (y >= bounds.Y + edge && y <= bounds.Y - edge + bounds.Height) {
						PolygonSpan const & span = spans[y - first];
						int const to = std::min(span.XEnd + dx, bounds.X - edge + bounds.Width);
						int const from = std::max(span.XStart + dx, bounds.X + edge);
						int const pitch = surface->GetPitch() >> 1;
						unsigned short * pixel = pixels + (pitch * y + to);
						int const depthY = y - DSurface::ViewBounds.Y;
						int const across = Abs(y - dy - wave.WaveStartMiddle.Y);
						for (int x = to; x >= from; --x, --pixel) {
							if (DepthAt(x, depthY) > depth) {
								(wave.*shade)(x, dx, across, pixel);
							}
						}
					}
					++depth;
				}
			}
		}
	}
	surface->Unlock(); // slot 24
	FreeRows(wave);
}

} // namespace

// gamemd 0x75F9F0 WaveClass::DrawIt(Point2D const *, RectangleStruct const *) const
void WaveClass::DrawIt(Point2D const * location, RectangleStruct const * bounds) const
{
	if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0 // 0xA8B230
		&& MapClass::Instance.IsLocationFogged(LimboCoords) // 0x5865E0; +0xB4
		&& MapClass::Instance.IsLocationFogged(Pos0)) {     // +0xC0
		return;
	}
	WaveClass * const wave = const_cast<WaveClass *>(this);
	switch (Type) { // +0xB0
	case WaveType::Sonic:
		wave->DrawSonic(location, bounds); // 0x75FA90
		return;
	case WaveType::BigLaser:
	case WaveType::Laser:
		wave->DrawLaser(location, bounds); // 0x7609E0
		break;
	case WaveType::Magnetron:
		wave->DrawMagnetron(location, bounds); // 0x7602E0
		return;
	}
}

// gamemd 0x75FA90 WaveClass::DrawSonic(Point2D const *, RectangleStruct const *) (?)
void WaveClass::DrawSonic(Point2D const * location, RectangleStruct const * bounds)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Wave.Color=, Wave.IsHouseColor= (Ares 0.1): the
		// tint the pixels take (ShadeSonicPixel).
		Library::Gamma1::Drawing_Wave(this);
		// LIBRARY Beta2 custom beams (NPatch SE): a beam's ripple in its
		// own colours.
		int const beam = Library::Beta2::Beam_Value(this);
		if (beam != -1) {
			Library::Beta2::Drawing_Beam(beam);
			DrawRipple(*this, *location, *bounds, &WaveClass::ShadeBeamPixel);
			return;
		}
	}
	DrawRipple(*this, *location, *bounds, &WaveClass::ShadeSonicPixel); // 0x75EDF0
}

// gamemd 0x7602E0 WaveClass::DrawMagnetron(Point2D const *, RectangleStruct const *) (?)
void WaveClass::DrawMagnetron(Point2D const * location, RectangleStruct const * bounds)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Wave.Color=, Wave.IsHouseColor= (Ares 0.1).
		Library::Gamma1::Drawing_Wave(this);
	}
	DrawRipple(*this, *location, *bounds, &WaveClass::ShadeMagneticPixel); // 0x760190
}

// gamemd 0x7609E0 WaveClass::DrawLaser(Point2D const *, RectangleStruct const *) (?)
void WaveClass::DrawLaser(Point2D const * location, RectangleStruct const * bounds)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Wave.Color=, Wave.IsHouseColor= (Ares 0.1).
		Library::Gamma1::Drawing_Wave(this);
	}
	// LIBRARY Gamma7 (Ares 0.B): at every detail level.
	if (GameOptionsClass::Instance.DetailLevel != 2 // 0xA8EB78
		&& (Library::Points ? !Library::Gamma7::Laser_Every_Detail() : true)) {
		return;
	}
	int const adjust = TacticalClass::AdjustForZ(LimboCoords.Z); // 0x6D20E0; +0xBC
	Surface * const surface = DSurface::Temp;                     // 0x887314
	auto * const pixels = static_cast<unsigned short *>(surface->Lock(0, 0)); // slot 23
	if (pixels == nullptr) {
		return;
	}
	// The straight walk keeps to the bounds with their far edges.
	int const top = bounds->Y;
	int const bottom = bounds->Y + bounds->Height;
	int const left = bounds->X;
	int const right = bounds->X + bounds->Width;
	int const down = location->Y - WaveStartMiddle.Y + DSurface::ViewBounds.Y; // +0xD0; 0x886FA4
	int const dx = location->X - WaveStartMiddle.X;                            // +0xCC
	FindRows(*this);
	if (PointData2_Pointer != nullptr) {
		int const first = PointData2_Y + down;
		int last = PointData2_X - 1 + first;
		if (!(last < bottom)) {
			last = bottom;
		}
		ZBuffer const & depthBuffer = *ZBuffer::Instance; // 0x887644
		PolygonSpan const * const spans = PointData2_Pointer;
		auto depth = static_cast<unsigned short>(depthBuffer.Unknown24 - adjust - first - 2); // +0x24
		unsigned short * depthRow = DepthRow(first - DSurface::ViewBounds.Y);
		int const width = surface->GetWidth(); // slot 31
		int const stride = depthBuffer.Width;  // +0x28
		if (BeforeTail(depthRow, (last - first + 1) * stride + width)) {
			int const pitch = surface->GetPitch() >> 1; // slot 29
			unsigned short * row = pixels + pitch * first;
			PolygonSpan const * span = spans;
			for (int y = first; y <= last; ++y) {
				if (y >= top && y <= bottom) {
					int const to = std::min(span->XEnd + dx, right);
					int const from = std::max(span->XStart + dx, left);
					for (int x = from; x <= to; ++x) {
						if (depthRow[x] > depth) {
							ShadeLaserPixel(row + x, LaserEC); // +0x1D0
						}
					}
				}
				--depth;
				row += pitch;
				depthRow += stride;
				++span;
			}
		} else {
			// Two pixels inside the bounds, each depth word asked for.
			for (int y = first; y <= last; ++y) {
				if (y >= bounds->Y + 2 && y <= bounds->Y - 2 + bounds->Height) {
					PolygonSpan const & span = spans[y - first];
					int const to = std::min(span.XEnd + dx, bounds->X - 2 + bounds->Width);
					int const from = std::max(span.XStart + dx, bounds->X + 2);
					int const pitch = surface->GetPitch() >> 1;
					unsigned short * pixel = pixels + (pitch * y + from);
					int const depthY = y - DSurface::ViewBounds.Y;
					for (int x = from; x <= to; ++x, ++pixel) {
						if (DepthAt(x, depthY) > depth) {
							ShadeLaserPixel(pixel, LaserEC);
						}
					}
				}
				--depth;
			}
		}
	}
	surface->Unlock(); // slot 24
	FreeRows(*this);
}
