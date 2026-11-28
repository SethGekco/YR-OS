#include "graphics/surface.h"

#include "color/colorstruct.h"
#include "core/basicstructures.h"
#include "drawing/clip.h"
#include "drawing/drawing.h"
#include "graphics/abuffer.h"
#include "graphics/zbuffer.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"

#include <cmath>
#include <cstdint>
#include <utility>

namespace {

// A 32-bit product as imul leaves it (wrapping).
int Multiply(int a, int b)
{
	return static_cast<int>(static_cast<unsigned>(a) * static_cast<unsigned>(b));
}

// cdq; xor; sub: the absolute value, 0x80000000 left as it is.
int Absolute(int value)
{
	return value < 0 ? static_cast<int>(0u - static_cast<unsigned>(value)) : value;
}

// A ring word moved by `bytes` (an address sum, as in the original).
unsigned short * Advance(unsigned short * word, int bytes)
{
	return reinterpret_cast<unsigned short *>(
		reinterpret_cast<std::uintptr_t>(word) + static_cast<std::uintptr_t>(static_cast<std::intptr_t>(bytes)));
}

// The next word to the right: back by the ring's size once it reaches the
// tail (cmp [buffer+0x1C]; sub [buffer+0x20]).
template <class Buffer>
unsigned short * StepRight(unsigned short * word, Buffer const * buffer)
{
	return buffer->AdjustPointer(Advance(word, 2));
}

// The word a row on (`rowWords` signed): a step forward is wrapped at the
// tail, any other one (0 included) forward by the ring's size when it fell
// below the head (cmp [buffer+0x18]; add [buffer+0x20]).
template <class Buffer>
unsigned short * StepRow(unsigned short * word, int rowWords, Buffer const * buffer)
{
	word = Advance(word, rowWords * 2);
	if (rowWords > 0) {
		return buffer->AdjustPointer(word);
	}
	if (reinterpret_cast<std::uintptr_t>(word) < reinterpret_cast<std::uintptr_t>(buffer->BufferHead)) {
		word = Advance(word, buffer->BufferSize);
	}
	return word;
}

// The span's share of the whole line times the depth difference, through
// the x87 (fild; fidiv; fild; fmulp; _ftol), without its sign.
int DepthShift(Point2D const & part, Point2D const & whole, int fromZ, int toZ)
{
	int const wholeLength = Magnitude(whole); // 0x4C1B50
	int const partLength = Magnitude(part);
	double const share = FPU::Chop_Divide(static_cast<double>(partLength), static_cast<double>(wholeLength));
	return Absolute(FPU::Ftol(FPU::Chop_Multiply(share, static_cast<double>(fromZ - toZ)))); // 0x7C5F00
}

// One pixel of the line: each component of `pixel` unpacked (shifted right
// by its left shift, then left by its right shift, kept to a byte), faded
// by `rest` / 256, the line's own share added, scaled by `alpha` / 128 and
// packed back. Nothing is masked: a component past its bits runs into the
// next one, and only the low word is kept.
unsigned short Blend(unsigned short pixel, int alpha, int red, int green, int blue, int rest)
{
	int const oldRed = static_cast<unsigned char>((pixel >> Drawing::RedShiftLeft) << Drawing::RedShiftRight);
	int const oldGreen = static_cast<unsigned char>((pixel >> Drawing::GreenShiftLeft) << Drawing::GreenShiftRight);
	int const oldBlue = static_cast<unsigned char>((pixel >> Drawing::BlueShiftLeft) << Drawing::BlueShiftRight);
	int const newRed = Multiply((Multiply(oldRed, rest) >> 8) + red, alpha) >> 7;
	int const newGreen = Multiply((Multiply(oldGreen, rest) >> 8) + green, alpha) >> 7;
	int const newBlue = Multiply((Multiply(oldBlue, rest) >> 8) + blue, alpha) >> 7;
	int const packed = ((newGreen >> Drawing::GreenShiftRight) << Drawing::GreenShiftLeft)
		| ((newBlue >> Drawing::BlueShiftRight) << Drawing::BlueShiftLeft)
		| ((newRed >> Drawing::RedShiftRight) << Drawing::RedShiftLeft);
	return static_cast<unsigned short>(packed);
}

} // namespace

