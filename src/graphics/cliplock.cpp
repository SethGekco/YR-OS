#include "graphics/cliplock.h"

#include "core/basicstructures.h"
#include "drawing/clip.h"
#include "drawing/shapedraw.h"
#include "graphics/blitters.h"
#include "graphics/surface.h"

// gamemd 0x7BC040 Drawing::ClipAndLock(Surface *, RectangleStruct const *, RectangleStruct *, Surface *, RectangleStruct const *, RectangleStruct *, bool *, void **, void **) (?)
bool Drawing::ClipAndLock(Surface * dest, RectangleStruct const * destClip, RectangleStruct * destRect, Surface * source,
	RectangleStruct const * sourceBounds, RectangleStruct * sourceRect, bool * overlap, void ** destPixels,
	void ** sourcePixels)
{
	*overlap = false;
	*destPixels = nullptr;
	*sourcePixels = nullptr;
	if (destRect->Width <= 0 || destRect->Height <= 0 || destClip->Width <= 0 || destClip->Height <= 0
		|| sourceRect->Width <= 0 || sourceRect->Height <= 0 || sourceBounds->Width <= 0 || sourceBounds->Height <= 0) {
		return false;
	}
	if (!Drawing::BlitClip(*destRect, *destClip, *sourceRect, *sourceBounds)) { // 0x7BBE20
		return false;
	}
	*overlap = false;
	if (source == dest) {
		// The source rectangle meets the destination's, its top row above
		// (or level and to the left).
		if (sourceRect->X < destRect->X + destRect->Width && sourceRect->Y < destRect->Y + destRect->Height
			&& sourceRect->X + sourceRect->Width > destRect->X && sourceRect->Y + sourceRect->Height > destRect->Y
			&& (sourceRect->Y < destRect->Y || (sourceRect->Y == destRect->Y && sourceRect->X < destRect->X))) {
			*overlap = true;
		}
	}
	Point2D const destCorner = destClip->TopLeft() + destRect->TopLeft(); // 0x437F30, 0x437F10
	*destPixels = dest->Lock(destCorner.X, destCorner.Y); // slot 23
	if (*destPixels == nullptr) {
		return false;
	}
	Point2D const sourceCorner = sourceBounds->TopLeft() + sourceRect->TopLeft();
	*sourcePixels = source->Lock(sourceCorner.X, sourceCorner.Y);
	if (*sourcePixels != nullptr) {
		return true;
	}
	dest->Unlock(); // slot 24
	return false;
}

// gamemd 0x7BBFF0 Drawing::ClipAndLock(Surface *, RectangleStruct *, Surface *, RectangleStruct *, bool *, void **, void **) (?)
bool Drawing::ClipAndLock(Surface * dest, RectangleStruct * destRect, Surface * source, RectangleStruct * sourceRect,
	bool * overlap, void ** destPixels, void ** sourcePixels)
{
	RectangleStruct sourceWhole;
	RectangleStruct const * const sourceBounds = source->GetRect(&sourceWhole); // slot 30, asked first
	RectangleStruct destWhole;
	RectangleStruct const * const destClip = dest->GetRect(&destWhole); // slot 30
	return ClipAndLock(dest, destClip, destRect, source, sourceBounds, sourceRect, overlap, destPixels,
		sourcePixels); // 0x7BC040
}

// gamemd 0x7BC1F0 Drawing::BitBlitPlain(Surface *, RectangleStruct const *, Surface *, RectangleStruct const *) (?)
bool Drawing::BitBlitPlain(Surface * dest, RectangleStruct const * destRect, Surface * source,
	RectangleStruct const * sourceRect)
{
	if (dest->GetBytesPerPixel() == 1) { // slot 28
		BlitPlain<unsigned char> blitter; // vtable 0x7F7BDC, on the stack
		return BitBlit(dest, destRect, source, sourceRect, &blitter, 0, 3, 1000, 0); // 0x437350
	}
	BlitPlain<unsigned short> blitter; // vtable 0x7F7BC4
	return BitBlit(dest, destRect, source, sourceRect, &blitter, 0, 3, 1000, 0);
}

// gamemd 0x7BC250 Drawing::BitBlitTrans(Surface *, RectangleStruct const *, Surface *, RectangleStruct const *) (?)
bool Drawing::BitBlitTrans(Surface * dest, RectangleStruct const * destRect, Surface * source,
	RectangleStruct const * sourceRect)
{
	if (dest->GetBytesPerPixel() == 1) { // slot 28
		BlitTrans<unsigned char> blitter; // vtable 0x7F7C0C, on the stack
		return BitBlit(dest, destRect, source, sourceRect, &blitter, 0, 3, 1000, 0); // 0x437350
	}
	BlitTrans<unsigned short> blitter; // vtable 0x7F7BF4
	return BitBlit(dest, destRect, source, sourceRect, &blitter, 0, 3, 1000, 0);
}
