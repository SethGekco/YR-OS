#include "drawing/shapedraw.h"

#include "convert/convertclass.h"
#include "drawing/clip.h"
#include "drawing/drawing.h"
#include "game/initialvalues.h"
#include "graphics/abuffer.h"
#include "graphics/blitters.h"
#include "graphics/cliplock.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"

#include <cstdint>
#include <cstring>
#include <new>

namespace {

// One entry of the depth gradient table (0x817710, 0x18 bytes each,
// indexed by zGradient). The names are by behavior.
struct DepthGradient
{
	int Unknown00; // +0x00  not read by the blits
	int Snap;      // +0x04  a gradient counted from the top row starts at a multiple of it
	int Step;      // +0x08  added to the row counter every row
	int Period;    // +0x0C  each time the counter reaches it the depth changes and it is taken off
	int Change;    // +0x10  the change of the depth then
	bool FromTop;  // +0x14  the start is the top row's (else the bottom row's, in Period / Step rows)
};

// Entries -1 to 3. The index is not checked: YRpp's None (-1) reads the
// 24 bytes before the table, the end of a run-time type name
// ("@PAVWeaponTypeClass@@@"), as the numbers kept here. An index past 3
// reads the data after the table (a zero Snap there divides by zero), and
// one before -1 more of the names: the Ground entry here for both.
DepthGradient const Gradients[5] = {
	{0x56415040, 0x70616557, 0x79546E6F, 0x6C436570, 0x40737361, true},
	{1, 1, 1, 1, -1, true},
	{2, 3, 2, 3, -1, true},
	{1, 3, 1, 3, 1, false},
	{1, 1, -1, -1, -1, true},
};

DepthGradient const & GradientOf(int index)
{
	if (index < -1 || index > 3) {
		return Gradients[1];
	}
	return Gradients[index + 1];
}

// The 32-bit sums of the counters (the None entry's numbers wrap).
int Add(int left, int right)
{
	return static_cast<int>(static_cast<unsigned>(left) + static_cast<unsigned>(right));
}

// The depth and alpha rows are rings (ZBuffer and ABuffer have the same
// four members): a pointer moved by `words` is wrapped back by the ring's
// size once it reaches the tail (going down) or forward once it falls
// below the head (going up), compared unsigned.
template<class Ring>
unsigned short * Down(Ring const * ring, unsigned short * row, int words)
{
	std::uintptr_t address = reinterpret_cast<std::uintptr_t>(row) + static_cast<std::uintptr_t>(static_cast<std::intptr_t>(words) * 2);
	if (address >= reinterpret_cast<std::uintptr_t>(ring->BufferTail)) {
		address -= static_cast<std::uintptr_t>(static_cast<std::intptr_t>(ring->BufferSize));
	}
	return reinterpret_cast<unsigned short *>(address);
}

template<class Ring>
unsigned short * Up(Ring const * ring, unsigned short * row, int words)
{
	std::uintptr_t address = reinterpret_cast<std::uintptr_t>(row) + static_cast<std::uintptr_t>(static_cast<std::intptr_t>(words) * 2);
	if (address < reinterpret_cast<std::uintptr_t>(ring->BufferHead)) {
		address += static_cast<std::uintptr_t>(static_cast<std::intptr_t>(ring->BufferSize));
	}
	return reinterpret_cast<unsigned short *>(address);
}

// The row of depth adjustments a run-length blit without a depth shape
// reads (0x89C568, storage nothing writes: zeros). The executable's block
// is 0x118 bytes (the next variable is at 0x89C680), so a line wider than
// that reads on into the numbers after it; the zeros go on for any frame
// width (a 16-bit count) here.
unsigned char FlatDepth[0x8000];

// The byte count at the start of a compressed line (unaligned).
int LineLength(unsigned char const * line)
{
	unsigned short length;
	std::memcpy(&length, line, sizeof(length));
	return length;
}

} // namespace