// gamemd 0x4BEAC0 DSurface::DrawBlendedLine_AZ(RectangleStruct *, Point2D *, Point2D *, ColorStruct *, int, int, int) (?)
bool DSurface::DrawBlendedLine_AZ(Surface * surface, RectangleStruct const * clip, Point2D const * start,
	Point2D const * end, ColorStruct const * color, int intensity, int startZ, int endZ)
{
	if (intensity < 8) {
		return false;
	}
	// The surface is not checked: a null one is called through (a fault).
	if constexpr (Fixes::Enabled) {
		// FIX BlendedLineNoSurface: the executable calls GetRect through a
		// null surface (a fault); this draws nothing then.
		if (surface == nullptr) {
			return false;
		}
	}
	RectangleStruct whole;
	RectangleStruct area;
	Drawing::Intersect(&area, *clip, *surface->GetRect(&whole), nullptr, nullptr); // slot 30; 0x421B60
	if (area.Width == 0 && area.Height == 0) {
		return false;
	}
	Point2D from{start->X + area.X, start->Y + area.Y};
	Point2D to{end->X + area.X, end->Y + area.Y};
	int fromZ = startZ;
	int toZ = endZ;
	if (from.X > to.X) {
		std::swap(from, to);
		std::swap(fromZ, toZ);
	}
	Point2D const wholeFrom = from;
	Point2D const wholeTo = to;
	if (!Line_In_Bounds(&from, &to, &area)) { // 0x7BC2B0
		return false;
	}

	// An end the clipping moved: its depth from the other end's, by the
	// share of the line between them.
	int clippedFromZ = fromZ;
	int clippedToZ = toZ;
	Point2D const span{wholeFrom.X - wholeTo.X, wholeFrom.Y - wholeTo.Y};
	if (!(to == wholeTo)) {
		int const shift = DepthShift(Point2D{wholeFrom.X - to.X, wholeFrom.Y - to.Y}, span, fromZ, toZ);
		clippedToZ = fromZ >= toZ ? fromZ - shift : fromZ + shift;
	}
	if (!(from == wholeFrom)) {
		int const shift = DepthShift(Point2D{from.X - wholeTo.X, from.Y - wholeTo.Y}, span, fromZ, toZ);
		clippedFromZ = toZ <= fromZ ? toZ + shift : toZ - shift;
	}

	surface->GetBytesPerPixel(); // slot 28; the answer is not used
	std::uintptr_t row = reinterpret_cast<std::uintptr_t>(surface->Lock(from.X, from.Y)); // slot 23
	ZBuffer * const zbuffer = ZBuffer::Instance; // 0x887644
	if (zbuffer == nullptr) {
		return false; // quirk kept: the surface stays locked
	}
	unsigned short * depth =
		static_cast<unsigned short *>(zbuffer->GetBuffer(from.X, from.Y - zbuffer->Bounds.Y)); // 0x7BD130
	ABuffer * const abuffer = ABuffer::Instance; // 0x87E8A4, unchecked
	if constexpr (Fixes::Enabled) {
		// FIX BlendedLineNoABuffer: the executable reads the ABuffer's
		// bounds through a null ABuffer::Instance (a fault); this answers
		// false, the surface left locked as without a ZBuffer.
		if (abuffer == nullptr) {
			return false;
		}
	}
	unsigned short * alpha =
		static_cast<unsigned short *>(abuffer->GetBuffer(from.X, from.Y - abuffer->Bounds.Y)); // 0x4114B0
	// The left end's depth: ZBuffer's +0x24 and Bounds.Y added as words,
	// then the rest in 32 bits of which only the low word is compared.
	unsigned z = static_cast<unsigned short>(zbuffer->Unknown24 + zbuffer->Bounds.Y);
	z = z - static_cast<unsigned>(from.Y) - static_cast<unsigned>(area.Y) + static_cast<unsigned>(clippedFromZ);
	int rowWords = zbuffer->Width; // +0x28, for both buffers
	if (row == 0) {
		return false;
	}

	int const rest = 0x100 - intensity;
	int const red = Multiply(color->R, intensity) >> 8;
	int const green = Multiply(color->G, intensity) >> 8;
	int const blue = Multiply(color->B, intensity) >> 8;
	int const dx = to.X - from.X; // never negative after the swap
	int const dy = to.Y - from.Y;
	int const dz = clippedToZ - clippedFromZ;
	int pitch = surface->GetPitch(); // slot 29
	unsigned rowZ = 0xFFFFFFFFu; // a row down is one nearer
	if (dy < 0) {
		pitch = -pitch;
		rowWords = -rowWords;
		rowZ = 1;
	}
	unsigned const zStep = dz < 0 ? 0xFFFFFFFFu : 1u;
	int const ady = Absolute(dy);
	int const adz = Absolute(dz);
	int const dx2 = dx * 2;
	int const dy2 = ady * 2;
	int const dz2 = adz * 2;

	// A point: drawn when nearer than the depth word and the alpha word is
	// not 0. Always 16 bits a pixel.
	auto plot = [&](std::uintptr_t pixel) {
		if (static_cast<unsigned short>(z) < *depth) {
			int const weight = *alpha;
			if (weight != 0) {
				unsigned short * const word = reinterpret_cast<unsigned short *>(pixel);
				*word = Blend(*word, weight, red, green, blue, rest);
			}
		}
	};

	if (adz > dx && adz > ady) {
		// Depth the longest: one point per depth step.
		int errorY = dy2 - adz;
		int errorX = dx2 - adz;
		std::uintptr_t offset = 0;
		for (int count = adz; count > 0; --count) {
			plot(row + offset);
			unsigned next = z;
			if (errorY > 0) {
				row += static_cast<std::uintptr_t>(static_cast<std::intptr_t>(pitch));
				errorY -= dz2;
				depth = StepRow(depth, rowWords, zbuffer);
				alpha = StepRow(alpha, rowWords, abuffer);
				next = z + rowZ;
			}
			if (errorX > 0) {
				depth = StepRight(depth, zbuffer);
				offset += 2;
				alpha = StepRight(alpha, abuffer);
				errorX -= dz2;
			}
			z = next + zStep;
			errorX += dx2;
			errorY += dy2;
		}
	} else if (dx > ady) {
		// x the longest.
		int errorY = dy2 - dx;
		int errorZ = dz2 - dx;
		for (int i = 0; i < dx; ++i) {
			plot(row + static_cast<std::uintptr_t>(i) * 2);
			if (errorY > 0) {
				row += static_cast<std::uintptr_t>(static_cast<std::intptr_t>(pitch));
				errorY -= dx2;
				depth = StepRow(depth, rowWords, zbuffer);
				z += rowZ;
				alpha = StepRow(alpha, rowWords, abuffer);
			}
			if (errorZ > 0) {
				z += zStep;
				errorZ -= dx2;
			}
			errorY += dy2;
			errorZ += dz2;
			depth = StepRight(depth, zbuffer);
			alpha = StepRight(alpha, abuffer);
		}
	} else {
		// y the longest (and a point line, which draws nothing).
		int errorX = dx2 - ady;
		int errorZ = dz2 - ady;
		std::uintptr_t offset = 0;
		for (int count = ady; count > 0; --count) {
			plot(row + offset);
			if (errorX > 0) {
				depth = StepRight(depth, zbuffer);
				offset += 2;
				alpha = StepRight(alpha, abuffer);
				errorX -= dy2;
			}
			if (errorZ > 0) {
				z += zStep;
				errorZ -= dy2;
			}
			errorX += dx2;
			errorZ += dz2;
			row += static_cast<std::uintptr_t>(static_cast<std::intptr_t>(pitch));
			depth = StepRow(depth, rowWords, zbuffer);
			alpha = StepRow(alpha, rowWords, abuffer);
			z += rowZ;
		}
	}
	surface->Unlock(); // slot 24
	return true;
}

