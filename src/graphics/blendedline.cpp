#include "graphics/surface.h"

#include "core/basicstructures.h"
#include "drawing/clip.h"
#include "drawing/drawing.h"
#include "graphics/abuffer.h"
#include "graphics/zbuffer.h"
#include "runtime/fpu.h"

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
	// Deliberate guard: the original calls through a null surface (a
	// fault); nothing is drawn.
	if (surface == nullptr) {
		return false;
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
	ABuffer * const abuffer = ABuffer::Instance; // 0x87E8A4
	// Deliberate guard: the original reads through a null ABuffer (a
	// fault); false, the surface left locked as without a ZBuffer.
	if (abuffer == nullptr) {
		return false;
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