// gamemd 0x4373B0 Drawing::BitBlitClip(Surface *, RectangleStruct const *, RectangleStruct const *, Surface *, RectangleStruct const *, RectangleStruct const *, Blitter *, int, int, int, int, int) (?)
bool Drawing::BitBlitClip(Surface * dest, RectangleStruct const * destClip, RectangleStruct const * destRect,
	Surface * source, RectangleStruct const * sourceBounds, RectangleStruct const * sourceRect, Blitter * blitter,
	int zAdjust, int zGradient, int brightness, int tint, int unused)
{
	(void)unused;
	RectangleStruct to = *destRect;
	RectangleStruct from = *sourceRect;
	bool overlap = false;
	void * destPixels = nullptr;
	void * sourcePixels = nullptr;
	DepthGradient const & gradient = GradientOf(zGradient);
	if (!Drawing::ClipAndLock(dest, destClip, &to, source, sourceBounds, &from, &overlap, &destPixels,
			&sourcePixels)) { // 0x7BC040
		return false;
	}
	unsigned char * dst = static_cast<unsigned char *>(destPixels);
	unsigned char * src = static_cast<unsigned char *>(sourcePixels);

	// The alpha row under the destination's first row, and the dither
	// phase: bit 1 the row's parity within the alpha buffer, bit 0 that
	// parity against the screen column's.
	ABuffer * const alpha = ABuffer::Instance; // 0x87E8A4
	unsigned short * abuf = nullptr;
	int dither = 0;
	if (alpha != nullptr) {
		int const x = destClip->X + to.X;
		int const y = destClip->Y + to.Y - alpha->Bounds.Y;
		abuf = static_cast<unsigned short *>(alpha->GetBuffer(x, y));
		dither = ((y & 1) << 1) | ((y ^ x) & 1);
	}

	// The depth row and the first row's depth: the buffer's base word
	// (+0x24) less the row's height on the view, plus zAdjust, rounded per
	// the gradient. A gradient counted from the bottom starts at the last
	// row and runs its counter so the changes fall where they would going
	// up from there.
	ZBuffer * const depthBuffer = ZBuffer::Instance; // 0x887644
	unsigned short * zbuf = nullptr;
	int depth = 0;
	int counter = 0;
	if (depthBuffer != nullptr) {
		zbuf = static_cast<unsigned short *>(
			depthBuffer->GetBuffer(destClip->X + to.X, destClip->Y + to.Y - depthBuffer->Bounds.Y));
		int const perChange = gradient.Period / gradient.Step;
		if (gradient.FromTop) {
			int const top = static_cast<unsigned short>(
				depthBuffer->Unknown24 + depthBuffer->Bounds.Y - to.Y - destClip->Y);
			depth = (top + zAdjust) / gradient.Snap * gradient.Snap;
		} else {
			int const bottom = static_cast<unsigned short>(
				depthBuffer->Unknown24 + depthBuffer->Bounds.Y - to.Height - to.Y - destClip->Y + 1);
			depth = (bottom + zAdjust) / perChange * perChange - to.Height / perChange;
			counter = gradient.Period - to.Height % perChange;
			if (counter == gradient.Period) {
				counter = 0;
				depth = Add(depth, gradient.Change);
			}
		}
	}

	if (dest->GetBytesPerPixel() * to.Width == dest->GetPitch() && dest->GetPitch() == source->GetPitch()) {
		// Whole rows of the same pitch: one run of the smaller count, with
		// no depth or alpha buffer and brightness 1000.
		int count = from.Width * from.Height;
		int const destCount = to.Width * to.Height;
		if (!(count < destCount)) {
			count = destCount;
		}
		// A null blitter faults in the original; nothing is drawn here.
		if (blitter != nullptr) {
			if (overlap) {
				blitter->Blit_Move(dst, src, count, 0, nullptr, nullptr, 1000);
			} else {
				blitter->Blit_Copy(dst, src, count, 0, nullptr, nullptr, 1000, 0);
			}
		}
	} else {
		int sourcePitch = source->GetPitch();
		int destPitch = dest->GetPitch();
		int depthWidth = depthBuffer != nullptr ? depthBuffer->Width : 0;
		int alphaWidth = alpha != nullptr ? alpha->Width : 0;
		if (overlap) {
			// Bottom up: every step negated, both rectangles from their
			// last row.
			destPitch = -destPitch;
			sourcePitch = -sourcePitch;
			alphaWidth = -alphaWidth;
			depthWidth = -depthWidth;
			src += (from.Height - 1) * source->GetPitch();
			dst += (to.Height - 1) * dest->GetPitch();
			// Quirk: the buffer rows move by (source height - buffer width)
			// words, not to the last row (the compiled sum is the height
			// plus the negated width times 0x80000001, doubled); the depth
			// goes up by height - 1. Kept.
			if (depthBuffer != nullptr) {
				zbuf = Down(depthBuffer, zbuf, from.Height - depthBuffer->Width);
				depth = Add(depth, 1 - from.Height);
			}
			if (alpha != nullptr) {
				abuf = Down(alpha, abuf, from.Height - alpha->Width);
			}
		}
		int rows = from.Height;
		if (!(rows < to.Height)) {
			rows = to.Height;
		}
		for (; rows > 0; --rows) {
			if (blitter != nullptr) {
				// The move slots get no dither word; the brightness goes in
				// the alvl place of all four.
				if (overlap) {
					if (static_cast<unsigned short>(tint) != 0) {
						blitter->Blit_Move_Tinted(dst, src, from.Width, depth, zbuf, abuf, brightness,
							static_cast<unsigned short>(tint));
					} else {
						blitter->Blit_Move(dst, src, from.Width, depth, zbuf, abuf, brightness);
					}
				} else if (static_cast<unsigned short>(tint) != 0) {
					blitter->Blit_Copy_Tinted(dst, src, from.Width, depth, zbuf, abuf, brightness, dither,
						static_cast<unsigned short>(tint));
				} else {
					blitter->Blit_Copy(dst, src, from.Width, depth, zbuf, abuf, brightness, dither);
				}
			}
			dst += destPitch;
			src += sourcePitch;
			if (!overlap) {
				dither ^= 3;
			}
			if (depthBuffer != nullptr) {
				zbuf = overlap ? Up(depthBuffer, zbuf, depthWidth) : Down(depthBuffer, zbuf, depthWidth);
				counter = Add(counter, gradient.Step);
				if (counter >= gradient.Period) {
					depth = Add(depth, gradient.Change);
					counter -= gradient.Period;
				}
			}
			if (alpha != nullptr) {
				abuf = overlap ? Up(alpha, abuf, alphaWidth) : Down(alpha, abuf, alphaWidth);
			}
		}
	}
	dest->Unlock();
	source->Unlock();
	return true;
}