namespace {

// The next word to the right as the alpha-only lines (0x4C0750, 0x4C0E30)
// step it: wrapped at the tail when the rows run down (`rowWords` above
// 0), otherwise only checked against the head. Quirk kept: on a line that
// runs up a step right past the tail is not wrapped.
unsigned short * StepRightBySign(unsigned short * word, int rowWords, ABuffer const * buffer)
{
	word = Advance(word, 2);
	if (rowWords > 0) {
		return buffer->AdjustPointer(word);
	}
	if (reinterpret_cast<std::uintptr_t>(word) < reinterpret_cast<std::uintptr_t>(buffer->BufferHead)) {
		word = Advance(word, buffer->BufferSize);
	}
	return word;
}

// The walk DrawLine_ (0x4C0E30) and DrawDashedLine_ (0x4C0750) share (each
// has it twice, once per alpha test): from `from`, the left end, whose
// pixel is `pixel` and alpha word `alpha`, to `to`; `visit(pixel, alpha)`
// for each point. A horizontal line visits both ends (x from 0 to dx), a
// vertical one both ends; any other one a Bresenham walk of the longer
// span's count. The x-major walk's step a row down wraps the alpha word
// at the tail only (cmp [buffer+0x1C]), whatever the direction.
template <class Visit>
void WalkAlphaLine(Surface * surface, Point2D const & from, Point2D const & to, std::uintptr_t pixel,
	unsigned short * alpha, int rowWords, ABuffer const * abuffer, Visit && visit)
{
	if (from.Y == to.Y) {
		int const count = to.X - from.X;
		for (int i = 0; i <= count; ++i) {
			visit(pixel + static_cast<std::uintptr_t>(i) * 2, alpha);
			alpha = StepRightBySign(alpha, rowWords, abuffer);
		}
		return;
	}
	if (from.X == to.X) {
		int const pitch = from.Y > to.Y ? -surface->GetPitch() : surface->GetPitch(); // slot 29
		int const length = Absolute(to.Y - from.Y);
		if (length < 0) {
			return; // 0x80000000: nothing (js)
		}
		for (unsigned count = static_cast<unsigned>(length) + 1; count != 0; --count) {
			visit(pixel, alpha);
			alpha = StepRow(alpha, rowWords, abuffer);
			pixel += static_cast<std::uintptr_t>(static_cast<std::intptr_t>(pitch));
		}
		return;
	}
	int const dx = to.X - from.X;
	int const dy = to.Y - from.Y;
	int pitch = surface->GetPitch(); // slot 29
	if (dy < 0) {
		pitch = -pitch;
	}
	int const ady = Absolute(dy);
	int const dx2 = Multiply(dx, 2);
	int const dy2 = Multiply(ady, 2);
	if (dx > ady) {
		int error = dy2 - dx;
		for (int i = 0; i < dx; ++i) {
			visit(pixel + static_cast<std::uintptr_t>(i) * 2, alpha);
			if (error > 0) {
				pixel += static_cast<std::uintptr_t>(static_cast<std::intptr_t>(pitch));
				alpha = abuffer->AdjustPointer(Advance(alpha, Multiply(rowWords, 2)));
				error -= dx2;
			}
			error += dy2;
			alpha = StepRightBySign(alpha, rowWords, abuffer);
		}
		return;
	}
	int error = dx2 - ady;
	std::uintptr_t offset = 0;
	for (int count = ady; count > 0; --count) {
		visit(pixel + offset, alpha);
		if (error > 0) {
			alpha = StepRight(alpha, abuffer);
			offset += 2;
			error -= dy2;
		}
		error += dx2;
		pixel += static_cast<std::uintptr_t>(static_cast<std::intptr_t>(pitch));
		alpha = StepRow(alpha, rowWords, abuffer);
	}
}

// The fixes' bound of the alpha-only lines (DrawDashedLine_, DrawLine_):
// whether a point's word is inside the locked DirectDraw surface's memory
// (Height rows of the description's pitch from the locked pixels). The
// executable writes every point, inside or not.
bool InsideSurface(DSurface const & surface, std::uintptr_t pixel)
{
	auto const base = reinterpret_cast<std::uintptr_t>(surface.Buffer);
	if (base == 0 || surface.VideoSurfaceDescription == nullptr) {
		return false;
	}
	long long const size = static_cast<long long>(surface.VideoSurfaceDescription->Pitch) * surface.Height;
	return pixel >= base && size >= 2 && pixel - base <= static_cast<std::uintptr_t>(size - 2);
}

} // namespace

// gamemd 0x4C0750 DSurface::DrawDashedLine_(Point2D *, Point2D *, int, bool *, int, bool)
// (from the disassembly; the pseudocode loses the stack slots)
int DSurface::DrawDashedLine_(Point2D const * start, Point2D const * end, int color, bool const * pattern, int offset,
	bool unknown)
{
	Point2D from = *start;
	Point2D to = *end;
	int step = 1;
	if (GetBytesPerPixel() != 2) { // slot 28
		return 0;
	}
	if (from.X > to.X) {
		std::swap(from, to);
		int length = Absolute(from.X - to.X);
		int const tall = Absolute(from.Y - to.Y) + 1;
		if (length < tall) {
			length = tall;
		}
		offset = (length + offset) % 16; // srem: a negative sum stays negative
		step = -1;
	}
	ABuffer * const abuffer = ABuffer::Instance; // 0x87E8A4, unchecked
	if constexpr (Fixes::Enabled) {
		// FIX DashedLineNoABuffer: the executable reads the ABuffer's
		// bounds through a null ABuffer::Instance (a fault); this answers
		// the offset, nothing drawn.
		if (abuffer == nullptr) {
			return offset;
		}
	}
	auto * alpha = static_cast<unsigned short *>(abuffer->GetBuffer(from.X, from.Y - abuffer->Bounds.Y)); // 0x4114B0
	int rowWords = abuffer->Width; // +0x28
	if (from.Y > to.Y) {
		rowWords = -rowWords;
	}
	auto const pixel = reinterpret_cast<std::uintptr_t>(Lock(from.X, from.Y)); // slot 23
	if (pixel == 0) {
		return offset; // not unlocked: nothing was locked
	}
	auto const value = static_cast<unsigned short>(color);
	WalkAlphaLine(this, from, to, pixel, alpha, rowWords, abuffer,
		[&](std::uintptr_t at, unsigned short const * word) {
			if (offset < 0) {
				offset += 16;
			}
			if (offset >= 16) {
				offset -= 16;
			}
			bool inside = true;
			if constexpr (Fixes::Enabled) {
				// FIX DashedLineSurfaceBound: the executable writes a point
				// whose word is outside the locked surface's memory; this
				// leaves such a point alone.
				inside = InsideSurface(*this, at);
			}
			if (pattern[offset] && (unknown ? *word == 0 : *word != 0) && inside) {
				*reinterpret_cast<unsigned short *>(at) = value;
			}
			offset += step;
		});
	Unlock(); // slot 24
	return offset;
}

// gamemd 0x4C0E30 DSurface::DrawLine_(Point2D *, Point2D *, int, bool)
// (from the disassembly; the pseudocode loses the stack slots)
bool DSurface::DrawLine_(Point2D const * start, Point2D const * end, int color, bool unknown)
{
	if (GetBytesPerPixel() != 2) { // slot 28
		return false;
	}
	RectangleStruct whole;
	RectangleStruct const area = *GetRect(&whole); // slot 30
	Point2D from{start->X + area.X, start->Y + area.Y};
	Point2D to{end->X + area.X, end->Y + area.Y};
	if (!Line_In_Bounds(&from, &to, &area)) { // 0x7BC2B0
		return false;
	}
	if (from.X > to.X) {
		std::swap(from, to);
	}
	ABuffer * const abuffer = ABuffer::Instance; // 0x87E8A4, unchecked
	if constexpr (Fixes::Enabled) {
		// FIX AlphaLineNoABuffer: the executable reads the ABuffer's bounds
		// through a null ABuffer::Instance (a fault); this answers false.
		if (abuffer == nullptr) {
			return false;
		}
	}
	auto * alpha = static_cast<unsigned short *>(abuffer->GetBuffer(from.X, from.Y - abuffer->Bounds.Y)); // 0x4114B0
	int rowWords = abuffer->Width; // +0x28
	if (from.Y > to.Y) {
		rowWords = -rowWords;
	}
	auto const pixel = reinterpret_cast<std::uintptr_t>(Lock(from.X, from.Y)); // slot 23
	if (pixel == 0) {
		return false;
	}
	auto const value = static_cast<unsigned short>(color);
	WalkAlphaLine(this, from, to, pixel, alpha, rowWords, abuffer,
		[&](std::uintptr_t at, unsigned short const * word) {
			bool inside = true;
			if constexpr (Fixes::Enabled) {
				// FIX AlphaLineSurfaceBound: the executable writes a point
				// whose word is outside the locked surface's memory; this
				// leaves such a point alone.
				inside = InsideSurface(*this, at);
			}
			if ((unknown ? *word == 0 : *word != 0) && inside) {
				*reinterpret_cast<unsigned short *>(at) = value;
			}
		});
	Unlock(); // slot 24
	return true;
}

namespace {

// The colour step of DrawGradientLine (0x4BF750), after each point: the
// x87 sum of `*step` and `*amount` (kept on the stack for the compares)
// stored to `*amount`; below 0 with a falling step it is 0, above 1 with
// a rising one 1, and either turns the step round.
void AdvanceGradient(float * step, float * amount)
{
	double const sum = FPU::Chop_Add(*step, *amount); // flds; fadds
	*amount = FPU::Chop_To_Float(sum);               // fsts
	if (sum < 0.0 && *step < 0.0f) {
		*amount = 0.0f;
		*step = -*step;
	} else if (sum > 1.0 && *step > 0.0f) {
		*amount = 1.0f;
		*step = -*step;
	}
}

// A colour packed with the Drawing shifts into 16 bits (each byte shifted
// right by its right shift, then left by its left shift; nothing masked).
unsigned short PackColor(ColorStruct const & color)
{
	unsigned const blue = (static_cast<unsigned>(color.B) >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31);
	unsigned const green = (static_cast<unsigned>(color.G) >> (Drawing::GreenShiftRight & 31))
		<< (Drawing::GreenShiftLeft & 31);
	unsigned const red = (static_cast<unsigned>(color.R) >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31);
	return static_cast<unsigned short>(blue | green | red);
}

} // namespace

// gamemd 0x4BF750 DSurface::DrawGradientLine(RectangleStruct *, Point2D *, Point2D *, ColorStruct *, ColorStruct *, float *, float *)
// (from the disassembly; the pseudocode loses the stack slots)
bool DSurface::DrawGradientLine(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
	ColorStruct const * startColor, ColorStruct const * endColor, float * step, float * amount)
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
		std::swap(from, to);
	}
	if (GetBytesPerPixel() != 2) { // slot 28
		return false;
	}
	auto row = reinterpret_cast<std::uintptr_t>(Lock(from.X, from.Y)); // slot 23
	if (row == 0) {
		return false;
	}
	// One point: the blend at the current amount, then the amount moves.
	auto plot = [&](std::uintptr_t pixel) {
		ColorStruct blended;
		BlendColors(&blended, startColor, endColor, *amount); // 0x661020
		*reinterpret_cast<unsigned short *>(pixel) = PackColor(blended);
		AdvanceGradient(step, amount);
	};
	if (from.Y == to.Y) {
		int const count = to.X - from.X;
		for (int i = 0; i <= count; ++i) {
			plot(row + static_cast<std::uintptr_t>(i) * 2);
		}
	} else if (from.X == to.X) {
		int const pitch = from.Y > to.Y ? -GetPitch() : GetPitch(); // slot 29
		int const length = Absolute(to.Y - from.Y);
		if (length >= 0) { // 0x80000000: nothing (js)
			for (unsigned count = static_cast<unsigned>(length) + 1; count != 0; --count) {
				plot(row);
				row += static_cast<std::uintptr_t>(static_cast<std::intptr_t>(pitch));
			}
		}
	} else {
		int const dx = to.X - from.X;
		int const dy = to.Y - from.Y;
		int pitch = GetPitch(); // slot 29
		if (dy < 0) {
			pitch = -pitch;
		}
		int const ady = Absolute(dy);
		int const dx2 = Multiply(dx, 2);
		int const dy2 = Multiply(ady, 2);
		if (dx > ady) {
			int error = dy2 - dx;
			for (int i = 0; i <= dx; ++i) {
				plot(row + static_cast<std::uintptr_t>(i) * 2);
				if (error > 0) {
					row += static_cast<std::uintptr_t>(static_cast<std::intptr_t>(pitch));
					error -= dx2;
				}
				error += dy2;
			}
		} else if (ady >= 0) { // 0x80000000: nothing (jl)
			int error = dx2 - ady;
			std::uintptr_t offset = 0;
			for (unsigned count = static_cast<unsigned>(ady) + 1; count != 0; --count) {
				plot(row + offset);
				if (error > 0) {
					offset += 2;
					error -= dy2;
				}
				error += dx2;
				row += static_cast<std::uintptr_t>(static_cast<std::intptr_t>(pitch));
			}
		}
	}
	Unlock(); // slot 24
	return true;
}

// gamemd 0x4BE9D0 Drawing::AddColorSpill(ColorStruct const *, int, int, int) (?)
unsigned Drawing::AddColorSpill(ColorStruct const * color, int red, int green, int blue)
{
	red += color->R;
	green += color->G;
	blue += color->B;
	int spill = 0;
	int spilling = 0;
	if (red >= 0xFF) {
		spilling = 1;
		spill = red - 0xFF;
	}
	if (green >= 0xFF) {
		++spilling;
		spill += green - 0xFF;
	}
	if (blue >= 0xFF) {
		++spilling;
		spill += blue - 0xFF;
	}
	if (spilling != 0 && spilling < 3) {
		if (spilling == 1) {
			spill >>= 1; // sar
		}
		if (red < 0xFF) {
			red += spill;
		}
		if (green < 0xFF) {
			green += spill;
		}
		if (blue < 0xFF) {
			blue += spill;
		}
	}
	if (blue > 0xFF) {
		blue = 0xFF;
	}
	if (green > 0xFF) {
		green = 0xFF;
	}
	if (red > 0xFF) {
		red = 0xFF;
	}
	unsigned const packedBlue = static_cast<unsigned>(blue >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31);
	unsigned const packedGreen = static_cast<unsigned>(green >> (Drawing::GreenShiftRight & 31))
		<< (Drawing::GreenShiftLeft & 31);
	unsigned const packedRed = static_cast<unsigned>(red >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31);
	return packedBlue | packedGreen | packedRed;
}