// gamemd 0x437350 Drawing::BitBlit(Surface *, RectangleStruct const *, Surface *, RectangleStruct const *, Blitter *, int, int, int, int)
bool Drawing::BitBlit(Surface * dest, RectangleStruct const * destRect, Surface * source,
	RectangleStruct const * sourceRect, Blitter * blitter, int zAdjust, int zGradient, int brightness, int tint)
{
	// The slots' answers (EAX) are handed on, not the locals they were
	// given: the source's pushed, the destination's in EDX.
	RectangleStruct sourceBuffer;
	RectangleStruct const * const sourceWhole = source->GetRect(&sourceBuffer); // slot 30
	RectangleStruct destBuffer;
	RectangleStruct const * const destWhole = dest->GetRect(&destBuffer);
	return BitBlitClip(dest, destWhole, destRect, source, sourceWhole, sourceRect, blitter, zAdjust, zGradient,
		brightness, tint, 0); // 0x4373B0
}

// gamemd 0x4379A0 Drawing::BitBlitRLEWhole(Surface *, RectangleStruct const *, Surface *, RectangleStruct const *, RLEBlitter *, int, int, int, int) (?)
bool Drawing::BitBlitRLEWhole(Surface * dest, RectangleStruct const * destRect, Surface * source,
	RectangleStruct const * sourceRect, RLEBlitter * blitter, int zAdjust, int zGradient, int brightness, int unused)
{
	// The slots' answers (EAX) are handed on, not the locals they were
	// given.
	RectangleStruct sourceBuffer;
	RectangleStruct const * const sourceWhole = source->GetRect(&sourceBuffer); // slot 30
	RectangleStruct destBuffer;
	RectangleStruct const * const destWhole = dest->GetRect(&destBuffer);
	return BitBlitRLE(dest, destWhole, destRect, source, sourceWhole, sourceRect, blitter, zAdjust, zGradient,
		brightness, unused, nullptr, 0, 0, 0); // 0x437A10
}

// gamemd 0x437A10 Drawing::BitBlitRLE(Surface *, RectangleStruct const *, RectangleStruct const *, Surface *, RectangleStruct const *, RectangleStruct const *, RLEBlitter *, int, int, int, int, Surface *, int, int, int) (?)
bool Drawing::BitBlitRLE(Surface * dest, RectangleStruct const * destClip, RectangleStruct const * destRect,
	Surface * source, RectangleStruct const * sourceBounds, RectangleStruct const * sourceRect, RLEBlitter * blitter,
	int zAdjust, int zGradient, int brightness, int unused, Surface * depthShape, int depthX, int depthY, int tint)
{
	(void)unused;
	RectangleStruct from = *sourceRect;
	RectangleStruct to = *destRect;
	DepthGradient const & gradient = GradientOf(zGradient);
	if (!Drawing::BlitClip(to, *destClip, from, *sourceBounds)) {
		return false;
	}
	// How far into the frame the clipped source starts.
	int const skipX = from.X - sourceBounds->X;
	int const skipY = from.Y - sourceBounds->Y;
	Point2D const corner = destClip->TopLeft() + to.TopLeft();
	unsigned char * dst = static_cast<unsigned char *>(dest->Lock(corner.X, corner.Y));
	if (dst == nullptr) {
		return false;
	}

	ZBuffer * const depthBuffer = ZBuffer::Instance; // 0x887644
	unsigned short * zbuf = nullptr;
	unsigned char * zadjust = nullptr;
	int depth = 0;
	int counter = 0;
	int depthWidth = 0;
	int shapeWidth = 0;
	if (depthBuffer != nullptr) {
		int const y = destClip->Y + to.Y - depthBuffer->Bounds.Y;
		zbuf = static_cast<unsigned short *>(depthBuffer->GetBuffer(destClip->X + to.X, y));
		depthWidth = depthBuffer->Width;
		int const perChange = gradient.Period / gradient.Step;
		bool flat;
		if (gradient.FromTop) {
			depth = (static_cast<unsigned short>(depthBuffer->Unknown24 - y) + zAdjust) / gradient.Snap * gradient.Snap;
			flat = depthShape == nullptr;
		} else {
			// Counted from the bottom of the unclipped rectangle. With a
			// depth shape that start is the depth as it is.
			depth = static_cast<unsigned short>(depthBuffer->Unknown24 + depthBuffer->Bounds.Y - destClip->Y
				- destRect->Height - destRect->Y + 1) + zAdjust;
			flat = depthShape == nullptr;
			if (flat) {
				int const below = destRect->Height - to.Y + destRect->Y;
				depth = depth / perChange * perChange - below / perChange;
				counter = gradient.Period - below % perChange;
				if (counter == gradient.Period) {
					counter = 0;
					depth = Add(depth, gradient.Change);
				}
			}
		}
		if (flat) {
			zadjust = FlatDepth;
		} else {
			// The depth shape's pixels from the frame's clipped corner on,
			// a byte a pixel. The shape is never unlocked (kept: it is
			// deleted after the draw).
			RectangleStruct whole;
			depthShape->GetRect(&whole);
			shapeWidth = whole.Width;
			zadjust = static_cast<unsigned char *>(
				depthShape->Lock(whole.X + depthX + skipX, whole.Y + depthY + skipY));
		}
	}

	ABuffer * const alpha = ABuffer::Instance; // 0x87E8A4
	unsigned short * abuf = nullptr;
	int alphaWidth = 0;
	int dither = 0;
	if (alpha != nullptr) {
		int const x = destClip->X + to.X;
		int const y = destClip->Y + to.Y - alpha->Bounds.Y;
		abuf = static_cast<unsigned short *>(alpha->GetBuffer(x, y));
		dither = ((y & 1) << 1) | ((y ^ x) & 1);
		alphaWidth = alpha->Width;
	}

	unsigned char * line = static_cast<unsigned char *>(source->Lock(0, 0));
	if (line == nullptr) {
		dest->Unlock();
		return false;
	}
	// The lines above the clip are stepped over; the dither phase flips
	// for each of them too.
	for (int skipped = skipY; skipped > 0; --skipped) {
		dither ^= 3;
		line += LineLength(line);
	}
	int const destPitch = dest->GetPitch();
	int rows = from.Height;
	if (!(rows < to.Height)) {
		rows = to.Height;
	}
	for (; rows > 0; --rows) {
		// A null blitter faults in the original; nothing is drawn here.
		if (blitter != nullptr) {
			if (static_cast<unsigned short>(tint) != 0) {
				blitter->Blit_Copy_Tinted(dst, line + 2, from.Width, skipX, depth, zbuf, abuf, brightness, dither,
					zadjust, static_cast<unsigned short>(tint));
			} else {
				blitter->Blit_Copy(dst, line + 2, from.Width, skipX, depth, zbuf, abuf, brightness, dither, zadjust);
			}
		}
		dst += destPitch;
		line += LineLength(line);
		dither ^= 3;
		// Quirk: the alpha row moves only when there is a depth buffer
		// (kept). With a depth buffer and no alpha buffer the original
		// reads the missing alpha buffer's tail and faults; the alpha row
		// (null) stays here.
		if (depthBuffer != nullptr) {
			zbuf = Down(depthBuffer, zbuf, depthWidth);
			if (depthShape != nullptr) {
				zadjust += shapeWidth;
			} else {
				counter = Add(counter, gradient.Step);
				if (counter >= gradient.Period) {
					depth = Add(depth, gradient.Change);
					counter -= gradient.Period;
				}
			}
			if (alpha != nullptr) {
				abuf = Down(alpha, abuf, alphaWidth);
			}
		}
	}
	dest->Unlock();
	source->Unlock();
	return true;
}