namespace {

// A packed pixel's component as the depth lines unpack it: the word
// shifted right by the component's left shift (16 bits), then left by its
// right shift, kept to a byte.
int Unpack(unsigned pixel, int shiftLeft, int shiftRight)
{
	unsigned const word = (pixel & 0xFFFF) >> (shiftLeft & 31);
	return static_cast<unsigned char>(word << (shiftRight & 31));
}

// A component packed back (sar by the right shift, shl by the left one).
unsigned Repack(int value, int shiftLeft, int shiftRight)
{
	return static_cast<unsigned>(value >> (shiftRight & 31)) << (shiftLeft & 31);
}

// Where a depth line stands: its pixel row and the depth and alpha words
// of the point, the point's depth (only the low word is compared), the
// steps a row takes (`rowZ` the depth's) and the depth's own step.
struct DepthLine
{
	std::uintptr_t Row = 0;
	unsigned short * Depth = nullptr;
	unsigned short * Alpha = nullptr; // null: the line has no alpha buffer
	unsigned Z = 0;
	int Pitch = 0;
	int RowWords = 0;
	unsigned RowZ = 0;
	unsigned ZStep = 0;
};

// The walk DrawLineColor_AZ (0x4BFD30), DrawMultiplyingLine_AZ (0x4BBCA0)
// and DrawRGBMultiplyingLine_AZ (0x4BDF00) each have inline (the walk of
// DrawBlendedLine_AZ above, with an optional alpha buffer):
// `visit(pixel, depth, alpha, z)` per point. A row step wraps the depth
// and alpha words by the sign of RowWords (StepRow); a step right wraps
// them at the tail, the alpha word only when `alphaStepsRight`.
template <class Visit>
void WalkDepthLine(int dx, int dy, int dz, DepthLine line, ZBuffer const * zbuffer, ABuffer const * abuffer,
	bool alphaStepsRight, Visit && visit)
{
	int const ady = Absolute(dy);
	int const adz = Absolute(dz);
	int const dx2 = Multiply(dx, 2);
	int const dy2 = Multiply(ady, 2);
	int const dz2 = Multiply(adz, 2);
	auto const stepRow = [&]() {
		line.Row += static_cast<std::uintptr_t>(static_cast<std::intptr_t>(line.Pitch));
		line.Depth = StepRow(line.Depth, line.RowWords, zbuffer);
		if (line.Alpha != nullptr) {
			line.Alpha = StepRow(line.Alpha, line.RowWords, abuffer);
		}
		line.Z += line.RowZ;
	};
	auto const stepRight = [&]() {
		line.Depth = StepRight(line.Depth, zbuffer);
		if (line.Alpha != nullptr && alphaStepsRight) {
			line.Alpha = StepRight(line.Alpha, abuffer);
		}
	};
	if (adz > dx && adz > ady) {
		// Depth the longest: one point per depth step.
		int errorY = dy2 - adz;
		int errorX = dx2 - adz;
		std::uintptr_t offset = 0;
		for (int count = adz; count > 0; --count) {
			visit(line.Row + offset, line.Depth, line.Alpha, line.Z);
			if (errorY > 0) {
				stepRow();
				errorY -= dz2;
			}
			if (errorX > 0) {
				stepRight();
				offset += 2;
				errorX -= dz2;
			}
			line.Z += line.ZStep;
			errorX += dx2;
			errorY += dy2;
		}
	} else if (dx > ady) {
		// x the longest.
		int errorY = dy2 - dx;
		int errorZ = dz2 - dx;
		for (int i = 0; i < dx; ++i) {
			visit(line.Row + static_cast<std::uintptr_t>(i) * 2, line.Depth, line.Alpha, line.Z);
			if (errorY > 0) {
				stepRow();
				errorY -= dx2;
			}
			if (errorZ > 0) {
				line.Z += line.ZStep;
				errorZ -= dx2;
			}
			errorY += dy2;
			errorZ += dz2;
			stepRight();
		}
	} else {
		// y the longest (and a point line, which draws nothing).
		int errorX = dx2 - ady;
		int errorZ = dz2 - ady;
		std::uintptr_t offset = 0;
		for (int count = ady; count > 0; --count) {
			visit(line.Row + offset, line.Depth, line.Alpha, line.Z);
			if (errorX > 0) {
				stepRight();
				offset += 2;
				errorX -= dy2;
			}
			if (errorZ > 0) {
				line.Z += line.ZStep;
				errorZ -= dy2;
			}
			errorX += dx2;
			errorZ += dz2;
			stepRow();
		}
	}
}

// A depth line's ends inside `area`: moved by its corner, swapped to run
// left to right with their depths, clipped (Line_In_Bounds; false when off
// it), and an end the clipping moved given its depth from the other end's
// by the share of the line between them (Magnitude, inline or 0x4C1B50).
bool ClipDepthLine(RectangleStruct const & area, Point2D const * start, Point2D const * end, int startZ, int endZ,
	Point2D & from, Point2D & to, int & clippedFromZ, int & clippedToZ)
{
	from = Point2D{start->X + area.X, start->Y + area.Y};
	to = Point2D{end->X + area.X, end->Y + area.Y};
	int fromZ = startZ;
	int toZ = endZ;
	if (from.X > to.X) {
		std::swap(from, to);
		std::swap(fromZ, toZ);
	}
	Point2D const wholeFrom = from;
	Point2D const wholeTo = to;
	if (!Line_In_Bounds(&from, &to, &area)) { // 0x7BC2B0
		return false;
	}
	clippedFromZ = fromZ;
	clippedToZ = toZ;
	Point2D const span{wholeFrom.X - wholeTo.X, wholeFrom.Y - wholeTo.Y};
	if (!(to == wholeTo)) {
		int const shift = DepthShift(Point2D{wholeFrom.X - to.X, wholeFrom.Y - to.Y}, span, fromZ, toZ);
		clippedToZ = fromZ >= toZ ? fromZ - shift : fromZ + shift;
	}
	if (!(from == wholeFrom)) {
		int const shift = DepthShift(Point2D{from.X - wholeTo.X, from.Y - wholeTo.Y}, span, fromZ, toZ);
		clippedFromZ = toZ <= fromZ ? toZ + shift : toZ - shift;
	}
	return true;
}

// The frame the three depth lines share, up to the walk: false where the
// original answers false before drawing. `withAlpha` reads the alpha
// buffer's word at the left end (all but 0x4BBCA0); `prepare` runs where
// the line readies its colour (after the lock, before the pitch is asked).
// On success `run(dx, dy, dz, line)` walks and the surface is unlocked.
template <class Prepare, class Run>
bool DrawDepthLine(DSurface & surface, RectangleStruct const * clip, Point2D const * start, Point2D const * end,
	int startZ, int endZ, bool withAlpha, Prepare && prepare, Run && run)
{
	RectangleStruct whole;
	RectangleStruct area;
	Drawing::Intersect(&area, *clip, *surface.GetRect(&whole), nullptr, nullptr); // slot 30; 0x421B60
	if (area.Width == 0 && area.Height == 0) {
		return false;
	}
	Point2D from;
	Point2D to;
	int clippedFromZ = 0;
	int clippedToZ = 0;
	if (!ClipDepthLine(area, start, end, startZ, endZ, from, to, clippedFromZ, clippedToZ)) {
		return false;
	}

	surface.GetBytesPerPixel(); // slot 28; the answer is not used
	DepthLine line;
	line.Row = reinterpret_cast<std::uintptr_t>(surface.Lock(from.X, from.Y)); // slot 23
	ZBuffer * const zbuffer = ZBuffer::Instance; // 0x887644
	if (zbuffer == nullptr) {
		return false; // quirk kept: the surface stays locked
	}
	line.Depth = static_cast<unsigned short *>(zbuffer->GetBuffer(from.X, from.Y - zbuffer->Bounds.Y)); // 0x7BD130
	ABuffer * const abuffer = ABuffer::Instance; // 0x87E8A4
	if (withAlpha) {
		if constexpr (Fixes::Enabled) {
			// FIX DepthLineNoABuffer: the executable's DrawLineColor_AZ
			// (0x4BFD30) and DrawRGBMultiplyingLine_AZ (0x4BDF00) read the
			// ABuffer's bounds through a null ABuffer::Instance (a fault);
			// this answers false, the surface left locked as without a
			// ZBuffer.
			if (abuffer == nullptr) {
				return false;
			}
		}
		line.Alpha = static_cast<unsigned short *>(abuffer->GetBuffer(from.X, from.Y - abuffer->Bounds.Y)); // 0x4114B0
	}
	// The left end's depth: ZBuffer's +0x24 and Bounds.Y added as words,
	// then the rest in 32 bits of which only the low word is compared.
	line.Z = static_cast<unsigned short>(zbuffer->Unknown24 + zbuffer->Bounds.Y);
	line.Z = line.Z - static_cast<unsigned>(from.Y) - static_cast<unsigned>(area.Y) + static_cast<unsigned>(clippedFromZ);
	line.RowWords = zbuffer->Width; // +0x28, for both buffers
	line.RowZ = 0xFFFFFFFFu;        // a row down is one nearer
	if (line.Row == 0) {
		return false;
	}
	prepare();
	int const dx = to.X - from.X; // never negative after the swap
	int const dy = to.Y - from.Y;
	int const dz = clippedToZ - clippedFromZ;
	line.Pitch = surface.GetPitch(); // slot 29
	if (dy < 0) {
		line.Pitch = -line.Pitch;
		line.RowWords = -line.RowWords;
		line.RowZ = 1;
	}
	line.ZStep = dz < 0 ? 0xFFFFFFFFu : 1u;
	run(dx, dy, dz, line, zbuffer, abuffer);
	surface.Unlock(); // slot 24
	return true;
}

} // namespace