// gamemd 0x4AF2A0 Drawing::DrawSurface(Surface *, ConvertClass *, Surface *, RectangleStruct const *, Point2D const *, RectangleStruct const *, unsigned char *, Blitter *, int, int, int, int, int) (?)
bool Drawing::DrawSurface(Surface * dest, ConvertClass * convert, Surface * source, RectangleStruct const * sourceRect,
	Point2D const * where, RectangleStruct const * clip, unsigned char * remap, Blitter * blitter, int zAdjust,
	int zGradient, int brightness, int tint, int unused)
{
	convert->CurrentZRemap = remap; // +0x17C
	if (blitter == nullptr) {
		blitter = convert->SelectPlainBlitter(remap != nullptr ? BlitterFlags::ZRemap : BlitterFlags::None);
	}
	RectangleStruct const to{where->X, where->Y, sourceRect->Width, sourceRect->Height};
	RectangleStruct whole;
	source->GetRect(&whole);
	return BitBlitClip(dest, clip, &to, source, &whole, sourceRect, blitter, zAdjust, zGradient, brightness, tint,
		unused);
}

// gamemd 0x4AED70 CC_Draw_Shape(Surface *, ConvertClass *, SHPStruct *, int, Point2D const *, RectangleStruct const *, unsigned, unsigned char *, int, int, int, int, SHPStruct *, int, int, int)
void CC_Draw_Shape(Surface * surface, ConvertClass * convert, SHPStruct * shape, int frame, Point2D const * where,
	RectangleStruct const * bounds, unsigned flags, unsigned char * remap, int zAdjust, int zGradient, int brightness,
	int tint, SHPStruct * zShape, int zFrame, int xOffset, int yOffset)
{
	if (shape == nullptr) {
		return;
	}
	SHPStruct * data = shape;
	if (shape->Type == -1) {
		SHPReference * const reference = static_cast<SHPReference *>(shape);
		if (!reference->Loaded) { // +0x10
			shape->Load();
		}
		data = reference->Data; // +0x0C
	}
	if (data == nullptr) {
		return;
	}
	RectangleStruct whole;
	surface->GetRect(&whole);
	RectangleStruct clip;
	Drawing::Intersect(&clip, *bounds, whole, nullptr, nullptr);
	if (clip.Width <= 0 || clip.Height <= 0) {
		return;
	}
	convert->CurrentZRemap = remap; // +0x17C

	int x = where->X;
	int y = where->Y;
	RectangleStruct frameRect;
	data->GetFrameBounds(&frameRect, frame);
	unsigned char * const pixels = data->GetPixels(frame);
	int const shapeWidth = data->Width;
	int const shapeHeight = data->Height;
	// The frame's stored rectangle as a surface of a byte a pixel over the
	// shape's own data (the executable builds it on the stack).
	BSurface image(frameRect.Width, frameRect.Height, 1, pixels);

	int depthX = xOffset;
	int depthY = yOffset;
	RectangleStruct depthRect;
	BSurface * depthSurface = nullptr;
	if (zShape != nullptr) {
		// The depth shape is used as given (a reference is not resolved
		// here; its members do that).
		zShape->GetFrameBounds(&depthRect, zFrame);
		depthSurface = new (std::nothrow) BSurface(depthRect.Width, depthRect.Height, 1, zShape->GetPixels(zFrame));
	} else {
		depthRect = RectangleStruct{InitialValues::g_8a0748, InitialValues::g_8a074c, InitialValues::g_8a0750,
			InitialValues::g_8a0754}; // 0x8A0748, a rectangle nothing writes
	}

	if ((flags & 0x200) != 0) { // Centered
		x -= shapeWidth / 2;
		y -= shapeHeight / 2;
	}
	if (zShape != nullptr) {
		depthX -= shapeWidth / 2 - frameRect.X;
		depthY -= shapeHeight / 2 - frameRect.Y;
	}
	x += frameRect.X;
	y += frameRect.Y;
	frameRect.X = 0;
	frameRect.Y = 0;
	bool draw = true;
	if (zShape != nullptr) {
		// The frame is cut to where the depth shape's frame lies under it.
		depthX += depthRect.X;
		depthY += depthRect.Y;
		RectangleStruct const under{-depthX, -depthY, depthRect.Width, depthRect.Height};
		RectangleStruct cut;
		Drawing::Intersect(&cut, frameRect, under, nullptr, nullptr);
		frameRect = cut;
		draw = frameRect.Width > 0 && frameRect.Height > 0;
	}
	if (draw) {
		if (remap != nullptr) {
			flags |= 0x10; // ZRemap
		}
		RectangleStruct const to{x, y, frameRect.Width, frameRect.Height};
		if (data->HasCompression(frame)) {
			RLEBlitter * const blitter = convert->SelectRLEBlitter(static_cast<BlitterFlags>(flags));
			if (blitter != nullptr) {
				Drawing::BitBlitRLE(surface, &clip, &to, &image, &frameRect, &frameRect, blitter, zAdjust, zGradient,
					brightness, 0, depthSurface, depthX, depthY, tint);
			}
		} else {
			Blitter * const blitter = convert->SelectPlainBlitter(static_cast<BlitterFlags>(flags));
			if (blitter != nullptr) {
				RectangleStruct const all{0, 0, image.Width, image.Height};
				Drawing::BitBlitClip(surface, &clip, &to, &image, &all, &frameRect, blitter, zAdjust, zGradient,
					brightness, tint, 0);
			}
		}
	}
	delete depthSurface;
}