// gamemd 0x4BFD30 DSurface::DrawLineColor_AZ(RectangleStruct *, Point2D *, Point2D *, unsigned, int, int, bool)
// (from the disassembly; the pseudocode loses the stack slots)
bool DSurface::DrawLineColor_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end, unsigned color,
	unsigned startZ, unsigned endZ, bool writeDepth)
{
	int red = 0;
	int green = 0;
	int blue = 0;
	return DrawDepthLine(*this, clip, start, end, static_cast<int>(startZ), static_cast<int>(endZ), true,
		[&]() {
			red = Unpack(color, Drawing::RedShiftLeft, Drawing::RedShiftRight);
			green = Unpack(color, Drawing::GreenShiftLeft, Drawing::GreenShiftRight);
			blue = Unpack(color, Drawing::BlueShiftLeft, Drawing::BlueShiftRight);
		},
		[&](int dx, int dy, int dz, DepthLine const & line, ZBuffer const * zbuffer, ABuffer const * abuffer) {
			WalkDepthLine(dx, dy, dz, line, zbuffer, abuffer, true,
				[&](std::uintptr_t pixel, unsigned short * depth, unsigned short const * alpha, unsigned z) {
					if (static_cast<unsigned short>(z) >= *depth) {
						return;
					}
					int const weight = *alpha;
					if (weight == 0) {
						return;
					}
					unsigned short value;
					if (weight == 0x7F) {
						value = static_cast<unsigned short>(color);
					} else {
						value = static_cast<unsigned short>(
							Repack(Multiply(weight, red) >> 7, Drawing::RedShiftLeft, Drawing::RedShiftRight)
							| Repack(Multiply(weight, green) >> 7, Drawing::GreenShiftLeft, Drawing::GreenShiftRight)
							| Repack(Multiply(weight, blue) >> 7, Drawing::BlueShiftLeft, Drawing::BlueShiftRight));
					}
					*reinterpret_cast<unsigned short *>(pixel) = value;
					if (writeDepth) {
						*depth = static_cast<unsigned short>(z);
					}
				});
		});
}

// gamemd 0x4BBCA0 DSurface::DrawMultiplyingLine_AZ(RectangleStruct *, Point2D *, Point2D *, unsigned, int, int, bool)
// (from the disassembly; the pseudocode loses the stack slots)
bool DSurface::DrawMultiplyingLine_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
	unsigned multiplier, unsigned startZ, unsigned endZ, bool writeDepth)
{
	int const factor = static_cast<int>(multiplier); // imul: signed
	return DrawDepthLine(*this, clip, start, end, static_cast<int>(startZ), static_cast<int>(endZ), false,
		[]() {},
		[&](int dx, int dy, int dz, DepthLine const & line, ZBuffer const * zbuffer, ABuffer const * abuffer) {
			WalkDepthLine(dx, dy, dz, line, zbuffer, abuffer, false,
				[&](std::uintptr_t pixel, unsigned short * depth, unsigned short const *, unsigned z) {
					if (static_cast<unsigned short>(z) >= *depth) {
						return;
					}
					auto * const word = reinterpret_cast<unsigned short *>(pixel);
					int red = Unpack(*word, Drawing::RedShiftLeft, Drawing::RedShiftRight);
					int green = Unpack(*word, Drawing::GreenShiftLeft, Drawing::GreenShiftRight);
					int blue = Unpack(*word, Drawing::BlueShiftLeft, Drawing::BlueShiftRight);
					red += Multiply(red, factor) >> 8;
					green += Multiply(green, factor) >> 8;
					blue += Multiply(blue, factor) >> 8;
					blue = blue > 0xFF ? 0xFF : blue;
					green = green > 0xFF ? 0xFF : green;
					red = red > 0xFF ? 0xFF : red;
					*word = static_cast<unsigned short>(Repack(red, Drawing::RedShiftLeft, Drawing::RedShiftRight)
						| Repack(green, Drawing::GreenShiftLeft, Drawing::GreenShiftRight)
						| Repack(blue, Drawing::BlueShiftLeft, Drawing::BlueShiftRight));
					if (writeDepth) {
						*depth = static_cast<unsigned short>(z);
					}
				});
		});
}

// gamemd 0x4BDF00 DSurface::DrawRGBMultiplyingLine_AZ(RectangleStruct *, Point2D *, Point2D *, ColorStruct *, float, int, int)
// (from the disassembly; the pseudocode loses the stack slots)
bool DSurface::DrawRGBMultiplyingLine_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
	ColorStruct const * color, float intensity, unsigned startZ, unsigned endZ)
{
	// fild; fmuls; _ftol, in the order red, green, blue.
	int const red = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(color->R), intensity));
	int const green = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(color->G), intensity));
	int const blue = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(color->B), intensity));
	if (red < 8 && green < 8 && blue < 8) {
		return false;
	}
	return DrawDepthLine(*this, clip, start, end, static_cast<int>(startZ), static_cast<int>(endZ), true,
		[]() {},
		[&](int dx, int dy, int dz, DepthLine const & line, ZBuffer const * zbuffer, ABuffer const * abuffer) {
			WalkDepthLine(dx, dy, dz, line, zbuffer, abuffer, false,
				[&](std::uintptr_t pixel, unsigned short * depth, unsigned short const * alpha, unsigned z) {
					int const weight = *alpha; // read before the depth test, as the original
					if (static_cast<unsigned short>(z) >= *depth) {
						return;
					}
					auto * const word = reinterpret_cast<unsigned short *>(pixel);
					ColorStruct old;
					old.R = static_cast<unsigned char>(Unpack(*word, Drawing::RedShiftLeft, Drawing::RedShiftRight));
					old.G = static_cast<unsigned char>(Unpack(*word, Drawing::GreenShiftLeft, Drawing::GreenShiftRight));
					old.B = static_cast<unsigned char>(Unpack(*word, Drawing::BlueShiftLeft, Drawing::BlueShiftRight));
					*word = static_cast<unsigned short>(Drawing::AddColorSpill(&old, Multiply(weight, red) >> 7,
						Multiply(weight, green) >> 7, Multiply(weight, blue) >> 7)); // 0x4BE9D0
				});
		});
}

namespace {

// The subtractive line's falloff curve: entry i is ((i / 128 - 1) cubed + 1)
// * 128 truncated, 0 at 0, 128 at 128, 256 at 256 (257 dwords, 0x8A0980
// through 0x8A0D80), filled on the first call (the flag at 0x8A0DF1).
int SubtractiveFalloff[257];          // 0x8A0980
bool SubtractiveFalloffReady = false; // 0x8A0DF1

void Fill_Subtractive_Falloff()
{
	if (SubtractiveFalloffReady) {
		return;
	}
	SubtractiveFalloffReady = true;
	for (int i = 0; i <= 256; ++i) {
		// fild; fmul 1/128; fsub 1.0; pow(x, 3.0) (0x7C8FB0, std::pow per
		// library.tsv: x is a multiple of 1/128, its cube exact); fadd 1.0;
		// fmul 128.0; _ftol.
		double const x = FPU::Chop_Subtract(FPU::Chop_Multiply(static_cast<double>(i), 1.0 / 128.0), 1.0);
		double const cube = std::pow(x, 3.0);
		SubtractiveFalloff[i] = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Add(cube, 1.0), 128.0));
	}
}

// The falloff index of a line weight (0..256) times `intensity` (fild;
// fmuls; _ftol). The table (and 256 minus the index) is indexed with it
// unchecked: an intensity outside 0..1 reads around the table.
int FalloffIndex(int weight, float intensity)
{
	return FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(weight), static_cast<double>(intensity)));
}

// One pixel of the subtractive line: each channel whose flag is set
// becomes (old * rest + falloff * colour) * alpha >> 15 (imul, wrapping;
// sar), then any channel above 255 is 255 (no floor) and the three are
// packed back unmasked.
unsigned short Subtract(unsigned short pixel, int falloff, int rest, int alpha, int const (&color)[3],
	bool const (&flags)[3])
{
	int channel[3] = {Unpack(pixel, Drawing::RedShiftLeft, Drawing::RedShiftRight),
		Unpack(pixel, Drawing::GreenShiftLeft, Drawing::GreenShiftRight),
		Unpack(pixel, Drawing::BlueShiftLeft, Drawing::BlueShiftRight)};
	for (int i = 0; i < 3; ++i) {
		if (flags[i]) {
			channel[i] = Multiply(Multiply(channel[i], rest) + Multiply(falloff, color[i]), alpha) >> 15;
		}
		if (channel[i] > 0xFF) {
			channel[i] = 0xFF;
		}
	}
	return static_cast<unsigned short>(Repack(channel[0], Drawing::RedShiftLeft, Drawing::RedShiftRight)
		| Repack(channel[1], Drawing::GreenShiftLeft, Drawing::GreenShiftRight)
		| Repack(channel[2], Drawing::BlueShiftLeft, Drawing::BlueShiftRight));
}

} // namespace

// gamemd 0x4BC750 DSurface::DrawSubtractiveLine_AZ(RectangleStruct *, Point2D *, Point2D *, ColorStruct *, DWORD, DWORD, bool, bool, bool, bool, float)
// (from the disassembly; the pseudocode loses the stack slots)
bool DSurface::DrawSubtractiveLine_AZ(RectangleStruct const * clip, Point2D const * start, Point2D const * end,
	ColorStruct const * color, unsigned startZ, unsigned endZ, bool writeDepth, bool red, bool green, bool blue,
	float intensity)
{
	Fill_Subtractive_Falloff();
	// The surface less a pixel all round: the second pixel each point
	// writes (a row on, or one to the right) stays on it.
	RectangleStruct whole;
	GetRect(&whole); // slot 30
	RectangleStruct const inside{whole.X + 1, whole.Y + 1, whole.Width - 2, whole.Height - 2};
	RectangleStruct area;
	Drawing::Intersect(&area, *clip, inside, nullptr, nullptr); // 0x421B60
	if (area.Width == 0 && area.Height == 0) {
		return false;
	}
	int const tint[3] = {color->R, color->G, color->B};
	bool const flags[3] = {red, green, blue};
	Point2D from;
	Point2D to;
	int clippedFromZ = 0;
	int clippedToZ = 0;
	if (!ClipDepthLine(area, start, end, static_cast<int>(startZ), static_cast<int>(endZ), from, to, clippedFromZ,
			clippedToZ)) {
		return false;
	}

	auto row = reinterpret_cast<std::uintptr_t>(Lock(from.X, from.Y)); // slot 23
	ZBuffer * const zbuffer = ZBuffer::Instance;                          // 0x887644
	if (zbuffer == nullptr) {
		Unlock(); // slot 24
		return false;
	}
	auto * depth = static_cast<unsigned short *>(zbuffer->GetBuffer(from.X, from.Y - zbuffer->Bounds.Y)); // 0x7BD130
	ABuffer * const abuffer = ABuffer::Instance; // 0x87E8A4, unchecked
	if constexpr (Fixes::Enabled) {
		// FIX SubtractiveLineNoABuffer: the executable reads the ABuffer's
		// bounds through a null ABuffer::Instance (a fault); this answers
		// false after the Unlock, as without a ZBuffer.
		if (abuffer == nullptr) {
			Unlock();
			return false;
		}
	}
	// Unlike the other depth lines, the alpha word's x is taken off the
	// ABuffer's corner too.
	auto * alpha = static_cast<unsigned short *>(
		abuffer->GetBuffer(from.X - abuffer->Bounds.X, from.Y - abuffer->Bounds.Y)); // 0x4114B0
	// The left end's depth: ZBuffer's +0x24 and Bounds.Y added as words,
	// then the rest in 32 bits of which only the low word is compared.
	unsigned z = static_cast<unsigned short>(zbuffer->Unknown24 + zbuffer->Bounds.Y);
	z = z - static_cast<unsigned>(from.Y) - static_cast<unsigned>(area.Y) + static_cast<unsigned>(clippedFromZ);
	int rowWords = zbuffer->Width; // +0x28, for both buffers
	unsigned rowZ = 0xFFFFFFFFu;   // a row down is one nearer
	if (row == 0) {
		Unlock();
		return false;
	}
	int const dx = to.X - from.X; // never negative after the swap
	int const dy = to.Y - from.Y;
	int const dz = clippedToZ - clippedFromZ;
	int pitch = GetPitch(); // slot 29
	if (dy < 0) {
		pitch = -pitch;
		rowWords = -rowWords;
		rowZ = 1;
	}
	unsigned const zStep = dz < 0 ? 0xFFFFFFFFu : 1u;
	int const ady = Absolute(dy);
	int const adz = Absolute(dz);
	int const halfPitch = pitch / 2; // cdq; sub; sar: toward zero
	int const dx2 = Multiply(dx, 2);
	int const dy2 = Multiply(ady, 2);
	int const dz2 = Multiply(adz, 2);
	if (dx == 0 && ady == 0) {
		Unlock();
		return false;
	}

	// The two weights of the line's cross-section: `near` for the first
	// pixel, `far` for the second; they always add up to 0x100.
	int near = 0x100;
	int far = 0;
	// One point: drawn where its depth (as a word) is below the ZBuffer's
	// word and the alpha word is not 0. `swapped`: the first pixel gets
	// the second's old value blended and the second the first's.
	auto const draw = [&](std::uintptr_t first, std::uintptr_t second, bool swapped) {
		if (static_cast<unsigned short>(z) >= *depth) {
			return;
		}
		int const weight = *alpha;
		if (weight == 0) {
			return;
		}
		int nearIndex = FalloffIndex(near, intensity);
		int farIndex = FalloffIndex(far, intensity);
		if constexpr (Fixes::Enabled) {
			// FIX SubtractiveFalloffBound: the executable indexes the
			// falloff table (and 256 minus the index) unchecked, so an
			// intensity outside 0..1 reads around it; this clamps the index
			// to the table.
			nearIndex = nearIndex < 0 ? 0 : (nearIndex > 256 ? 256 : nearIndex);
			farIndex = farIndex < 0 ? 0 : (farIndex > 256 ? 256 : farIndex);
		}
		auto * const firstWord = reinterpret_cast<unsigned short *>(first);
		auto * const secondWord = reinterpret_cast<unsigned short *>(second);
		unsigned short const firstOld = *firstWord;
		unsigned short const secondOld = *secondWord;
		*firstWord = Subtract(swapped ? secondOld : firstOld, SubtractiveFalloff[nearIndex],
			SubtractiveFalloff[256 - nearIndex], weight, tint, flags);
		*secondWord = Subtract(swapped ? firstOld : secondOld, SubtractiveFalloff[farIndex],
			SubtractiveFalloff[256 - farIndex], weight, tint, flags);
		if (writeDepth) {
			*depth = static_cast<unsigned short>(z);
		}
	};
	// The weights moved by `slope`; true when `far` passed 0x100 (and both
	// were brought back by 0x100).
	auto const shift = [&](int slope) {
		near -= slope;
		far += slope;
		if (far > 0x100) {
			far -= 0x100;
			near += 0x100;
			return true;
		}
		return false;
	};
	auto const stepRow = [&]() {
		row += static_cast<std::uintptr_t>(static_cast<std::intptr_t>(pitch));
		depth = StepRow(depth, rowWords, zbuffer);
		alpha = StepRow(alpha, rowWords, abuffer);
	};
	auto const stepRight = [&]() {
		depth = StepRight(depth, zbuffer);
		alpha = StepRight(alpha, abuffer);
	};
	// The second pixel of an x-major point: a row on (2 * halfPitch: the
	// pitch rounded toward zero to even).
	std::intptr_t const below = static_cast<std::intptr_t>(halfPitch) * 2;
	if (adz > dx && adz > ady) {
		// Depth the longest: the depth moves one step a point.
		if (dx > ady) {
			int const slope = FPU::Ftol(FPU::Chop_Multiply(
				FPU::Chop_Divide(static_cast<double>(ady), static_cast<double>(dx)), 256.0));
			// Quirk kept: the column moves two a point while the depth and
			// alpha words, the depth and the weights move one, so only
			// every other column is drawn and the line covers half its
			// rise; the first pixel gets the second's old value and the
			// other way round.
			for (int i = 0; i < dx; i += 2) {
				std::uintptr_t const pixel = row + static_cast<std::uintptr_t>(i) * 2;
				draw(pixel, pixel + static_cast<std::uintptr_t>(below), true);
				if (shift(slope)) {
					stepRow();
					z += rowZ;
				}
				stepRight();
				z += zStep;
			}
		} else {
			int const slope = FPU::Ftol(FPU::Chop_Multiply(
				FPU::Chop_Divide(static_cast<double>(dx), static_cast<double>(ady)), 256.0));
			std::uintptr_t column = 0;
			for (int count = ady; count > 0; --count) {
				draw(row + column, row + column + 2, false);
				if (shift(slope)) {
					column += 2;
					stepRight();
				}
				stepRow();
				z += zStep + rowZ;
			}
		}
	} else if (dx > ady) {
		// x the longest: the depth by its own Bresenham error.
		int const slope = FPU::Ftol(FPU::Chop_Multiply(
			FPU::Chop_Divide(static_cast<double>(ady), static_cast<double>(dx)), 256.0));
		int errorZ = dz2 - dx;
		for (int i = 0; i < dx; ++i) {
			std::uintptr_t const pixel = row + static_cast<std::uintptr_t>(i) * 2;
			draw(pixel, pixel + static_cast<std::uintptr_t>(below), true); // quirk kept: swapped as above
			if (shift(slope)) {
				stepRow();
				z += rowZ;
			}
			if (errorZ > 0) {
				z += zStep;
				errorZ -= dx2;
			}
			errorZ += dz2;
			stepRight();
		}
	} else {
		// y the longest.
		int const slope = FPU::Ftol(FPU::Chop_Multiply(
			FPU::Chop_Divide(static_cast<double>(dx), static_cast<double>(ady)), 256.0));
		int errorZ = dz2 - ady;
		std::uintptr_t column = 0;
		for (int count = ady; count > 0; --count) {
			draw(row + column, row + column + 2, false);
			if (shift(slope)) {
				column += 2;
				stepRight();
			}
			if (errorZ > 0) {
				z += zStep;
				errorZ -= dy2;
			}
			errorZ += dz2;
			stepRow();
			z += rowZ;
		}
	}
	Unlock();
	return true;
}
